# cITRON bare

A two-task lesson for the big-endian SH4A ClassPad in ExQlem. The entire
kernel, board setup and example fit in [citron.c](citron.c) and
[boot.S](boot.S). The [linker script](link.ld) places them in RAM.
There is no C library, heap, ROM, add-in loader or device framework.

## Build and run

With the HollyHock 3 SH4A cross compiler on PATH, run `make`.
The output is `build/citron.elf`. With ExQlem installed, run `make test`.
For a different compatible bare-metal compiler, try
`make CROSS=sh-elf- CPU=-m4-nofpu` from a fresh checkout. The board
addresses still target the ClassPad.

For an interactive run use

```sh
qemu-system-sh4eb -M classpad -kernel build/citron.elf -display none -serial mon:stdio
```

The expected serial output is

```text
cITRON
ABABABA
PASS
```

The guest stays asleep between timer interrupts after PASS. Press Ctrl-A
then X to quit. The [CI workflow](.github/workflows/boot.yml) builds and
runs the same example with Docker. Its artifact includes the ELF and logs.

## Follow one switch

1. **A runs.** A has higher priority. It prints A, publishes round 1 and
   calls `dly_tsk(3)`. The SH calling convention places 3 in register r4.
2. **A waits.** The trap saves A's registers on A's stack. `schedule`
   reads r4 from the saved frame and returns B's stack pointer. Find
   `mov r0,r15` in the assembly. From there the processor restores B.
3. **B runs.** Its first frame was prepared by `boot`. B prints B and
   replies with its own local count. It never calls the scheduler.
4. **A resumes.** Each TMU0 interrupt reduces the delay. On the third,
   the scheduler selects A's saved frame. A returns from the delay call,
   checks the reply and starts another round.

The [test](test.py) checks the exact transcript and at least nine timer
interrupts. Three rounds exercise both initial entry and resumption.
Try changing the delay to five ticks and raising the test minimum to 15.

Only A may delay. B must always be runnable. These two rules let one
counter stand in for a wait queue and remove the need for an idle task.
This is a teaching model of uITRON scheduling. For general task creation,
message boxes and event flags, see the [full cITRON branch](https://github.com/TheRainbowPhoenix/pythonextra-nativetest/tree/citron).

## Run a CI build

On GitHub or Forgejo, open Actions and pick a successful cITRON bare run.
Download `citron-elf` under Artifacts. Unzip it and run ExQlem from the
directory containing `citron.elf`.

```sh
qemu-system-sh4eb -M classpad -kernel citron.elf -display none -serial mon:stdio
```

## Forgejo

[boot.yml](.forgejo/workflows/boot.yml) uses the same two GHCR images
and boot test as GitHub. Forgejo checks out the commit with git and
starts both images as container steps in the same workspace. The runner
needs the `docker` label, container step support and access to ghcr.io.
The upload step needs Node.js and access to data.forgejo.org.
No Docker CLI is needed inside the job. See the job log for the serial
output and TMU0 count.
