# PythonExtra native test

Bare-metal **big-endian SH4/SH4AL-DSP**, not the host MicroPython simulator. The goal is to launch the unchanged PythonExtra.hh3 under ExQlem and validate the real application file-selector startup, with serial evidence and VRAM/register dumps. No proprietary OS ROM required.

## Run

Install the SH4 cross compiler (Ubuntu: gcc-sh4-linux-gnu binutils-sh4-linux-gnu) and runtime libraries for ExQlem. Download the pinned binaries:
```sh
gh run download 47701044847 -R TheRainbowPhoenix/ExQlem -n ExQlem-linux-x86_64 -D artifacts/exqlem
tar -xzf artifacts/exqlem/ExQlem-linux-x86_64.tar.gz -C artifacts/exqlem
gh run download 48412298667 -R TheRainbowPhoenix/PythonExtra -n PythonExtra.hh3 -D artifacts/pythonextra
make run HH3=artifacts/pythonextra/PythonExtra.hh3 QEMU=artifacts/exqlem/bin/qemu-system-sh4eb
```
Use ROOT=path/to/fixture for a custom read-only filesystem (512 KiB, ASCII names, nested folders). The loader validates ELF32 MSB SH ET_EXEC PT_LOAD bounds, refuses dynamic ELF and overlapping regions, and keeps the original HH3 segment bytes unchanged. The combined ELF starts the firmware and calls the original entry with the HH3 launcher ABI.

## Memory map
| Address | Purpose |
| --- | --- |
| 0x80020020 / 0x814fffe0 | Synthetic OS identity and HHK guard |
| 0x8c000000–0x8c0527ff | 320×528 RGB565 VRAM |
| 0x8c052800–0x8c1fffff | HH3 executable/data |
| 0x8c200000–0x8c27ffff | Embedded read-only filesystem |
| 0x8c280000–0x8ce7ffff | 12 MiB coalescing heap |
| 0x8cfc0000 | Boot descriptor |
| 0x8cfd0000–0x8cfeffff | Firmware and exception vectors (launcher reservation) |
| 0x8cfcfff0 | Initial stack (below launcher and outside gint VBR) |
| 0x8cfbfff0 | Emergency exception stack |
| 0x8cffef00–0x8cffffff | gint interrupt-vector table (reserved) |

The synthetic firmware exports HHK_SYMBOL_TABLE and HHK_SYMBOL_TABLE_LEN with a real big-endian address table, memory allocation, atomic File_* and File_Find* read-only services. It records actual guest file searches and rejects writes. No simulated menu is drawn. A successful test requires the guest to enumerate hello.py and apps/nested.py, resolve the exact hello.py file with its correct byte size, close its search handle, and produce nonuniform real VRAM pixels. The inspector exports vram.ppm from the native RGB565 framebuffer. A VRAM dump is not proof of correct ClassPad screen output: the pinned ExQlem machine is EX-word, with different LCD and input hardware. Interrupt, TMU, MMU, LCD DMA and touch initialization may need follow-up adaptation. Unexpected exceptions and unsupported services are failures; CI uploads raw logs and registers even on failure.

## Sources and ABI
- [Hollyhock Custom Launcher ELF loader](https://github.com/TheRainbowPhoenix/Hollyhock-Custom-Launcher/blob/main/src/loaders/elf/loading.cpp) and setupEnvironment in src/setup.cpp: executable entry ABI, reserved area and environment.
- [Hollyhock-3 SDK](https://github.com/ClasspadDev/hollyhock-3/tree/main/sdk): symbol encoding, File_Stat and BFile_FindInfo signatures, 7002 guard.
- [ExQlem pinned build](https://github.com/TheRainbowPhoenix/ExQlem/actions/runs/47701044847), commit 0c773162bafb0fe1b940990a64fa635065f56d87, hw/sh4/exword.c: physical RAM, CPU reset and serial MMIO.
- Provided CBasic sh4/crt0.S, link.ld and main.c informed big-endian entry, stack and SCIF serial; provided newlib-cp2-hhk3 sys/sh4 crt0.S, syscalls.c and cas_file.h informed startup and file ABI. This implementation uses fresh code, not the original Casio ROM or absolute ROM syscall addresses.

The first boot succeeded in [CI run 48416159270](https://github.com/TheRainbowPhoenix/pythonextra-nativetest/actions/runs/48416159270): the actual HH3 rendered its Files menu and enumerated the nested fixture. That run exposed an exact-name lookup bug (incorrect file size); the stronger regression now requires correct metadata. The pinned machine still lacks faithful ClassPad display/input timing.

## Native ClassPad runtime work

The synthetic allocator now implements the four-byte payload-size header expected by HH3 realloc. Direct boot hands off with IMASK=0; the application sets up its own interrupt vectors and drivers. The stack is deliberately below the firmware, never in the app's reserved VBR. The emulator needs SH7305 CPUOPM.INTMU semantics (IRQ priority copied to live SR.IMASK after saving SSR). The runtime is intended for ROM-free testing; no original Casio firmware bytes are included.

`tools/run.py` verifies the file selector using the ClassPad machine. `tools/execute.py` tests the real HH3 importing `fixtures/execute/hello.py` by checking a file open and guest-rendered marker pixels. This is a separate stronger test; boot or enumeration alone is not execution. See the workflow evidence for results.
