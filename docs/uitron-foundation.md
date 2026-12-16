# ROM-independent μITRON foundation (experimental)

The normal HH3 build, entry ABI, storage, and application tests remain unchanged.
This separate image reuses the ClassPad startup and linker reservation (0x8cfd0000
to 0x8cff0000), and boots without an HH3, ROM, or filesystem descriptor.

## Reproduce

    make -C uitron host
    make -C uitron sh
    python3 tools/run_uitron.py --qemu artifacts/exqlem/bin/qemu-system-sh4eb --kernel build/uitron/kernel.elf --out build/uitron/evidence

CI uses the DP5 branch's GHCR image pattern rather than a private cross-repo
Actions artifact, records the resolved image ID/digests, and needs no stock
ROM. Set repository variable EXQLEM_IMAGE to an explicit commit tag or
digest for reproducibility. The direct --qemu path remains available.

The same C test suite runs on host and target, with host ucontext and a new
SH no-FPU C-ABI stack switch. The target uses six fixed 8 KiB stacks and no heap.
Host stacks are 32 KiB for libc context overhead. ID ranges, 1-deep activation
queue, and 15-deep wakeup queue are explicit initial configuration choices.
Calls that can wake a higher priority task dispatch at service-call completion;
equal-priority tasks retain FIFO ready order. No hardware interrupt may invoke
this kernel yet. ui_run and ui_tick are harness operations, not ITRON services.
The boot harness is allowed to configure/activate/signal objects from root;
this is intentionally distinct from the final ITRON context contract.

## Evidence and sources

- μITRON 4.0 specification v4.03.00, task management, task-dependent
  synchronization, semaphores, eventflags and system state:
  https://www.tron.org/wp-content/themes/dp-magjam/pdf/specifications/en_US/TEF024-S001-04.03.00_en.pdf
- Local HI7700/4 2007 and 2011 kernel archives and HI7750/4 archive:
  knl_src/head/hisys.inc corroborates the TCB field sequence, internal state
  masks 0x100/0x200/0x400/0x800, and wakeup count maximum 15. These are
  observational constants, not imported vendor implementation code.
- Local ClassPad OS_02.01.7002.fls(1).c: hios_tcb, hios_tskstk,
  hios_rdyque, hios_rdypri, hios_flgcb (lines 309-382) corroborate layout.
  Existing calls to HIOS__kernel_intfc_wai_sem/sig_sem occur repeatedly.
- Local fw3070.bin: 22,020,096 bytes, SHA-256
  a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d;
  identity at file offset 0x20020 is 02.01.7002.0000 and HHK guard
  at 0x14fffe0 is 2023.0209.1500. No claim that function addresses have been verified.
- Renesas R20UT0478EJ0101 section 4.1 (dispatch after service completion),
  section 4.10 (HI7700/4 44-byte vs HI7750/4 48-byte exception frame).
- HI7700/4 V2.04 release notes section 7.1: optimized timer counters are
  vendor extensions, not μITRON services. R20UT0476EJ0200 section 1.2:
  large memory pool is a single polling-only vendor extension; do not
  conflate with the variable-size ITRON pool.
- CI inspiration: exword-DP5-6-linux dp5-lowmem separates host checks,
  native cross builds, guest execution and evidence retained on failure.

Do not commit vendor archives, firmware dumps, decompiler output, or vendor
implementation code. The new implementation is independent code informed
by public API semantics and observed layouts.

## Coverage, not certification

| Area | This milestone | Further work |
|---|---|---|
| Task lifecycle | create, activate, explicit start, return/exit, reference, priority dispatch/change/rotation, cancel activation, FIFO | delete, terminate, suspend/resume, full context rules |
| Task waits | sleep, timed sleep, wake, forced release, cancel wakeups, deadline order | delay, hardware timer |
| Semaphore | create, signal, wait/poll/timed wait, reference; FIFO and priority queues | delete, interrupt variants |
| Eventflag | create, set/clear, AND/OR, wait/poll/timed, auto-clear, multi-wait, reference | delete, interrupt variants, exhaustive error precedence |
| Layout | compile-time target-width ROM TCB, context, flag, ready queue and exception frame checks | live ROM-format TCBs, queue links, actual exception restore, syscall ABI |
| Hardware | standalone big-endian SH ELF, existing startup | timer/interrupt preemption, MMU/cache/board startup, hardware validation |
| Other objects | not implemented | data queues, mailbox, mutex, memory pools, alarm/cyclic, extended SVC |
| HH3 | original regression path untouched | opt-in HH3 task adapter and service routing |

The private ROM status bits and the public TTS_* constants are distinct.
The observational structs are not live scheduler data and are not an ABI
promise. The SH switch is only a cooperative C call frame, not the HI7700
exception frame. There is no asynchronous preemption, trap dispatcher,
interrupt service-call variant, or device/ROM boot compatibility yet.
This is a tested-subset candidate, not full μITRON Standard Profile compliance.
Before claiming compatibility, add the official test specification coverage,
ROM differential traces, error precedence tests and real interrupt tests.
