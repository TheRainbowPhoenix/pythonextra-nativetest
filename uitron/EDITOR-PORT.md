# Program editor and Notepad GUI

The two launchers use the same titleless CPMainFrame, CPModuleWindow, multiline
editor, and soft keyboard, retaining independent in-memory documents. Text uses
StockFont1, chrome StockFont3. The keyboard is a source-level reconstruction
using 7002 QWERTY/alphabetic strings and a panel at y=285..495, not a byte-exact
port of every original keyboard mode. The keys send characters, space, delete,
EXE/newline and cursor moves. Shift and alphabetic layout are supported.
Raw KEYSC 0xb3 is the firmware HM_SYS_KEYBOARD event (0x2e); key-down toggles
the active editor, while repeats and release are consumed. ExQlem host Ctrl
maps to KEYSC row 5 column 7. Program tokenization, execution, file persistence,
clipboard and additional math keyboard modes are not implemented.
The public Manager release asset was downloaded by CI (46,055,991 bytes,
SHA256 1adf65eb79a80e092cb62bc27e0ca61416ea590f5f2a5d76622e53bef39282a2).
Manager decompile lines 353776-353777 confirm the exact QWERTY strings;
its named CPKeyboardInstance and CPSoftKeyboad_window classes confirm the
same show/hide architecture. Firmware key translation is at 250146-250152.
Communication now uses the CPModuleWindow 0x8410 border and InversionBkCP
palette (0x8c1a420e); selected text and open arrow use black without shadow.
