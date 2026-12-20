# Reusable ROM-free ClassPad HH3 autolaunch

This is a **headless synthetic OS stub**, not a new on-device launcher or a
complete emulation of the Casio OS. It follows YAL's ELF-first HH3 contract:
static big-endian ELF32 SH, every PT_LOAD including zero-filled BSS, and
`int entry(int argc, char **argv, char **envp)` with HHK symbol-table env.
It does **not** link or copy YAL's UI. The host packer loads the segments
into a combined ExQlem ELF before starting the firmware; the stub calls
the app entry directly. Original HH3 payload bytes are preserved.

GitHub Actions workflow `reusable-hh3-stub.yml` publishes
`classpad-hh3-autolaunch-stub` (`firmware.elf` and map). It builds with
`ghcr.io/classpaddev/hollyhock-3:v2.2.2`, using the HollyHock SH4A
compiler and `-fno-leading-underscore` for the synthetic firmware
assembly. **No distro gcc-sh4-linux-gnu is needed.**

```sh
# Use the downloaded firmware.elf and *your* existing Addin.hh3.
docker run --rm --entrypoint python3 -u "$(id -u):$(id -g)" \
  -v "$PWD:/src" -w /src ghcr.io/therainbowphoenix/exqlem:latest \
  tools/run_hh3.py --firmware firmware.elf --hh3 Addin.hh3 \
    --out evidence/addin --expect-return 0
```

The runner produces `combined.elf`, serial.log, registers.txt,
report.json, stderr.log, and real 320x528 QMP framebuffer snapshots.
Add `--expect-log 'IVK: PASS 7/7'` for serial assertions. For apps
that wait for EXE, add `--action key:ret --action wait:2`. For an app
with no return, omit `--expect-return`.

Multi-segment support: PT_LOAD segments may span the low app region
`0x8c052800..0x8c1fffff` and high region
`0x8c280000..0x8ce7ffff`, provided they don't overlap one another,
the firmware or any reserved OS structures. The stub heap is capped at
the **lowest** PT_LOAD address inside its heap range, so a separate
data segment is never silently overwritten by malloc. Apps with too
little remaining heap are explicitly rejected. This isn't arbitrary
segment relocation: fixed-address ELF layouts that collide with
firmware, framebuffer, ROM guard, LCD backup or debug font are rejected.
Apps needing services beyond the stub's implemented APIs may fail
and should be diagnosed from serial output, not labeled emulator bugs.

Build locally (optional):
```sh
docker run --rm --entrypoint /bin/bash -u "$(id -u):$(id -g)" \
  -v "$PWD:/src" -w /src ghcr.io/classpaddev/hollyhock-3:v2.2.2 \
  -c 'make stub'
```
