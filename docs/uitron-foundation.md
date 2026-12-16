# ClassPad HIOS-compatible kernel foundation (experimental)

Build and run: `make -C uitron host`, `make -C uitron sh`,
`python3 tools/run_uitron.py --qemu /path/to/qemu-system-sh4eb --kernel build/uitron/kernel.elf --out build/uitron/evidence`.
CI also uses the DP5-style GHCR ExQlem image, records the resolved digest,
and tests the real guest serial markers. The HH3 launcher remains separate.

## ROM evidence and corrections

The supplied OS_02.01.7002.fls(1).c has two sets of reconstructed types.
Prefer the vendor-named TCB, FLGCB, SEMCB, TIMCB and public packets when
corroborated by actual ROM operations and the HI7700/4 hisys.inc offsets.
No ROM/vendor implementation code is included in this repository.

| Evidence in decompilation | Implemented behavior |
|---|---|
| lines 1943–2060, 2317–2323 | 64-byte TCB, 16-byte FLGCB, 16-byte SEMCB, 52-byte TIMCB |
| lines 1653–1655, 7044–7055; hisys.inc R_TSKSTAT..R_TFLPTN | 16-bit ID/PRI; 40-byte T_RTSK with HIOS extensions |
| HIOS__kernel_dispatch, 34780 ff | MSB-first ready bitmap, lowest numeric priority wins |
| FUN_8002394e, 35975 ff | active task is on ready queue; activation limit 15 |
| HIOS_SVC_FUN_800230e8, 35600 ff | circular timer links point at TCB+32, delta-encoded intervals, bit 0x08000000 |
| HIOS_SVC_KERNEL_SET_EVENT_FLAG, 37600 ff | flag queue change bits, pattern, AND/OR and clear semantics |
| FUN_8002697e, 37700 ff | semaphore union count / wait queue tail, zero count when last waiter removed |
| FUN_80028e3a, 39479 ff | low nibble wakeup count, limit 15 |
| HIOS__kernel_tsk_sus, 42188 ff | high nibble suspend count, limit 15; independent wait and suspend bits |
| HIOS_SVC_TASK_REMOVE_CURRENT_MAYBE, 41420 ff | circular sentinel ready lists, clear bitmap when queue empties |
| HIOS__kernel_acre_tsk, 35948 ff | dynamic task allocation descends from maximum ID |

The ROM init routine (36780 ff) initializes 48 task slots, 32 semaphore
attributes and 32 flag attributes, with nonexistent object attribute 0xff.
This port adopts these counts. A subsequent direct scan of fw3070.bin
located SYSMT at file offset 0x633b74 (ROM 0x80633b74); it confirms
maximum task ID 48, static task ID 1, maximum priority 16, flags and
semaphores 32, mailboxes/message buffers/pools 16, cyclic/alarm 4.
The original SYSMT tick ratio is 500/1, recorded but not applied to
the harness clock. The replacement accepts priorities 1..16 and
reserves ID 1 from dynamic allocation. Six 8 KiB target
stack slots are a current memory budget restriction; task creation beyond
six allocated stacks returns E_NOMEM. The ROM has a different allocator
and static/shared stack arrangement. The old 1-deep activation assumption
was wrong; both activation and wakeup queues support 15.

## What is live now

`ui_hios` owns the actual fixed-width TCB, ready lists and bitmap,
semaphore/flag blocks and separate byte attributes, and timer queue.
The scheduler uses these intrusive queues for dispatch and object wakeup;
the timer consumes actual delta intervals. TCBs are contiguous, and SH
links contain actual addresses, not IDs. Host links use a synthetic
32-bit table window. The task sidecar holds host context and C-only
continuation data, not duplicated status/counts/priorities.

Task status packs ready/wait/suspend/dormant, wait reason, timer membership,
wakeup and suspend count. Public T_RTSK decodes these into public flags.
Suspend while waiting, releasing a wait while suspended, resume, forced
resume, priority rotation, activation and dynamic creation/delete are
tested. Semaphores and flags support deletion and E_DLT for waiters.
The timer's clock and delta queue are live; hardware ticks are still
injected by the harness. HIOS optimized timer counters and cyclic/alarm
lists are not implemented beyond initial sentinel fields.

