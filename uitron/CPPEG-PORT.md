# CPPEG / 7002 UI port

This is a native C++ source-level compatibility layer on the existing PEG 1.0
presentation manager and RGB565 screen, not an ABI-compatible replacement for
the Hitachi C++ compiler or an extracted executable library.

## Firmware evidence

Input: `fw3070(1).bin` (SHA-256
`a475ebdd303b5adf03f0d2b2c679fb55efd0a4c83d9492c9d2c70916b429755d`).
The ASCII marker `CPPEG Library Version 3.00` occurs at file offset
`0x9f1150`. In `OS_02.01.7002.fls.c`, the initialized RAM copy is
`libc_memcpy0(&DAT_8c1a2a40, &DAT_80eba7ec, 0x13658)`.
The ROM base is 0x80000000. For this initialized data segment, file offset is
`0xeba7ec + (ram_address - 0x8c1a2a40)`. The original big-endian RGB565
tables can be reproduced with:

    python3 tools/extract_cppeg_theme.py 'fw3070(1).bin'

| Table | RAM address | File offset | Words |
| --- | --- | --- | --- |
| Popup | 0x8c1a4188 | 0xebbf34 | 6 |
| Menu | 0x8c1a41e4 | 0xebbf90 | 9 |
| Status | 0x8c1a41f6 | 0xebbfa2 | 6 |
| Title | 0x8c1a427c | 0xebc028 | 12 |

Cross-reference the decompile's PegScreen::MenubarPatternBkCP,
PegScreen::StatusbarPatternBkCP, FUN_8012165c (title pattern), PegButton
constructor and Message, PegTextButton, PegTitle, CPMainFrame::FullAppRectangle,
CPWindow, and CPModuleWindow. The supplied PEG 1.0 and PEG Lite headers inform
the source-level widget signatures and the existing branch supplies the
runtime. No firmware executable or vendor archive is added to the repository.

## Implemented

* PegButton and PegTextButton: pen capture, release/cancel, disabled state,
  click signals, repeat, down-action and themed face.
* PegMenuButton, PegMenu and PegMenuBar: description arrays, a single popup
  level, dispatch through PEG signals, outside dismissal and escape handling.
* PegTitle and PegStatusBar: drawing from firmware palette words; movable
  frame and close handling.
* CPWindow, CPModuleWindow and CPMainFrame: basic pointer/focus hooks,
  frame-owned chrome, client layout and one attached module, command routing,
  and FullAppRectangle using 7002 margins.
* Task and editor desktop examples use the frame; View > Refresh and Reset
  are actual widget commands. Original graphics and timer examples remain.

## Scope and verification

The scanline rendering is a source reconstruction using original palette
words; exact pixel parity, inactive title treatment, all drawing primitives,
the original SH vtable/structure layout, full module lifecycle, split windows,
nested menus, toolbar, notebook, scrollbars, dialogs, radio/check boxes and
other widgets remain unverified or unimplemented. This is the first
compatibility slice, not a complete CPPEG port.

The new sources were formatted with clangd's clang-format engine and
syntax-checked with host g++ against adapted PEG 1.0 headers. The CI target
build uses HollyHock 3 GCC 15 and ExQlem and checks clang-format 18. The
desktop test exercises menu opening, command dispatch, a palette pixel and
the prior graphics, timer, editing and movement regressions. The local
host syntax check is not a substitute for that target build.

## First-boot setup compatibility example

`cpdialog.hpp` and `cpdialog.cpp` add PegPrompt, PegRadioButton, PegCheckBox,
and CPDialog, including exclusive sibling radio selection and queued dialog
completion. A full-screen setup host starts before the existing desktop.
LanguageSelectPopup uses (10,0)-(308,358) in the decompile; SoftKeyPopup uses
(10,0)-(308,258). The five built-in languages come from LANG_CREATE_META;
keyboard choices come from SoftKeyPopup. English battery labels and the
confirmation wording were recovered from firmware strings. Battery window
bounds and layout are provisional. The session remembers selected indices
only; localization, soft keyboard implementation, battery hardware and
persistent first-boot flags are not wired to an OS settings store.

Four original 24x24 RGB565 radio button images are embedded in cppeg_radio.inc.
They come from firmware file offsets 0xa2b9fa (off), 0xa2b57a (on), 0xa2c2fa
(disabled off), 0xa2be7a (disabled on); their descriptors in initialized RAM
are at 0x8c1a74fc, 0x8c1a74ec, 0x8c1a751c and 0x8c1a750c. Transparent color
is 0x0410. The host adapts the flags to the existing native screen driver.
CI records real LCD frames for each stage and tests exclusive selection and
completion before continuing the original desktop interaction tests.

## CPPEG fidelity pass

UI chrome and setup labels now use the extracted sans-serif StockFont3, while the
editable entry explicitly uses StockFont1. The default CPPEG button face is a
source port of FUN_800f9e5a, with exact normal and pressed RGB565 palettes
from 0x8c1a4004 and 0x8c1a4028. Dialog borders follow FUN_800fef34
(0x8c1a40d0). The close controls use firmware native 24x24 images
at ROM offsets 0xa2d086 and 0xa2d506. The battery warning uses the 75x75
native bitmap at 0x9ea158 (descriptor 0x8c1a3c98), plus the original strings
and separate OK/Cancel actions in FUN_8013768c. Setup lists use a boxed
PegVertList with exclusive radio selection, matching the constructor structure;
row heights are fitted to the available client area rather than implementing
the entire original scrolling list subsystem. The battery selection keeps its
single centered Set button, but all setup titles expose a close control.
The Tasks View menu has a Full / Restore action using FullAppRectangle's
firmware margins (3,69)-(316,495). This is a full-size application frame,
not an implementation of the original MMENU application manager.

## Pixel fidelity: shadow text and dialog edges

PegThing constructors in 7002 (around decompile line 270377) initialize
normal text to RGB565 0x5acb, shadow color 0xe71c and shadowType 1.
FUN_801200d0 draws the shadow at (x,y+2) before the main glyph; radio buttons
explicitly enable this for the setup choices, and text buttons disable it
when selected. PegTitle uses the same shadow offset with black shadow.
The readonly setup text boxes opt in to this behavior without changing the
editor input widget. Dialog frames now draw all vertical lines before the
five horizontal top rows, with exact insets {1,1,2,3,4}; the seven bottom
rows match FUN_800fef34 and the palette at 0x8c1a40d0 (ROM 0xebbe7c).
The emulator test asserts exact corner and bottom pixels in all four dialogs,
plus foreground and shadow colors of the language prompt, radio and button.
