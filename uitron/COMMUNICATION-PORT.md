# 7002 Communication module

Source map (OS_02.01.7002.fls.c): FUN_80155cb4 launches the application; FUN_801576d4
builds the titleless CPMainFrame; FUN_80155e28 constructs CPModuleWindow and
three toolbar buttons; FUN_80156478 draws Current Setting; VFT_Class_0290
virtual_02c dispatches Setup (0xc948), Transmit (0xcec8), Receive (0xd508).
FUN_8020961a constructs the Communication setup dialog. The Set, Cancel,
Default and combo IDs follow this constructor. The current launcher is the
Tasks View menu, not a reconstruction of the entire MMENU icon grid.

Full app client (3,69,316,495), menu 28px, toolbar 37px, status 28px.
The exact RGB565 toolbar backgrounds at ROM offsets 0xa28c6a and 0xa297f2,
combo backgrounds 0xa21022 and 0xa21536, and 29x24 monochrome glyphs at
0x9fba50, 0x9fbab0 and 0x9f8bb0 are extracted in cppeg_toolbar.inc.
The palette and 2px glyph shadow reuse CPPEG. Radio assets are unchanged:
their 576 RGB565 words each match the firmware; the surrounding thin
list frame now uses the firmware 0x8410 border.

Settings are in-memory only. Transmit/Receive currently offer an explicitly
labelled raw SCIF diagnostic using the existing firmware/serial.c driver,
not the CASIO MCS transfer protocol. The driver is built in polling mode
because PVOS uses a different interrupt dispatcher. Debug trace is
suppressed while the diagnostic owns SCIF. The USB selection is UI only;
USB driver, MCS file selection, transfer framing, wakeup negotiation,
OS Update, Exam Mode, and the common third toolbar action are not ported.
The third icon and unsupported menu entries are disabled.
