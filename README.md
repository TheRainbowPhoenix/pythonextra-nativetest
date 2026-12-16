# Native ClassPad HH3 test OS (pythonextra-nativetest)

Bare-metal **big-endian SH4/SH4AL-DSP**, not the host MicroPython simulator. The goal is to launch the unchanged PythonExtra.hh3 under ExQlem and validate the real application file-selector startup, with serial evidence and VRAM/register dumps. No proprietary OS ROM required.

## Run

Install the SH4 cross compiler (Ubuntu: gcc-sh4-linux-gnu binutils-sh4-linux-gnu) and runtime libraries for ExQlem. Download the pinned binaries:
```sh
gh run download 48431887538 -R TheRainbowPhoenix/ExQlem -n ExQlem-linux-x86_64 -D artifacts/exqlem
tar -xzf artifacts/exqlem/ExQlem-linux-x86_64.tar.gz -C artifacts/exqlem
gh run download 48412298667 -R TheRainbowPhoenix/PythonExtra -n PythonExtra.hh3 -D artifacts/pythonextra
make run HH3=artifacts/pythonextra/PythonExtra.hh3 QEMU=artifacts/exqlem/bin/qemu-system-sh4eb
```
Use ROOT=path/to/fixture for a custom read-only filesystem (25,300,992 bytes / ~24.13 MiB packed capacity, including metadata; ASCII names, nested folders). The loader validates ELF32 MSB SH ET_EXEC PT_LOAD bounds, refuses dynamic ELF and overlapping regions, and keeps the original HH3 segment bytes unchanged. The combined ELF starts the firmware and calls the original entry with the HH3 launcher ABI.

The fixture capacity matches the reported ClassPad USB FAT volume size; this is a packed synthetic read-only filesystem, not a FAT disk image or USB mass-storage implementation. Use the ClassPad machine with its default 64 MiB NOR.

## Memory map
| Address | Purpose |
| --- | --- |
| 0x80020020 / 0x814fffe0 | Synthetic OS identity and HHK guard |
| 0x8c000000–0x8c0527ff | 320×528 RGB565 VRAM |
| 0x8c052800–0x8c1fffff | HH3 executable/data |
| 0x82000000–0x83820fff | Embedded read-only filesystem in RAM-backed NOR (25,300,992 bytes) |
| 0x8c200000–0x8c27ffff | Reserved RAM (formerly filesystem) |
| 0x8c280000–0x8ce7ffff | 12 MiB coalescing heap |
| 0x8cfc0000 | Boot descriptor |
| 0x8cfd0000–0x8cfeffff | Firmware and exception vectors (launcher reservation) |
| 0x8cfcfff0 | Initial stack (below launcher and outside gint VBR) |
| 0x8cfbfff0 | Emergency exception stack |
| 0x8cffef00–0x8cffffff | gint interrupt-vector table (reserved) |

The synthetic firmware exports HHK_SYMBOL_TABLE and HHK_SYMBOL_TABLE_LEN with a real big-endian address table, memory allocation, atomic File_* and File_Find* read-only services. It records actual guest file searches and rejects writes. No simulated menu is drawn. A successful test requires the guest to enumerate hello.py and apps/nested.py, resolve the exact hello.py file with its correct byte size, close its search handle, and produce nonuniform real VRAM pixels. The inspector exports vram.ppm from the native RGB565 framebuffer. The current test uses the ClassPad machine with direct framebuffer scanout. LCD controller DMA and touch functionality are separate from this test. Unexpected exceptions and unsupported services are failures; CI uploads raw logs and registers even on failure.

