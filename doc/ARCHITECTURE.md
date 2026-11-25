# OW32DK architecture and rules

## One module, two worlds

The kernel calls a physical device driver through 16-bit interfaces: the device header, the strategy routine and its
request packets. An OW32DK driver keeps that boundary in 16-bit code and does its work in a flat 32-bit core. It is
linked as one LX physical device driver (`wlink format os2 lx phys`, `option mixed1632`) with three objects:

| Object | Content |
|---|---|
| 1: 16-bit data (`DGROUP`) | the device header at offset 0, the 16-bit data, the call record, state shared with the core |
| 2: 16-bit code (`_TEXT`) | the strategy entry, the request handling, DevHelp calls, `CALL32` |
| 3: 32-bit code (`_TEXT32`) | the core (C, with its constants) and the 32-bit half of the thunk |

The 32-bit code object stays in memory after initialization (shown on the VM: the first request after boot runs it).

## CALL32

```text
unsigned long far pascal CALL32(unsigned short op, void far *pcall);
```

Run only in ring 0. It:

1. saves the registers and takes `pcall` and `op` from its frame (the frame has `push ebp` = 4 bytes: bp+0 saved EBP,
   bp+4 far return address, bp+8 `pcall`, bp+12 `op`);
2. far-jumps into the kernel's flat code segment through `Dos32FlatCS` (DOSCALLS ordinal 369);
3. loads `Dos32FlatDS` (370) into DS and ES, **then** calls `KernThunkStackTo32` (KEE 41): the stack is now flat;
4. converts `pcall` with `KernSelToFlat` (KEE 66) and calls `core_dispatch(op, pcall)`;
5. calls `KernThunkStackTo16` (KEE 40), far-jumps back, and returns the result in DX:AX.

## Rules

Each of these cost a trap or a hang, or was found before one.

1. **Never enter the core at initialization time.** The `INIT` request of a device driver (and `FS_INIT` of a file
   system) runs in ring 3; the flat code segment cannot be entered there.
2. **Use `Dos32FlatCS` for the far jump.** A 16:32 far pointer that the loader fixes up to the 32-bit object does not
   give a usable code selector.
3. **DS must be flat before `KernThunkStackTo32`.** The kernel's thunk code addresses memory through DS.
4. **Turn far pointers into 16:16 values with a FAR cast.** `*(unsigned long __far *)&(request->data)`. A near cast
   silently drops the segment and reads through DS; the first test run trapped on exactly this. Use `OW32_FP`.
5. **Build the core with `wcc386 -zc`.** The 32-bit compiler's data segments are placed after the 16-bit data group,
   past the end-of-resident marker, so the kernel would discard them. With `-zc` constants live in the code segment.
   The core must not have writable global or static variables.
6. **Keep the call record in the data segment,** not on the stack (the 16-bit code is built with `-zu`, SS != DS).
7. **The stack of the core is small** (the thunk stack): no large local arrays, no deep recursion.
8. **Link order:** the object with the device header first, so the header is at offset 0 of the first object; the
   object with the end markers last, with the data marker in a segment of its own.
9. KEE imports have a leading underscore for the C side (`_KernCopyOut`) and none for assembler
   (`KernThunkStackTo32`).

## Talking to user memory

| Request | What the packet gives | How the sample reaches it |
|---|---|---|
| generic IOCtl | 16:16 virtual addresses | `KernSelToFlat` in the core, then `KernCopyIn` / `KernCopyOut` |
| read, write | the **physical** address of the buffer | `PhysToVirt` in 16-bit code (`devhlp.asm`), then `KernSelToFlat` in the core; the address is valid until the strategy routine returns or the driver blocks |

## Next steps for the kit

32-bit writable data, DevHelp services callable from the core, memory and locks, then PCI, memory-mapped registers
and interrupts. Entering 32-bit code from an interrupt is untested and is the largest open question.
