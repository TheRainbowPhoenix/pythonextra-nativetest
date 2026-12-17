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

## Notebook, System settings and variable browser

PegNotebook::DrawBk (Manager 442079-442242) supplies shared asymmetric corner pixels and side lines; DrawTabs (441949) places all tabs at the same top coordinate. CPHNotebook::CalculateTabPositions (370893) specifies height 31, four equal-width tabs for the inner ABC keyboard. ROM strings 0x13e/0x14f/0xa76/0xa77 are abc/Greek/Math/Symbol; outer nine-mode mathematics notebook is separate and is not yet fully ported. PowerPropertyPopup (772518), EndingScreenPopup (1162405), ImaginaryCharPopup (765748 and SH 279494) supply original menu text and choices. Hollyhock Launcher is the patched ROM title of ImaginaryCharPopup, not an actual add-in launcher in this port. Power and picture choices are session configuration only; no power-off or picture storage driver. VariableManagerMain (1084671) and SearchDialog (956463) guide the compact MCS browser; toolbar is a demo extension using existing PEG icons, not claimed stock bitmap order. Filter, next, preview, scroll and text keyboard use the existing bounded MCS store.

## 7002 Settings geometry

The SH notebook calculation (VFT_Class_0192::virtual_248, line 251763)
and DrawTabs (VFT_Class_0103::virtual_230, 251441) establish the tab advance
as max(24, longest text width) + 8 and height as font height + 8. The
extracted StockFont3 has 16px height and a 91px Main Memory label; the
Settings module starts at (3,69), so the three tabs advance by 99px and
the selected seam is at y=93. Page clients start three pixels below
that seam. The ROM palette at RAM 0x8c1a41bc / file 0xebbf68 is now
included in tools/extract_cppeg_theme.py. Narrow notebooks temporarily
compress tabs instead of implementing the original PegTabSpinButton.

Application menu layout follows VFT_Class_0181::virtual_1c4 (246862),
VFT_Class_0182::virtual_194 (247989) and FUN_80102eb6 (248373): x=3,
y=2, text-width + 10 advance, 24px button height, submenu aligned to
the triggering button and y=27. FUN_80100662 supplies the popup width
and separator geometry. Settings popup entries for unported functions
remain disabled. The menu and tab screenshot assertions check these
source-derived coordinates, not a stock-ROM screenshot comparison.

## System menu hierarchy (7002)

Firmware initialized RAM table 0x8c1a5ed4 points to 0x8c1a5d44;
0x8c1a5ef4 points to the alternate 0x8c1a5e14. The Power Properties
entry (language 0x3d6) points to 0x8c1a5ce4 with Battery (0xa9e,
command 0x401) and Power (0xa9d, command 0x3f8). About (0xa64)
points to 0x8c1a5d14 with User Name and Version. The English pointer
table is at file offset 0x8c0aec. Menu order now follows the non-USA
variant; MCS Browser is an explicit port extension. User Name remains
disabled, not a fake implementation. One cascading level is implemented
with nested pointer capture and cleanup; keyboard menu navigation and
arbitrary-depth cascades remain future work.

## Econ / Financial application

SH FUN_8026b5dc (523155) and Manager FinancialCalculationMenuPage (519333)
provide the 15 labels (English language IDs 0x6c3..0x6d1), button IDs
0xb54..0xb62 and 20-pixel margins. The current 24-pixel row spacing is an
intentional readability adaptation to the existing CPPEG button renderer.
Manager FinancialModuleWindow::AddUI (510977) establishes back, forward,
cut/copy/paste and a drop-down toolbar. The port uses existing toolbar icons
as substitutes; the original history/CPDropDownButton is not yet ported.
FinancialPage::AddField (513411) establishes left labels or solve buttons
and numeric edits starting near x=100. Simple Interest (514116) uses
N/I%/PV/SI/SFV and 360/365-day basis (_simp_calc_si and _simp_calc_sfv,
504350/504407). Cost/Sell/Margin (516007) uses three solve fields.
Break-Even Point (517395) supplies the seven field IDs 0x2e..0x34.
The current graph is a calculated revenue/cost preview, not stock plot
fidelity. Other catalog entries are disabled. The numeric backend uses
bounded four-place decimal fixed point, not the original OBCD engine; only the
explicit solve operations in econ.cpp are supported. Data is session-only
and reset on page navigation. The format dialog implements day basis only.

UI catalog to port next: CPOBCDEdit and CPIntEdit (Manager 931006 and
FinancialPage::AddField); CPDropDownButton/CPButtonGrid (341843/340787);
PegButtonStatusBar (510941); FinancialCalenderTabPage and AddDateField
(513603/513778); Cash Flow list editor (514825); page history and persistence
(FinancialDocument 508731 onward); compound interest, amortization, interest
conversion, day count, depreciation, bond calculation, margin of safety,
operating/financial/combined leverage, quantity conversion. Existing PEG
text fields and dialogs are reused instead of duplicating a second toolkit.
