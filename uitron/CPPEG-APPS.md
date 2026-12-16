# CPPEG application regression work

Combo: Manager PegComboBoxPrompt::DrawBk at 427055, PegComboBoxOpenButton::Draw
at 427353, PegComboBoxItemPrompt::DrawBk at 426852; firmware FUN_800fc2a0 and
PegComboBoxPrompt::Draw. The collapsed prompt remains white while open button
uses selected bitmap and the list highlights selection; the prompt's own
selection flag is independent.

Keyboard: firmware CPKeyboardInstanceFactory::virtual_020 gives (2,285,317,495);
FUN_800d5c50 creates portrait ABC notebook, FUN_80181e44 gives rows 11/11/11/9,
28-pixel advance, 33-pixel row advance, shift and caps. The bottom mode
key glyph is 0xee9e from ROM 0x9ed417. The portrait ABC view remains a
source-level approximation of CPSoftKeyboad_window; full outer nine-mode
math notebook remains unimplemented. Keyboard Test uses the same editor
and keyboard in a CPDialog.

Split: original CPMainFrame::TopAppRectangle, BottomAppRectangle,
FullAppRectangle, ShowSecondWindow, HideSecondWindow, SwapWindows
(Manager 361385, 361684, 361729, 362154; firmware 214710 and following).
CPSplitFrame keeps both modules alive while swapping or hiding one.
Resize/swap glyphs are reconstructed, not extracted firmware icons.

Task Manager: all 48 live TCB slots, explicitly marks unused slots, scroll
buttons and thumb, busy CPU tick share from kernel timer_irq, PEG allocator
heap usage (not whole system RAM). Charts use sampled values, no fake data.

Spreadsheet: preliminary SpreadSheetModuleWindow using a 40x8 bounded RAM
grid and CPScrollBar, formula-entry text, cell selection and commit, keyboard
toggle, horizontal navigation. The Manager AddUI at 980076 uses CPAlphaToolbar,
CPMultiButton and CPDropDownButton; these specialized spreadsheet controls
and formula calculation are not yet ported.

## Scrollbar, frame and spreadsheet fidelity

Mac Manager PegVScroll::Draw (456040), PegScrollButton::DrawBk (457007), PegScrollArrowButton::Draw (457205) match firmware VFT_Class_0199::virtual_038, VFT_Class_0200 and FUN_80116dd2. Original 24x24 arrow backgrounds at ROM a248ea/a24d6a and 8x8 masks a248ca..a248e2; white track and grey rounded thumb. Horizontal/vertical bars use the same implementation. Arrow hold repeats. Task names identify local PVOS task roles; IDs 8/9/10 are registered MMENU/ALERT/RESET. Unregistered slots have no name.

CPMainFrame owns top/bottom/active state, alternate zoom/swap messages 0x328/0x338, and active blue outline 0x45bc (Manager DrawActiveBorder at 364025). The on-screen Size/Swap status controls are emulator-accessible substitutes for system touch controls, not claimed stock bitmaps. Spreadsheet and Program output use AttachSecondWindow; original keypad-specific split states 2/4 and full focus ownership are not fully reconstructed. Program output is explicitly an interpreter stub.

Spreadsheet menu descriptions at ROM 0xb01930, File 0xb015b0, Edit 0xb01810, Graph 0x8c1b2c7c, Calc 0x8c1ae48c. AddUI (Manager 980078 / firmware VFT_Class_0908::virtual_29c) gives the twelve toolbar masks and IDs. Unsupported formatting/calculation entries remain disabled, nested menu items are flattened where the PEG menu port does not support submenus. Plot uses bounded integer data from the selected column, not the original statistics engine. The grid supports inserting/deleting rows/columns and both scroll directions.
