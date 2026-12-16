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
