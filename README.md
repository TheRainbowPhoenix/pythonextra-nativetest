# cITRON for ClassPad

Experimental, freestanding SH4A micro-C subset. Run `make check` on a host.
The sole GitHub Actions workflow builds both images in HollyHock 3 v2.2.2 and
runs the ExQlem ClassPad machine. Download the citron artifact for bare.elf,
citron.hh3, the packed ROM-free hh3.elf and per-target evidence.

The implementation follows Ohkubo's M6809 DISP/SCH queue order and Inaba's
COSMOPOLITAN locate and move modes. See specs/ for the supplied manuals and
historical interface declarations. See src/kernel.h for the reduced API.
This build uses cooperative scheduling and polling. It takes over peripherals
and runs indefinitely. Use in ExQlem only pending hardware validation.