The SH cooperative switch now uses the 96-byte reconstructed context
shape with MACH/MACL/GBR at offsets corroborated by the ROM register
stores (FUN_8002394e and FUN_8002697e). It saves/restores callee-preserved
registers, PR, MACH/MACL/GBR and records a continuation PC and SR. It
does not restore arbitrary SR or caller registers, and is not a genuine
interrupt/trap frame. Context restore tags are provisional; full vendor
context-switch semantics and stack bounds are not claimed.

## Still distinct from ROM

- Addresses are relocated to the existing launcher reservation, not the
  original 0x8c1bxxxx region. A live 40-byte SYSCB holds current/next
  TCB and maximum ready priority; a 0x1d0-byte SYSMT exposes supported
  limits and relocated pointers at original offsets. Unsupported
  configuration fields remain zero; dispatch-request flags are provisional.
  Syscall entry addresses, banked-register state and hardware setup
  are not reproduced yet.
- Public API context checking still permits harness-side nonblocking
  operations; not all error precedence, vendor attributes, task-mode,
  task exception, task-event flag or packet padding semantics are tested.
- No asynchronous timer/interrupt preemption, MMU or trap service
  dispatch. No mailbox, fixed/variable memory pool, mutex, data queue,
  alarm/cyclic handler implementation or HH3 scheduler integration yet.
- Behavioral evidence is source-derived assertions, not a differential
  run of the original binary. A locally supplied ROM differential harness
  must compare identical service sequences and normalize pointer relocation.

References: supplied HI7700/4 kernel archive (hisys.inc), HI7750/4 archive,
HI7700/4 release notes section 7.1, R20UT0478EJ0101 sections 4.1/4.10,
R20UT0476EJ0200 section 1.2, and the μITRON 4.03 specification.
The vendor large memory pool is a polling-only extension, not the
standard variable-size pool. fw3070.bin SHA256
a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d
is a local reference only. Do not commit the firmware or archives.

## ROM differential workflow

The committed classpad-7002-profile.json is a numeric profile verified
against the locally supplied binary, not a copy of the binary. Verify:
    
    python3 tools/hios_state.py profile /path/to/fw3070.bin

At matching service-call boundaries, pause both emulators and capture
RAM with QMP pmemsave (or debugger). For a RAM dump starting at guest
virtual address 0x8c000000:

    python3 tools/hios_state.py snapshot stock-ram.bin --base 0x8c000000 --original > stock.json
    sh4-linux-gnu-nm build/uitron/kernel.elf | grep ' ui_hios$'
    python3 tools/hios_state.py snapshot replacement-ram.bin --base 0x8c000000 --table-base 0xADDRESS_FROM_NM > replacement.json
    python3 tools/hios_state.py compare stock.json replacement.json

The decoder follows actual links, validates back-links and priority bits,
normalizes task addresses to IDs, decodes semaphore union, flag pattern,
packed task status and cumulative remaining time. It compares configured
objects and tasks, so matching setup is required (stock boot has many
extra tasks; a full-boot comparison is not yet meaningful). It does not
compare unused/pending fields or full CPU registers. Snapshot decoder
unit tests run in CI with synthetic big-endian data. No claim is made
that a stock ROM behavioral trace has yet been collected.

The native CI test additionally stops the emulated CPU at a stable
snapshot fixture, captures the actual `ui_hios` RAM using QMP pmemsave,
decodes it independently of the guest and compares it to
`uitron/snapshot-expected.json`. This covers a ready FIFO, timed semaphore
wait combined with suspension, timed event flag wait, queued activations,
queued wakeup, and delta timer ordering. CI requires BOTH the guest
serial markers and matching decoded state. Artifacts retain the raw
RAM, register text, decoded JSON and differences. The expected fixture
is source-derived, not a captured original ROM execution.
