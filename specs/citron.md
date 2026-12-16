# cITRON ClassPad profile

## Provenance

The supplied preservation archive contains two micro-C implementations.
Toshikazu Ohkubo's M6809.ASM routines DISP, SCH, WAIEVF, SETEVF and the
6809 manual guide the scheduler, event operations and pool rules. See
[m6809.h](m6809.h) for the archived KERNEL.C declarations.
Hitoshi Inaba's COSMOPOLITAN 3.3 KR_MC.C and MBXCTL.C supply the additional
move-mode and status semantics. See [KR_MC.H](KR_MC.H). Both header snapshots
and both manuals are unchanged copies from the supplied UTF-8 tree and manuals directory.

[The SH4A declarations](../src/kernel.h) define this port's C interface.
The implementation returns a reason directly and omits the historical
error record, optional arguments and unused attributes. Zero means success.
Positive names are unique within each object class. IDs start at one and
can be reused after deletion. Discard old IDs and pointers on deletion.

## Services

| Area | Calls | Contract |
|---|---|---|
| Tasks | CRE_TSK, STA_TSK, GET_TID, DEL_TSK, SLP_TSK, WUP_TSK, WAI_TSK | Four tasks, each with a 2048-byte stack. Entry returns to dormant state. Delete only dormant tasks. Wake only waiting tasks. |
| Events | CRE_EVF, GET_EID, SET_EVF, WAI_EVF, DEL_EVF | Four 16-bit flags. OR, AND, replace or XOR return the prior pattern. Wait for any or all bits. KEEP suppresses clearing. |
| Messages | CRE_MBX, GET_BID, SND_MSG, REL_MSG, REM_MSG, REF_MBX, DEL_MBX | Four named boxes, each with up to eight FIFO entries of 1–16 bytes. REF_MBX returns occupancy and mode. Drain before deletion. |
| Memory | CRE_MPL, GET_MID, REF_MRA, ALC_MEM, GET_MBS, FRE_MEM, DEL_MPL | Two system pools of up to four contiguous 256-byte units each. First fit, no allocation queue. Deleting a pool invalidates all its blocks. |
| Time | GET_TIM, SET_TIM | Unsigned milliseconds since initialization plus an adjustable offset. TMU0 assumes a 60 MHz input divided by 256. Check clock calibration before hardware use. |

The dispatcher selects the first nonempty FIFO in order (0,0), (0,1),
(1,0), (1,1) by execution level and priority. Scheduling is cooperative.
Only blocking, returning or yielding switches tasks. A runnable higher
priority task can starve lower queues. There is no interrupt service API,
preemption, task hierarchy, abort handler or virtual memory.

Message and event waits accept zero for polling, −1 for indefinite wait
and positive milliseconds for a deadline checked on dispatch. Each object
admits one blocked receiver. Forced wake returns 50. Deletion wakes a
blocked receiver with 5 for boxes or 17 for flags. Timeout returns 21.
For LOCATE (1), the sender keeps the buffer valid until the consumer has
finished with it. REL_MSG returns that pointer. For MOVE (0), SND_MSG
copies the bytes and REM_MSG copies them out. A short destination leaves
the message queued. A full queue returns 8.

## Terminal transport

The manuals describe intertask messages. These ClassPad transports are
local extensions. No external CTRON network protocol is implied.

SCIF uses 8-bit data, no parity, one stop bit, SMR 0 and BRR 12.
The guest emits startup markers and KEY and PEN diagnostics on the same
stream as echoed data. The LCD shows 40 columns by 33 text rows and a
touch keyboard below. Lowercase renders as uppercase. Unsupported glyphs
use a question mark. The display clears on page wrap.

The ExQlem USB bridge accepts these EP0 SETUP requests with index zero.
Multibyte setup fields are little-endian.

| bmRequestType | bRequest | wValue | wLength | Result |
|---|---|---|---|---|
| 0x80 | 0 | 0 | 2 | Device GET_STATUS returns two zero bytes |
| 0x40 | 1 | 0–127 | 0 | Deliver an ASCII byte to the console |
| 0xc0 | 2 | 0 | 2 | Return an 8-bit wrapping sequence number followed by the last key or pen byte |

Other requests stall. Readback is a snapshot and can miss intermediate
keystrokes. This bridge profile does not implement descriptor enumeration,
USB CDC or bulk endpoints.
