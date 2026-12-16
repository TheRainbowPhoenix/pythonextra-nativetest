# PEG 1.0 C++ port checkpoint

Exact local work preserved in tools/peg-cpp-checkpoint.zip (SHA-256
50c0c572ba0fd4cf35fa4e2435fb2203d3171f0f1103c0699cfc12cf30fe5e6f).
40 files, including the licensed PEG 1.0 source subset, compatibility shims,
original RGB565 L16Screen subclass, C++ application and stock 7002 font
extractor, generated PegFont objects and font hash manifest. The project owner
confirmed the extended source usage license. Do not treat this as an assertion
that the original OS or all fonts can be redistributed independently.

Local SH4 C/C++ compilation and linking succeeded. Runtime is not yet green:
the guest prints the early kernel startup messages followed by FAIL, before
the PEG C++ init marker. The screen capture is black. This is a work-in-progress
checkpoint, not a replacement for the existing green diagnostic GUI build.

The checkpoint CI expands the exact archive into source on rush-7002 and
builds the separate pegcpp.elf. Existing uitron targets remain unchanged.
The local build and replay scripts contain temporary paths from the original
environment and are retained as evidence, not portable build commands.
