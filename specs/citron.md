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
| Time | GET_TIM, SET_TIM | Unsigned logical ticks plus an adjustable offset. TMU0 uses the rush-7002 reload of 244 with P/256. One tick counts as one nominal millisecond. Wall-clock accuracy depends on the board clock and interrupt latency. |

The dispatcher selects the first nonempty FIFO in order (0,0), (0,1),
(1,0), (1,1) by execution level and priority. TMU0 (INTEVT 0x400) and TRAPA 32
share a 24-word SH4A exception frame and a private 2 KiB handler stack.
Kernel services mask interrupts and restore the caller's mask. The outer
unlock dispatches a higher-ranked ready task before the caller continues.
A timer interrupt can expire a wait while another task spins in user code.

Level 0 preserves FIFO precedence across interruptions. Level 1 rotates
equal-rank tasks every four running ticks. This adds the time sharing
described in the 6809 manual under CREATE_TASK. Higher ranks can still
starve lower ones. The CPU runs privileged, without FPU context switching,
memory isolation, user interrupt registration or nested IRQ support.
The scheduler saves and restores VBR. It owns TMU0 for the whole session.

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

The control pipe also supports device and configuration descriptors,
SET_ADDRESS, GET_CONFIGURATION and SET_CONFIGURATION (0 or 1).
Other requests stall. Readback is a snapshot and can miss intermediate
keystrokes. Configuration 1 exposes a vendor interface with 64-byte
bulk endpoints 0x02 OUT and 0x81 IN. The VID and PID cafe:c101 are
emulator test values. This is not a CDC serial interface.

Send one OUT packet and drain its IN echo before sending the next.
OUT bytes also go through the terminal mailbox, including control characters.
Local key and pen bytes share IN. They may precede an echo and are not
tagged. Up to 64 local bytes can queue while an IN packet is outstanding.
New keys beyond that limit are dropped on USB. Deconfiguration discards
pending software input. The device task polls USB status registers.

## Test references

The three original PDFs under [itron](itron/) are separate µITRON references.
Verify their bytes with `cd specs/itron && sha256sum -c SHA256SUMS`.

- [µITRON 4.0 §3.2.2](itron/mitron-400e.pdf) describes immediate dispatch and FIFO precedence.
- [Japanese 4.02 §3.5.6](itron/mitron-402j.pdf) describes deferred dispatch.
- The [draft test specification](itron/test-mitron-400j.pdf) and
  [TTSP3](https://github.com/toppers/TTSP3/tree/baf43cf/api_test) informed the state-transition checks. CI runs our SH4 probes, not the TTSP3 suite.
- [T-Kernel ready queues](https://github.com/tron-forum/tkernel_2/blob/5778f61/kernel/tkernel/src/ready_queue.h)
  and [tiny-itron](https://github.com/t-ishii66/tiny-itron/blob/77585c5/kernel/sched.c)
  were comparison points for insertion and preemption.
- [TRON Web](http://tronweb.super-nova.co.jp/ctron.html) discusses CTRON time sharing.
  The four ranks and level-specific policy above are cITRON choices.
- The SH4 exception frame and ExQlem host bridge follow
  [rush-7002](https://github.com/TheRainbowPhoenix/pythonextra-nativetest/tree/4436527).
  The pipe configuration was cross-checked against
  [gint-exword](https://github.com/TheRainbowPhoenix/gint-exword/blob/b5dcf32/src/usb/pipes.c).
