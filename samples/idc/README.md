# OW32DK sample: driver-to-driver calls (IDC)

Two small character device drivers show inter-device-driver communication, including calls between two 32-bit cores.

| Driver | Device | Role |
|---|---|---|
| `OW32IDCP.SYS` (`provider\`) | `OW32IDC$` | offers an IDC entry; serves the requests in its own 32-bit core |
| `OW32IDCC.SYS` (`client\`) | `OW32CLI$` | calls the provider, from its 16-bit code and from its 32-bit core |

The provider's header has the IDC bit (14) and the offset of its IDC entry. The client finds it with DevHelp
`AttachDD` (2Ah) on its first request, so the order of the two `DEVICE=` lines does not matter (tested with the client
first).

## The calling convention of this sample (`idc.h`)

The OS/2 reference leaves it to the drivers. Here: the caller loads DS with the provider's data selector (from the
`AttachDD` table) and makes a far call to the entry; `ES:BX` points to a request in the caller's data segment; the
entry keeps every register except AX (0 = done). The provider's core reads the request, and any buffer it names,
through `KernSelToFlat`.

## The nested path

`core (client)` -> `ow32_call16` -> client 16-bit `ow32_down` -> far call -> provider 16-bit entry -> `CALL32` ->
`core (provider)`, and back. The provider's transition runs nested inside the client's, on the same kernel stack.

## Test

```text
cd samples\idc\test
compile_gcc.cmd
run_tests.cmd
```

`idctest.exe` checks that `AttachDD` of a missing driver fails, calls the provider directly and nested (a ping
computed by the provider, a checksum of up to 1024 bytes in the client's data, and the provider's own call counter,
which must rise by exactly three for each request), then runs 3000 mixed rounds. The last line is
`RESULT: all good (0 bad)` when everything passed.

## Not done

Several programs at once: the client keeps one request and one buffer. Calls at interrupt time, calls from `INIT`, protection against a provider calling back into the client, and several
processors are untested. Tested only between two OW32DK drivers; no system driver's IDC interface was used.
