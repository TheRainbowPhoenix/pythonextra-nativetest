# 7002 startup subset

Build with `make uitron` from the repository root. This is a standalone SH4
no-FPU ELF for ExQlem's ClassPad RAM loader. No vendor objects or ROM required.

```sh
qemu-system-sh4eb -M classpad -kernel build/uitron.elf -display none -monitor none -serial stdio
make test-uitron QEMU=/path/to/qemu-system-sh4eb
python3 tools/test_uitron.py /path/to/qemu-system-sh4eb build/uitron.elf build/uitron-test.elf --rom /path/to/fw3070.bin
```

The optional last command checks the six big-endian creation records against
the original dump, excluding relocated entry addresses. CI uses the same
expected fields and a pinned emulator. Both boots leave serial logs in build/.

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
  The scheduler scans fixed slots by priority and FIFO sequence. Side tables
  replace linked queues. TCB stride is 64 bytes, with context at +28 and
  entry at +56. Reserved fields, absolute RAM placement and internal state
  values are not a binary ABI.
* Task 1 configures KEYSC, activates 2 through 6, starts cyclic 1 and sleeps.
  Task 5 receives on mailbox 3, task 2 on mailbox 2. Task 3 parks. Task 4
  waits for a cyclic flag and sends the first of six sampled KEYSC words.
  Task 6 sends a startup message. These are demonstration bodies. The
  500-tick input sampling policy is synthetic. TMU counts are emulator ticks,
  with no claim of calibrated wall time.

## Evidence and limits

The fw3070 table at file offset 0x633910 contains priorities 3/11/12/12/4/15.
The following records at 0x6339b8, 0x633a48, 0x633a84, 0x633ac4 and 0x633b28
supply semaphore counts, flag attributes, mailbox priorities, fixed pool
sizes and cyclic period. The 7002 listing identifies the task 1 activation
order and receivers in tasks 2 and 5. ROM32A contributes no runtime policy.

The test build substitutes task bodies to check ordering, rotation, blocking,
immediate preemption, dispatch inhibition, deadlines, activation cancellation,
semaphore limits, flag modes, priority messages and fixed pool reuse. Services
use a private C interface. Call iset_flg only from the masked cyclic handler.
No complete µITRON conformance or ROM execution is implied. Flash reset,
SDRAM setup, the original trap ABI, dynamic objects, alarms, full exception
handling, touch/LCD/storage and the Casio application layer remain open.
Do not flash the ELF to a device.
