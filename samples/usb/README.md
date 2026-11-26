# OW32DK sample: USB client driver

`OW32USB.SYS` (device `OW32USB$`) is a small **class driver of the OS/2 USB system** with a 32-bit core. It registers
with `USBD$`, accepts one device, follows it being connected and disconnected, and reads its device descriptor.

It claims exactly one device, chosen by vendor and product id in `src\usb.h` (`WANT_VID`, `WANT_PID`), and rejects
every other one. It is set to `2357:011E`, a TP-Link Archer T2U Nano Wi-Fi adapter, the device the sample was tested
with. **It is not a Wi-Fi driver:** it sends only the standard `GET_DESCRIPTOR` request. To try it with your own
device, change the two numbers, choose a device that no other driver serves, and expect the test's endpoint checks
to need at least one interface with one endpoint.

**Do not load it beside a real driver for the same device.** See "The configuration value" below.

## What it shows

| Step | How |
|---|---|
| An IDC entry the USB system can call | header attribute bit 14 and the entry's offset; `_usb_idc_entry` in `src\hdr.asm` |
| Finding the USB system | DevHelp `AttachDD` of `USBD$   ` |
| Calling it | `CALLUSBD` in `src\hdr.asm` |
| Registering as a class driver | at "initialization complete" (strategy command 1Fh), which needs bit 4 of the header's capability bits. The same registration can be asked for later by IOCtl. |
| Accepting or rejecting a device | the "check service" call, function 45h |
| Disconnection | the "detach device" call, function 46h |
| A transfer | a request block given to `USBD$` (function 41h); the completion arrives as function 44h |
| The 32-bit core | decodes the device and configuration descriptors for the report |

## Calling conventions, as they work

IBM's programmer's reference gives the entry as `void IDCRoutine(RPH_GENIOCTL FAR *)` and the packet fields. How the
argument is passed was taken from our own USB Wi-Fi drivers (see `doc\PROVENANCE.md`):

- **Both directions** are a far call with the far pointer to the request packet on the stack, directly above the
  return address. The caller removes it.
- **To call `USBD$`**, DS must be its data selector from the `AttachDD` table. The entry address has to be read
  through another segment register, because it cannot lie between the argument and the return address.
- **Called by the USB system**, the entry saves every register and loads the driver's own DS.
- **Callbacks** run in the USB system's context. The sample only stores data in its 16-bit data segment there. It
  does not enter the 32-bit core, does not block, and makes no USB call while a device is being offered.
- The USB system keeps the address of the entry, so the whole driver stays resident.

## Structures

The reference lists the fields but not their packing. On the test system, byte packing matches the data: in the
information about an offered device, the device descriptor starts at offset 20 (vendor id at 28) and the
configuration descriptors at offset 38. The test checks this. The same packing is used for the request block, and the
transfers worked with it.

## The configuration value

The reference says a driver reserves a device by setting a non-zero configuration value, and that zero means not in
use. On the test system **the value was already 1** when the dongle was offered, although no driver for it was
installed. So the sample cannot use it to see whether a device is taken, and goes by the ids alone.

## Install

```text
DEVICE=C:\path\OW32USB.SYS /V
```

`/V` shows the version at startup, `/Q` shows nothing. Back up `CONFIG.SYS` first. The driver needs the USB system
(`USBD.SYS` and a host controller driver) in `CONFIG.SYS`.

## Test

```text
cd samples\usb\test
compile_gcc.cmd
run_tests.cmd
```

`usbtest.exe` checks the registration and the offer counts. With the device connected it prints and checks the device
information and reads the device descriptor 200 times, comparing each answer with the descriptor the USB system
reported. Without the device it checks that a transfer is refused. `usbtest report` skips the transfers. The last
line is `RESULT: all good (0 bad)` when everything passed.

To test connecting and disconnecting, run the test after each step. The counters `offers` and `detaches` count
since startup.

## Results

On an ArcaOS 5.1.2 virtual machine (VirtualBox, xHCI controller, the real dongle passed through):

| Case | Result |
|---|---|
| Registration at "initialization complete" | accepted |
| Registration later, by IOCtl | accepted; the attached device was offered during the call |
| Device connected while running | offered and accepted; 200 of 200 reads correct |
| Disconnected | one detach call; a transfer then refused |
| Connected again | offered and accepted again; 200 of 200 reads correct |

## Not done

- Setting the configuration or an interface, and bulk, interrupt or isochronous transfers.
- Disconnecting while a transfer is running, cancelling a transfer, clearing a stalled endpoint.
- Transfer time limits: a request that never completes keeps later requests refused until the device is disconnected.
- Rejection of another vendor's device: no other device was offered in the final test. During development the driver
  rejected the dongle once (code 0119h) with no visible problem; how the USB system treats that code was not checked.
  The reference gives 8019h.
- Power management calls are only acknowledged. Unloading is not possible.
- Several programs at once: the report is built in one buffer, which a second request can change while it is copied.
- Real hardware, several processors, and USB host controllers other than the virtual machine's xHCI.
