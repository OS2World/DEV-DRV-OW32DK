# OW32DK sample: waiting and notification

`OW32NTF.SYS` (device `OW32NTF$`) shows the two usual ways in which a driver tells a program that something happened.
The "something" is a timer: every few ticks its handler queues one numbered message in the 32-bit core.

| Way | The program | The driver |
|---|---|---|
| **Waiting read** | calls `DosRead` and gets control back when a message is there | waits with DevHelp `ProcBlock`; the interrupt-time handler wakes it with `ProcRun` |
| **Event semaphore** | creates a shared event semaphore, registers it, waits on it, then reads without waiting | opens it (`OpenEventSem`); the handler arms a context hook (`ArmCtxHook`), and the hook posts the semaphore (`PostEventSem`) |

## Who may do what

From the DevHlp service modes table of IBM's Physical Device Driver Reference:

| DevHelp | At interrupt time |
|---|---|
| `ProcRun`, `ArmCtxHook` | allowed |
| `ProcBlock`, `OpenEventSem`, `PostEventSem`, `CloseEventSem` | **not** allowed |

So **an interrupt handler cannot post a semaphore itself.** It arms a context hook, which runs a little later outside
the interrupt. The hook is allocated once, at `INIT`. Its handler is called with a **far** call (the reference does not
say whether it is near or far; far worked): save the registers, load your DS, return with `RETF`.

## The parts

- `core32.c`: the message ring. One producer (the interrupt) moves `head`, the readers move `tail`; the producer takes
  no lock, the readers share a spinlock.
- `ntf16.c`: the requests, the wait loop, the semaphore, the cleanup.
- `evt.asm`: the DevHelp calls, the timer handler and the context hook handler.

## The wait loop

```text
interrupts off
while there is no message:
    if the time limit is used up: return 0 bytes
    ProcBlock(event, a slice of at most 500 ms)     (it turns interrupts on)
    interrupts off
    if interrupted: return the error "character I/O interrupted" (11h)
interrupts on
PhysToVirt, then let the core copy the messages (nothing in between may wait)
if another read took them all: start again
```

- The check with interrupts off is the reference's pattern against a wake-up that arrives between the check and the
  wait. **Interrupts off only stops the processor it runs on.** That is why each wait also has a time limit of 500 ms:
  a wake-up lost on another processor would delay a read, not hang it. The counter `foundAfterSlice` counts waits that
  ran out although a message was there.
- **Check again after every wake-up.** `ProcRun` wakes *every* thread waiting on the event id.
- Return the interrupted status at once: that is what lets a program be killed while it waits.

## Cleanup

- The last close stops the timer and **drops the messages nobody read**.
- Closing the open that registered the semaphore unregisters it, so a program that ends without unregistering leaves
  nothing behind.

## Requests

`DosRead`: whole messages (4 bytes each), as many as are queued and fit; it waits up to the time limit for the first.

Generic IOCtl, category `AAh`:

| Function | Parameter | Data | Meaning |
|---|---|---|---|
| 1 | USHORT: timer ticks per message | | start the source (queued messages are dropped) |
| 2 | | | stop the source |
| 3 | ULONG milliseconds | | time limit of reads: 0 none, `FFFFFFFFh` for ever (the default) |
| 4 | ULONG semaphore handle | | register a **shared** event semaphore (one at a time) |
| 5 | | | unregister it |
| 6 | | counters (`ntf.h`) | statistics |

The time limit and the semaphore belong to the whole driver, not to one open: a sample's shortcut.

## A pattern for the program

One post can stand for several events (a hook that is still armed cannot be armed again), so after the semaphore:
`DosResetEventSem` first, **then** read without waiting until nothing is left.

## Test

```text
cd samples\notify\test
compile_gcc.cmd
run_tests.cmd
```

`ntftest.exe soak [seconds]` runs one reader against one event per timer tick and counts waits that ran out although
a message was there, and long gaps.

`ntftest.exe` (it starts itself again for two cases) checks: a read with no waiting; a time limit; 60 waiting reads in
order, woken by `ProcRun`; five threads reading at once, all five waiting together, every message delivered exactly
once; a program killed while its read waits for ever; the semaphore, including a bad handle and silence after
unregistering; cleanup when a program ends with its semaphore registered; and no old messages after the last close.
The last line is `RESULT: all good (0 bad)` when everything passed.

## Results

On an ArcaOS 5.1.2 virtual machine with **one virtual processor**, with the other seven sample drivers loaded, five
runs in a row passed.

| What | Seen |
|---|---|
| Waiting reads | 60 of 60 woken by `ProcRun`, none by the end of a slice |
| Five readers | all five waiting at once; about 149 messages, none lost or delivered twice |
| Cost of waking all | about 596 wake-ups that found nothing (four for each message) |
| Fairness | in most runs **one thread got every message** |
| Killing a waiting program | it ended after about 60 ms |
| Semaphore | 30 posts for 30 messages, no errors |

So with several readers of one queue, `ProcRun` wakes all of them and says nothing about who gets the data. A driver
that has to share fairly, or has many waiters, needs more than this sample does (for example an event id per reader).

**On a real computer with four logical processors** (only this driver of the samples loaded) the test passed too, with
the same picture (60 of 60 woken by `ProcRun`; five readers waiting at once, one getting all messages; the semaphore
30 of 30). `ntftest soak 180` (one reader, one event every tick, machine otherwise idle): 5584 waits, all ended by
`ProcRun`, none by the end of a slice, longest time between two reads 45 ms.

**The soak says little about the lost wake-up.** A wake-up can only be lost if the event arrives in the very short
time between the reader's check and its `ProcBlock`. Here the reader is woken by one timer tick and waits again almost
at once, far from the next tick about 31 ms later, so the test hardly ever, or never, gets into that time. "None
seen" is not proof that it cannot happen. Keep the time limit on each wait.

## Not done

- **The lost wake-up on several processors** has not been provoked: that needs an event source whose timing does not
  follow the reader.
- One semaphore, one time limit, one queue for everybody. No non-blocking open mode, no select-like waiting.
- A real interrupt as the source (the timer stands in for it).
- Killing was tested with `DosKillProcess`; Ctrl+Break and killing a single thread were not tried.
