# 7002 startup subset

Build with `make uitron` from the repository root. This is a standalone SH4
no-FPU ELF for ExQlem's ClassPad RAM loader. No vendor objects or ROM required.

```sh
qemu-system-sh4eb -M classpad -kernel build/uitron.elf -display none -monitor none -serial stdio
make test-uitron QEMU=/path/to/qemu-system-sh4eb
python3 tools/test_uitron.py /path/to/qemu-system-sh4eb build/uitron.elf build/uitron-test.elf build/uitron-services.elf --rom /path/to/fw3070.bin
```

The optional last command checks the six big-endian creation records against
the original dump, excluding relocated entry addresses. CI uses the same
expected fields and a pinned emulator. All three boots leave serial logs in build/.

## Execution

* ExQlem supplies initialized RAM and enters at 0x8cfd0000. Startup sets SR,
  clears BSS, installs VBR and calls cpuini. The inherited launcher linker
  script uses one writable/executable load segment. The startup and interrupt
  stacks grow down from 0x8cfcfff0 and 0x8cfbfff0.
* Static C initialization stands in for HI7700 reset, the two object passes
  and initialization lists. Task 1 alone starts ready among the six. Slot 0
  is a private idle stack. All stacks are 2 KiB here, including the special
  initial task whose original descriptor has size zero.
* TRAPA 32 and TMU0 INTEVT 0x400 share a dispatcher. Bank 1 saves the
  interrupted integer state, including bank 0, on the task stack. The first
  21 words follow the recovered frame order. RTE resumes the selected task.
  The scheduler uses live intrusive ready and object wait queues, a priority bitmap,
  delta timers, and live mailbox and fixed-pool control blocks. TCB stride is 64 bytes, with context at +28 and
  entry at +56. Reserved fields, absolute RAM placement and internal state
  values are not a binary ABI.
* Task 1 activates 2–6 and waits on mailbox 1. Task 2 receives cyclic
  and input messages. Tasks 3 and 4 handle PINT2/I²C and KEYSC. Task 5
  processes timer slot commands. Task 6 checks KEYSC and sleeps.

## Evidence and limits

The fw3070 table at file offset 0x633910 contains priorities 3/11/12/12/4/15.
The following records at 0x6339b8, 0x633a48, 0x633a84, 0x633ac4 and 0x633b28
supply semaphore counts, flag attributes, mailbox priorities, fixed pool
sizes and cyclic period. The 7002 listing identifies the task 1 activation
order and receivers in tasks 2 and 5. ROM32A contributes no runtime policy.

The test build substitutes task bodies to check ordering, rotation, blocking,
immediate preemption, dispatch inhibition, deadlines, activation cancellation,
semaphore limits, flag modes, priority messages and fixed pool reuse. Services
use a private C interface. Call iset_flg with interrupts masked.
No complete µITRON conformance or ROM execution is implied. Flash reset,
SDRAM setup, the original trap ABI, dynamic objects, alarms, full exception
handling, touch calibration/LCD/storage and the Casio application layer remain open.
Do not flash the ELF to a device.

Rush phase 1: mailbox and fixed-pool tables use live queues, including intrusive free links in unused fixed blocks. The dynamic task stack arena is at 0x8ce80000 (1 MiB); only fixed 2 KiB slots are allocated. Variable pools, message buffers, data queues and mutexes remain separate work. The queue status encoding and remaining absolute addresses require differential verification.

Rush phase 2: DTQCB1/2, DTQATCB, 0x500-byte ring arena, MTXCB, MTXATCB and per-task held mutex queues are live. Dynamic create, timed/poll send/receive, zero-capacity rendezvous, interrupt polling send, timed/poll lock, ownership and unlock are implemented. Mutex FIFO/priority wait ordering only; inheritance, ceiling and deletion are not yet implemented. Boot creates no DTQs or mutexes because no static creation records have been established.

Rush phase 3: 8 KiB variable-pool and 4 KiB message-buffer arenas, live MPLCB/MBFCB1/2 tables and attributes, create, timed/poll allocation and transfer, coalescing, circular variable-length messages and rendezvous. Variable-pool span conventions and status bits are reconstructed, not yet ROM-differential. No dynamic deletion or full parameter ABI. The original arena sizes are now represented with real storage; remaining pointers are kept absent rather than invented.

Rush phase 4: mailbox message lists terminate at their own CB, matching the original receive routine; detached messages have a null next pointer. Mailbox and fixed-pool create/delete return waiters with E_DLT, and fixed-pool arena ranges are reusable. Contention tests exercise DTQ rendezvous, mutex handoff and release at task exit, variable-pool wakeup and MBF rendezvous. CI checks the numeric SYSMT profile even without access to proprietary ROM bytes.

Rush extension phase: all original non-sentinel SYSMT slots have relocated targets. TFLCB and TEXCB are live; task flag waits clear the full pattern on OR-match, and a task exception uses a saved task frame with a private return trap. VCTCB now points to two 128-entry 8-byte tables, and dispatch uses them. Overrun timing is charged at TMU0 tick granularity. CYHCB2 records carry/queued state for the single implemented cyclic handler. TSKATCB is zero for this no-coprocessor configuration. The two INI pointers alias an initialized marker stream with task 1's real stack bounds; both empty INIHDR lists, empty prefetch list, zero TBACB and DX-ready magic match the stock configuration. These last descriptors are valid for the stock disabled/empty configuration; trace collection and DX transport are **not** implemented. Neither pointer presence nor scalar equality implies full original service ABI compatibility.

## PEG-style GUI bring-up

The supplied old PEG and PegLite materials describe the screen/presentation/window split. The project owner confirms an extended source usage license covering reuse and modification for the open-source project. This first hardware smoke test uses independent code and imports no vendor font or bitmap; the licensed PEG core is the next port target. This independent C implementation is not the stock C++ object/vtable ABI. The annotated 7002 GetVideoAddress returns 0x8c000000, and the clear operation covers 0x52800 bytes (320x528 RGB565). The screen driver uses that address and sends clipped RGB565 rectangles to the R61523-style panel at P2 0xb4000000, using DCX at 0xa405013c and the ClassPad GRAM x-offset of 40 from ExQlem. The menu task renders under semaphore 10 and consumes the existing real PVOS mailbox input packets. The calibration is the inverse of ExQlem's touch ADC mapping, not a physical calibration guarantee.

The first demo has overlapping live task and input windows, focus/raise, title drag, close, an About window and keyboard/touch launcher buttons. QMP tests check screenshots via both the panel controller and direct VRAM scanout. Next: verify stock L16Screen vtable layout and clip semantics, compare hardware transfer sequences, reconstruct PegMessage and widget ABI, and implement dirty-region compositing plus an allocator-backed object tree. Real hardware and binary PEG add-in compatibility are not claimed.
