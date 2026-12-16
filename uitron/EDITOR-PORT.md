# Program application port (rush-7002)

Replaces the preliminary Notepad screen with the original Program application split: ProgLoader and ProgEditor. The loader selects Folder, Name and Parameter; the editor has a name/type/parameter header and a multiline source buffer. The toolbars share CPPEG's bitmap button renderer and use 29x24 monochrome masks extracted from fw3070. Loader IDs: edit BB9, new BBF, open BC0, run BBE, output BBA, Main BBB, Variable Manager BBD.

## References
- Manager decompile: ProgLoader constructor near line 888521; ProgAplWindow near 1159253.
- SH firmware: FUN_8032f180 (loader); FUN_80330762 (loader toolbar); ProgEditor::ProgEditor near line 729174; ProgEditor::virtual_29c near line 730356.
- ABC keyboard: CPSoftKeyboad_window; character page pointer tables 0x8c1a6bf0..0x8c1a6c14; FUN_8018272a. CPKey normal face uses the 29x34 RGB565 ROM skin at 0xa16fa4. Selected skin and notebook tabs reuse reconstructed PEG drawing.
- Hardware keyboard toggle: KEYSC raw 0xb3 (host Ctrl in ExQlem).

## MCS stub
RAM store: four folder slots, twelve file slots, names of up to eight ASCII characters, 1024 UTF-16 code units per source, 64 per parameter. Seed records main/hello and library/demo. Create files/folders, select, edit, save and reopen in the same boot. No on-disk MCS compatibility or persistence after reboot. Run and output are stub commands, not a BASIC interpreter. Main and Variable Manager disabled. Cut/copy operate on the whole document for now. Search/replace and the full standard mathematics keyboard notebook remain to be ported.

## Emulator validation
tools/test_peg_cpp.py exercises folder/name dropdowns, source editor, physical keyboard key, tap input, save, new-file dialog, return to loader and close. Both LCD and direct VRAM paths are checked. The desktop task counters are volatile and only their narrow region is masked for parity. Stock firmware is not yet runnable beyond splash in this ExQlem build; pixel-level fidelity to a stock live Program screen is not verified.
