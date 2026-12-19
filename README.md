# cITRON for ClassPad

Start with the [Introduction to Kernel Programming](docs/primer.md). The first experiment shows how a waiting task changes a word from 41 to 42 during a send.

cITRON is a small freestanding SH4A port of selected CTRON micro-C services.
TMU0 preempts running tasks. Foreground tasks use fixed priorities and
background peers share four-tick time slices. Two tasks run the terminal. The device task polls the SH7305 peripherals.
The console sleeps on a message box, draws received bytes on the LCD and
echoes them to SCIF. The same source builds a standalone kernel and an
HH3 application. Both run under ExQlem without a stock OS dump.

## Run

Download the **citron** artifact from the [ExQlem workflow](https://github.com/TheRainbowPhoenix/pythonextra-nativetest/actions/workflows/exqlem.yml?query=branch%3Acitron).
Use the ExQlem build recorded in `exqlem-image.txt`. From the extracted directory run

```sh
qemu-system-sh4eb -M classpad -kernel bare.elf -serial stdio
qemu-system-sh4eb -M classpad -kernel hh3.elf -serial stdio
```

Choose one command per session. `citron.hh3` is the standalone application ELF.
`hh3.elf` packages it with the ROM-free native-test launcher. The launcher
supplies the HH3 argument vector and symbol table before calling the entry point.
The application uses MMIO directly. It takes over the peripherals and does
not restore the complete hardware state. **Use ExQlem only** until this has
been validated on a physical ClassPad.

With the ExQlem USB bridge attached, configuration 1 provides bulk OUT
on 0x02 and bulk IN on 0x81. Send up to 64 bytes and read the echo.
Local key and touch input also arrives on IN. See the [host example](tools/boot.py).

Wait for the guest's standalone `READY` line. Type over serial, press a
calculator key, or tap the four-row keyboard. Touch the text area for a
newline. Form feed clears the text area. Send EOT (Ctrl-D) to return
from the HH3 application. The standalone image keeps running.

## Build and verify

- Run `make check` with a host C compiler for queue, flag and pool tests.
- Run `make` with the HollyHock 3 v2.2.2 SH4A toolchain and Python 3 for both images.
- The [single workflow](.github/workflows/exqlem.yml) builds in the HollyHock
  container, then runs [the boot harness](tools/boot.py) inside ExQlem.
  It records the image digest, TMU0 interrupt counts, serial logs, PPM screenshots and USB bridge traces.
  The harness exercises both targets independently and reports both failures if needed.

Before READY, the guest checks forced wake and mailbox deletion, then
runs two equal-rank tasks that spin until each has preempted the other.
A timed receive must also interrupt a lower-rank busy loop. CI checks the
markers, LCD pixels, SCIF echo, calibrated touch, keyboard, USB enumeration,
short and full bulk transfers, reconfiguration and HH3 return.

## Scope

Read the [port specification](specs/citron.md) for limits and USB requests.
The supplied [6809 manual](specs/micro-c-m6809.md) and
[COSMOPOLITAN manual](specs/cosmopolitan-3.3.md) describe historical systems.
They are implementation references. The archive did not include the full normative
CTRON C-11-01 specification. cITRON has no certification or binary compatibility
claim. The historical files retain their original notices.

## Compare cITRON and rush-7002

The [paired test kit](tools/kit/) builds both kernels and scores their serial
observations against [profile-specific expectations](tools/kit/cases.txt).
Open the GitHub Actions job summary for the comparison table. The citron
artifact includes both test ELFs, serial logs, JSON, Markdown and JUnit results.
Run `make compare` locally with the SH4A toolchain and ExQlem.

## Source formatting

Use `make format` to apply the repository style or `make format-check` to
verify it. This edition uses clang-format 23.1.8 for C and Ruff 0.17.8 for
Python. The historical references and hand-written assembly are excluded.
