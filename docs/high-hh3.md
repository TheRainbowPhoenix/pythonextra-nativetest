# High-linked HH3 compatibility
The two SPU add-ins use 0x8cc80000 and a separate high-load region ending at
0x8ce80000. The firmware now selects its heap ceiling based on the entry;
ordinary low-linked PythonExtra retains the old heap. Mixed-range segments
are rejected. 0x8c200000..0x8c252800 holds the LCD backup, 0x8c252800..0x8c257000
holds the 96 ASCII 8x12 RGB565 debug glyphs. Both precede the heap.

Build with make; pack with tools/pack.py, optionally --debug-font-rom
/path/to/local/7002.bin for exact glyphs from the supplied local ROM. The
ROM is not part of this repository. Debug_Printf covers common integer,
string and character formats, not full printf. Debug_WaitKey polls numeric,
clear and EXE keys; touch and OS event queues are not implemented here.

Run python3 tools/test_high_hh3.py for range/font regressions. Use SPUcomm
with a SCIF socket and its serial host client. SPUtr is a separate
file-driven runner: provide a suitable spu/*.container.bin fixture.
The filesystem remains read-only. This branch is experimental pending
full native integration and CI; no claim that arbitrary HH3s are supported.
