# rush7002 HH3 mini OS (experimental, non-flashable)

Retains rush7002's six-task µITRON scheduler and original PVOS keyboard/touch
mailbox routes. Task 8 translates packets for HH3 task 11. Native R61523 LCD
refresh; the PEG C/C++ desktop is **not linked** in this build.

## Memory plan

| Region | Address |
| --- | --- |
| VRAM | 0x8c000000 (320x528 RGB565) |
| Verified original 7002 debug font | 0x8c252800 (18,432 bytes) |
| HH3 heap | 0x8c280000 .. 0x8c900000 |
| µITRON stacks | 0x8c900000 .. 0x8ca00000 |
| fls0 writable overlay | 0x8ce80000 .. 0x8cfc0000 |
| HH3 boot descriptor | 0x8cfc0000 |
| uITRON mini OS | 0x8cfd0000 .. 0x8cff0000 |
| High-load HH3 | 0x8cff0000 .. 0x8d000000 |

## Build and run on Windows PowerShell

Use the HollyHock cross-toolchain (never distro gcc-sh4-linux-gnu).
Clone this feature branch and place your own fw3070.bin, fls0 directory
and HH3 in the working directory.

```powershell
docker run --rm --entrypoint make -v "${PWD}:/src" -w /src ghcr.io/classpaddev/hollyhock-3:v2.2.2 rush-hh3
python tools\test_7002_debug_font.py --rom .\fw3070.bin --atlas .\font-atlas.ppm
python tools\pack.py --firmware build\rush-hh3.elf --hh3 apps\CPHexEditor.hh3 --root fls0 --writable --debug-font-rom .\fw3070.bin --out build\rush-hexeditor.elf
& "$HOME\Downloads\ExQlem-windows-x86_64\bin\qemu-system-sh4eb.exe" -M classpad -kernel build\rush-hexeditor.elf -serial stdio -monitor none -nic none
```

Change to `-M classpad,vram=0x0c000000` for a direct VRAM
screenshot. The resulting ELF is not a flashable ROM.

## Original 7002 debug font

The exact 96 x 8 x 12 RGB565 glyph array is at dump file offset
0x633f50 (CPU address 0x80633f50), 18,432 bytes, black=0x0000 and
white=0xffff. Glyph SHA-256:
3e775e3a74942176cf5901957496dacaf0542836fc156a20d4a1e1cea8d5a7bf.
Expected full ROM SHA-256:
a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d.
The packer includes *only* this table from the user's local ROM dump.
No ROM or proprietary font bytes are committed.

The original 0x80000000 system method addresses in the ClasspadDev
v02.01.7002.0001 addresses.json are reverse-engineering references,
**not callable ROM functions** when booting this stripped kernel.
This backend provides independent native implementations.

## CI and limitations

.github/workflows/rush-hh3.yml builds with HollyHock, launches
unmodified Tetris with ExQlem and captures actual QMP screenshots.
The strict input test requires four KIU key events delivered to
GetInput and the framebuffer to change after the start prompt.
Pixel-perfect equivalence to a physical calculator remains unverified.
The touch gesture, ABI and HexEditor integration tests are being
developed. PEG stays dormant. Do not flash to hardware.