## Sources and ABI
- [Hollyhock Custom Launcher ELF loader](https://github.com/TheRainbowPhoenix/Hollyhock-Custom-Launcher/blob/main/src/loaders/elf/loading.cpp) and setupEnvironment in src/setup.cpp: executable entry ABI, reserved area and environment.
- [Hollyhock-3 SDK](https://github.com/ClasspadDev/hollyhock-3/tree/main/sdk): symbol encoding, File_Stat and BFile_FindInfo signatures, 7002 guard.
- [ExQlem pinned build](https://github.com/TheRainbowPhoenix/ExQlem/actions/runs/48431887538), commit edee795093c5bfa40e973846d3db1e0c507fcf9e, hw/sh4/exword.c: physical RAM, CPU reset and serial MMIO.
- Provided CBasic sh4/crt0.S, link.ld and main.c informed big-endian entry, stack and SCIF serial; provided newlib-cp2-hhk3 sys/sh4 crt0.S, syscalls.c and cas_file.h informed startup and file ABI. This implementation uses fresh code, not the original Casio ROM or absolute ROM syscall addresses.

The first boot succeeded in [CI run 48416159270](https://github.com/TheRainbowPhoenix/pythonextra-nativetest/actions/runs/48416159270): the actual HH3 rendered its Files menu and enumerated the nested fixture. That run exposed an exact-name lookup bug (incorrect file size); the stronger regression now requires correct metadata. That historical run used EX-word; the current native test uses ClassPad.

## Native ClassPad runtime work

The synthetic allocator now implements the four-byte payload-size header expected by HH3 realloc. Direct boot hands off with IMASK=0; the application sets up its own interrupt vectors and drivers. The stack is deliberately below the firmware, never in the app's reserved VBR. The emulator needs SH7305 CPUOPM.INTMU semantics (IRQ priority copied to live SR.IMASK after saving SSR). The runtime is intended for ROM-free testing; no original Casio firmware bytes are included.

`tools/run.py` verifies the file selector using the ClassPad machine. `tools/execute.py` tests the real HH3 importing `fixtures/execute/hello.py` by checking a file open and comparing all 168,960 guest-rendered pixels against the expected pattern. Print before drawing because shell output repaints the display. This is a separate stronger test; boot or enumeration alone is not execution. See the workflow evidence for results.

Local validation with ExQlem build 48431887538 and firmware build 48432182242: unmodified HH3 opened and read the complete fixture, evaluated the arithmetic assertion, printed the greeting, and drew the exact 320×528 cyan/magenta pattern. No GDB guest-state edits were needed. The fixture loops intentionally to retain the screenshot. The filesystem is read-only and this is not a full ClassPad OS replacement.

## Generic single-app tests

PythonExtra remains a compatibility regression; the boot descriptor now supplies the original app filename to the HH3 entry ABI. No app is relinked, patched, or replaced by the launcher. An arbitrary static big-endian ClassPad HH3/ELF fitting the reserved app range can be packed:

```sh
make all
python3 tools/pack.py --firmware build/firmware.elf --hh3 MyAddin.hh3 --root fixtures/root --out build/myaddin.elf
python3 tools/app_run.py --qemu /path/to/qemu-system-sh4eb --kernel build/myaddin.elf --out build/myaddin --action wait:2 --action tap:100:200 --action wait:1 --require-screen-change
```

Omit --root for an empty fixture. The generic runner captures the serial stream, CPU registers, actual framebuffer and QMP input actions. Add --expect-log for required guest output and --expect-return 0 for an app that exits. A rendered screen alone is not proof of functionality; use app-specific assertions. The legacy PE: serial prefix is retained for existing scripts. No raw-flash/Fygue filesystem, writable storage, full OS task scheduler, or proprietary ROM is provided. Applications using direct hardware paths may uncover missing ExQlem peripherals or require additional OS services.

The local reference OS identifies 02.01.7002 at binary offset 0x20020 and HHK guard at 0x14fffe0; the stub supplies synthetic strings and emulator-calibrated touch coefficients, not copied firmware. Do not commit the reference OS or firmware dumps.

### Experimental PVOS 7002 boot

[The µITRON target](uitron/README.md) builds a separate big-endian ClassPad
kernel with six tasks. Run `make test-uitron QEMU=/path/to/qemu-system-sh4eb`
with ExQlem. The default HH3 build is unchanged.
