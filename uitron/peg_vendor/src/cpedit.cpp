#include <gui/peg/cpcontrols.hpp>
#include <gui/peg/mcs_stub.hpp>

extern PegFont StockFont1;
extern PegFont StockFont3;
extern "C" void trace(const char *);

namespace {
constexpr WORD KeyBase = 0x300;
constexpr WORD KeyShift = 0x340, KeyAlphabet = 0x341, KeySpace = 0x342, KeyBack = 0x343,
               KeyEnter = 0x344, KeyLeft = 0x345, KeyRight = 0x346;
constexpr WORD CmdClose = 0x350, CmdKeyboard = 0x352, CmdNewFolder = 0x353;
constexpr WORD CmdEdit = 0xbb9, CmdNew = 0xbbf, CmdOpen = 0xbc0, CmdRun = 0xbbe;
constexpr WORD CmdOutput = 0xbba, CmdMain = 0xbbb, CmdVariable = 0xbbd;
constexpr WORD CmdBack = 0xf05, CmdSave = 0xbc1;
constexpr WORD CmdCut = 0x402, CmdCopy = 0x403, CmdPaste = 0x404;
constexpr WORD FolderId = 0xbcb, FileId = 0xbcc;
constexpr WORD DialogResult = FIRST_USER_MESSAGE + 43;
constexpr WORD CursorLeft = 608, CursorRight = 609, CursorUp = 606, CursorDown = 607;
const TCHAR lower[] = u"1234567890-qwertyuiop@asdfghjkl;:zxcvbnm,.";
const TCHAR upper[] = u"!\"#$%&'()^=QWERTYUIOP/ASDFGHJKL+*ZXCVBNM<>";
const TCHAR abc[] = u"1234567890-abcdefghij@klmnopqrs;:tuvwxyz,.";
const TCHAR ABC[] = u"!\"#$%&'()^=ABCDEFGHIJ/KLMNOPQRS+*TUVWXYZ<>";

void Redraw(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

class PegTextEditor : public PegThing {
  public:
    explicit PegTextEditor(const PegRect &rect) : PegThing(rect, 0, FF_NONE) {
        Type(TYPE_EDITBOX);
        AddStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
        Layout();
    }

    void Clear() {
        size_ = cursor_ = top_ = 0;
        text_[0] = 0;
        Refresh();
    }

    const TCHAR *Value() const {
        return text_;
    }

    void Load(const TCHAR *value) {
        MCS::Copy(text_, value, Capacity);
        size_ = 0;
        while (text_[size_]) {
            ++size_;
        }
        cursor_ = top_ = 0;
        Refresh();
    }

    bool Input(WORD key) {
        if (key == CursorLeft) {
            if (cursor_) {
                --cursor_;
            }
        } else if (key == CursorRight) {
            if (cursor_ < size_) {
                ++cursor_;
            }
        } else if (key == CursorUp || key == CursorDown) {
            unsigned row = CursorRow();
            if ((key == CursorUp && row) || (key == CursorDown && row + 1 < rows_)) {
                unsigned col = cursor_ - starts_[row];
                row = key == CursorUp ? row - 1 : row + 1;
                unsigned end = EndOf(row);
                cursor_ = starts_[row] + col;
                if (cursor_ > end) {
                    cursor_ = end;
                }
            }
        } else if (key == 8) {
            if (cursor_) {
                --cursor_;
                for (unsigned i = cursor_; i < size_; ++i) {
                    text_[i] = text_[i + 1];
                }
                --size_;
                trace("PEG editor erase\n");
            }
        } else if (key == 10 || (key >= 32 && key < 0xf000)) {
            if (size_ == Capacity) {
                return true;
            }
            for (unsigned i = size_; i > cursor_; --i) {
                text_[i] = text_[i - 1];
            }
            text_[cursor_++] = key;
            text_[++size_] = 0;
            char report[] = "PEG editor input X\n";
            report[17] = key == 10 ? '~' : char(key);
            trace(report);
        } else {
            return false;
        }
        Refresh();
        return true;
    }

    void Resize(PegRect rect) override {
        PegThing::Resize(rect);
        Layout();
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType == PM_LBUTTONDOWN) {
            SIGNED y = mReal.wTop + 4;
            unsigned row = top_;
            while (row + 1 < rows_ && y + Height() <= message.Point.y) {
                ++row;
                y += Height();
            }
            cursor_ = starts_[row];
            SIGNED x = mReal.wLeft + 4;
            while (cursor_ < EndOf(row) && x + WidthOf(text_[cursor_]) / 2 < message.Point.x) {
                x += WidthOf(text_[cursor_++]);
            }
            Refresh();
            return 0;
        }
        if (message.wType == PM_KEY && Input(message.iData)) {
            return 0;
        }
        return PegThing::Message(message);
    }

    void Draw() override {
        BeginDraw();
        Rectangle(mReal, PegColor(0x8410, WHITE, CF_FILL), 1);
        SIGNED y = mReal.wTop + 4;
        SIGNED height = Height();
        unsigned cursorRow = CursorRow();
        PegColor ink(BLACK, WHITE, CF_NONE);
        for (unsigned row = top_; row < rows_ && y + height <= mReal.wBottom;
             ++row, y += height) {
            unsigned end = EndOf(row);
            if (end > starts_[row]) {
                DrawText({SIGNED(mReal.wLeft + 4), y}, text_ + starts_[row], ink, &StockFont1,
                         end - starts_[row]);
            }
            if (row == cursorRow) {
                SIGNED x = mReal.wLeft + 4;
                for (unsigned i = starts_[row]; i < cursor_ && i < end; ++i) {
                    x += WidthOf(text_[i]);
                }
                Line(x, y, x, y + height - 3, PegColor(BLACK, WHITE, CF_NONE));
            }
        }
        EndDraw();
    }

  private:
    static constexpr unsigned Capacity = 1024;
    TCHAR text_[Capacity + 1]{};
    unsigned starts_[Capacity + 2]{};
    unsigned size_ = 0, cursor_ = 0, rows_ = 1, top_ = 0;

    SIGNED Height() {
        return TextHeight(u"A", &StockFont1) + 3;
    }

    SIGNED WidthOf(TCHAR c) {
        TCHAR glyph[] = {c, 0};
        SIGNED width = TextWidth(glyph, &StockFont1);
        return width > 0 ? width : 1;
    }

    unsigned CursorRow() const {
        unsigned row = 0;
        while (row + 1 < rows_ && starts_[row + 1] <= cursor_) {
            ++row;
        }
        return row;
    }

    unsigned EndOf(unsigned row) const {
        unsigned end = row + 1 < rows_ ? starts_[row + 1] : size_;
        if (end > starts_[row] && text_[end - 1] == u'\n') {
            --end;
        }
        return end;
    }

    void Layout() {
        rows_ = 1;
        starts_[0] = 0;
        SIGNED used = 0;
        for (unsigned i = 0; i < size_; ++i) {
            if (text_[i] == u'\n') {
                starts_[rows_++] = i + 1;
                used = 0;
            } else {
                SIGNED width = WidthOf(text_[i]);
                if (used && used + width > mReal.Width() - 10) {
                    starts_[rows_++] = i;
                    used = 0;
                }
                used += width;
            }
        }
        unsigned row = CursorRow(), visible = 1;
        while (SIGNED(visible + 1) * Height() <= mReal.Height() - 8) {
            ++visible;
        }
        if (top_ > row) {
            top_ = row;
        }
        if (row >= top_ + visible) {
            top_ = row - visible + 1;
        }
    }

    void Refresh() {
        Layout();
        Redraw(*this);
    }
};

// CPKey::DrawBk uses this original 29x34 RGB565 skin (ROM 0xa16fa4).
// Rows are represented as palette runs to avoid copying 986 words into code.
constexpr COLORVAL keyColors[] = {0x8410, 0xce59, 0xdedb, 0xe73c, 0xef7d,
                                  0xffff, 0xf7be, 0xf79e, 0xffdf, 0xd69a};
const char *const keyRows[] = {
    "00000000000000000000000000000",
    "01111111111111111111111111110",
    "02222222222222222222222222220",
    "03445555555555555555555566220",
    "03446666666666666666666663320",
    "03444444444444444444444444420",
    "03444444444444444444444444420",
    "03477777777777777777777777420",
    "03466666666666666666666666420",
    "03466888888888888888888866420",
    "03468888888888888888888886420",
    "03468555555555555555555586420",
    "03468888888888888888888886420",
    "03466666666666666666666666420",
    "03444444444444444444444444420",
    "09999999999999999999999999990",
    "00000000000000000000000000000"
};
class CPKey : public PegButton {
  public:
    CPKey(const PegRect &rect, WORD id, const TCHAR *label)
        : PegButton(rect, id), label_(label) {
    }

    void Draw() override {
        BeginDraw();
        if (Pressed()) {
            CPPEG::DrawSelectionPattern(*this, mReal);
        } else {
            // Same edge pixels at all widths; repeat the middle run for wide keys.
            for (SIGNED y = 0; y < mReal.Height(); ++y) {
                unsigned row = y < 11 ? y : y < mReal.Height() - 5 ? 11 :
                               12 + y - (mReal.Height() - 5);
                const char *line = keyRows[row];
                SIGNED x = 0;
                while (x < mReal.Width()) {
                    auto pixel = [&](SIGNED pos) {
                        SIGNED src = pos < 7 ? pos : pos >= mReal.Width() - 7 ?
                                     29 - (mReal.Width() - pos) : 14;
                        return keyColors[line[src] - '0'];
                    };
                    COLORVAL c = pixel(x);
                    SIGNED end = x + 1;
                    while (end < mReal.Width() && pixel(end) == c) {
                        ++end;
                    }
                    Line(mReal.wLeft + x, mReal.wTop + y, mReal.wLeft + end - 1,
                         mReal.wTop + y, PegColor(c, 0, CF_NONE));
                    x = end;
                }
            }
        }
        SIGNED x = mReal.wLeft + (mReal.Width() - TextWidth(label_, &StockFont3)) / 2;
        SIGNED y = mReal.wTop + (mReal.Height() - TextHeight(label_, &StockFont3)) / 2;
        CPPEG::DrawShadowText(*this, {x, y}, label_, &StockFont3,
                              Pressed() ? BLACK : 0x5acb, !Pressed());
        EndDraw();
    }

  private:
    const TCHAR *label_;
};

class CPSoftKeyboard : public PegWindow {
  public:
    CPSoftKeyboard(const PegRect &rect, PegTextEditor *target)
        : PegWindow(rect, FF_NONE), target_(target) {
        SetColor(PCI_NORMAL, WHITE);
        AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
        const TCHAR *tabs[] = {u"abc", u"ABC", u"Math", u"Symbol"};
        for (unsigned i = 0; i < 4; ++i) {
            SIGNED x = mReal.wLeft + i * 78;
            Add(new PegTextButton({x, mReal.wTop, SIGNED(x + 76),
                                   SIGNED(mReal.wTop + 29)}, tabs[i], KeyAlphabet + 10 + i),
                FALSE);
        }
        unsigned index = 0;
        const unsigned lengths[] = {11, 11, 11, 9};
        for (unsigned row = 0; row < 4; ++row) {
            SIGNED x = mReal.wLeft + 3;
            SIGNED y = mReal.wTop + 33 + row * 33;
            if (row == 3) {
                Add(new CPKey({x, y, SIGNED(x + 28), SIGNED(y + 33)}, KeyShift, u"Shift"),
                    FALSE);
                x += 28;
            }
            for (unsigned col = 0; col < lengths[row]; ++col, ++index, x += 28) {
                labels_[index][0] = lower[index];
                Add(new CPKey({x, y, SIGNED(x + 28), SIGNED(y + 33)}, KeyBase + index,
                               labels_[index]), FALSE);
            }
            if (row == 3) {
                Add(new CPKey({x, y, SIGNED(x + 28), SIGNED(y + 33)}, KeyAlphabet, u"Caps"),
                    FALSE);
            }
        }
        SIGNED y = mReal.wBottom - 35;
        Add(new CPKey({4, y, 65, SIGNED(y + 33)}, KeyLeft, u"<"), FALSE);
        Add(new CPKey({67, y, 116, SIGNED(y + 33)}, KeyBack, u"Del"), FALSE);
        Add(new CPKey({117, y, 264, SIGNED(y + 33)}, KeySpace, u"Space"), FALSE);
        Add(new CPKey({265, y, 314, SIGNED(y + 33)}, KeyEnter, u"EXE"), FALSE);
    }

    void SetTarget(PegTextEditor *target) {
        target_ = target;
    }

    SIGNED Message(const PegMessage &message) override {
        WORD id = message.iData;
        if (message.pSource && message.pSource->Parent() == this &&
            message.wType == SIGNAL(id, PSF_CLICKED)) {
            if (id == KeyShift || id == KeyAlphabet || (id >= KeyAlphabet + 10 &&
                                                       id <= KeyAlphabet + 13)) {
                if (id == KeyShift) {
                    shift_ = !shift_;
                } else if (id == KeyAlphabet) {
                    caps_ = !caps_;
                } else {
                    tab_ = id - KeyAlphabet - 10;
                    shift_ = false;
                }
                UpdateKeys();
            } else if (target_ && id >= KeyBase && id < KeyBase + 42) {
                if (labels_[id - KeyBase][0]) {
                    target_->Input(labels_[id - KeyBase][0]);
                }
                if (shift_) {
                    shift_ = false;
                    UpdateKeys();
                }
            } else if (target_ && (id == KeySpace || id == KeyBack || id == KeyEnter ||
                                   id == KeyLeft || id == KeyRight)) {
                WORD key = id == KeySpace ? 32 : id == KeyBack ? 8 : id == KeyEnter ? 10 :
                           id == KeyLeft ? CursorLeft : CursorRight;
                target_->Input(key);
            }
            return 0;
        }
        return PegWindow::Message(message);
    }

  private:
    PegTextEditor *target_;
    bool shift_ = false, caps_ = false;
    unsigned tab_ = 0;
    TCHAR labels_[42][2]{};

    void UpdateKeys() {
        // The alphabetic pages use the ROM's QWERTY/ABC maps. The Math and
        // Symbol pages are a bounded text subset until CPCharKeyboard is ported.
        static const TCHAR math[] = u"1234567890-+*/=()[]{}^<>.,:;!?%&|~_";
        static const TCHAR symbol[] = u"1234567890-!@#$%^&*()_+{}[]:;<>?,./";
        const TCHAR *keys = tab_ == 0 ? ((shift_ != caps_) ? upper : lower) :
                            tab_ == 1 ? ((shift_ != caps_) ? ABC : abc) :
                            tab_ == 2 ? math : symbol;
        unsigned n = 0;
        while (keys[n] && n < 42) {
            ++n;
        }
        for (unsigned i = 0; i < 42; ++i) {
            labels_[i][0] = i < n ? keys[i] : 0;
        }
        Redraw(*this);
    }
};

const PegMenuDescription fileMenu[] = {
    {u"New", CmdNew, AF_ENABLED, nullptr},
    {u"Open", CmdOpen, AF_ENABLED, nullptr},
    {u"Save", CmdSave, AF_ENABLED, nullptr},
    {u"Close", CmdClose, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription editMenu[] = {
    {u"Edit Program", CmdEdit, AF_ENABLED, nullptr},
    {u"New Folder", CmdNewFolder, AF_ENABLED, nullptr},
    {u"Cut", CmdCut, AF_ENABLED, nullptr},
    {u"Copy", CmdCopy, AF_ENABLED, nullptr},
    {u"Paste", CmdPaste, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription runMenu[] = {
    {u"Run", CmdRun, AF_ENABLED, nullptr},
    {u"Text Output", CmdOutput, AF_ENABLED, nullptr},
    {u"Keyboard", CmdKeyboard, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription menus[] = {
    {u"File", 0, AF_ENABLED, fileMenu},
    {u"Edit", 0, AF_ENABLED, editMenu},
    {u"Run", 0, AF_ENABLED, runMenu},
    {nullptr, 0, 0, nullptr},
};
const TCHAR *const types[] = {u"Program(Normal)", u"Program(Text)", u"Function"};
const TCHAR *const shortTypes[] = {u"N", u"T", u"F"};

class ProgLoader : public CPModuleWindow {
  public:
    explicit ProgLoader(const PegRect &rect) : CPModuleWindow(rect) {
        SetColor(PCI_NORMAL, WHITE);
        Add(new PegPrompt({14, 80, 83, 106}, u"Folder:"), FALSE);
        Add(new PegPrompt({14, 117, 83, 143}, u"Name:"), FALSE);
        Add(new PegPrompt({14, 155, 108, 181}, u"Parameter:"), FALSE);
        folders_ = new PegComboBox({84, 79, 305, 104}, FolderId, folderNames_, 0, 0);
        files_ = new PegComboBox({84, 116, 305, 141}, FileId, fileNames_, 0, 0);
        parameter_ = new PegTextEditor({109, 154, 305, 181});
        Add(folders_, FALSE);
        Add(files_, FALSE);
        Add(parameter_, FALSE);
        Refresh(0, nullptr);
        notice_ = new PegPrompt({14, 199, 305, 224}, u"");
        Add(notice_, FALSE);
    }

    unsigned Folder() const {
        return folders_->SelectedIndex();
    }

    MCS::File *Selected() const {
        return MCS::Find(Folder(), files_->SelectedIndex());
    }

    PegTextEditor *Parameter() {
        return parameter_;
    }

    void Refresh(unsigned folder, MCS::File *selected) {
        for (unsigned i = 0; i < MCS::FolderCount(); ++i) {
            folderNames_[i] = MCS::FolderName(i);
        }
        folders_->SetItems(folderNames_, MCS::FolderCount(), folder);
        unsigned pick = 0, count = MCS::FileCount(Folder());
        for (unsigned i = 0; i < count; ++i) {
            auto *file = MCS::Find(Folder(), i);
            fileNames_[i] = file->name;
            if (file == selected) {
                pick = i;
            }
        }
        files_->SetItems(fileNames_, count, pick);
        if (Selected()) {
            parameter_->Load(Selected()->parameter);
        } else {
            parameter_->Clear();
        }
    }

    void SetNotice(const TCHAR *text) {
        notice_->SetText(text);
        Redraw(*this);
    }

  private:
    PegComboBox *folders_, *files_;
    PegTextEditor *parameter_;
    PegPrompt *notice_;
    const TCHAR *folderNames_[MCS::MaxFolders]{};
    const TCHAR *fileNames_[MCS::MaxFiles]{};
};

class ProgEditor : public CPModuleWindow {
  public:
    explicit ProgEditor(const PegRect &rect) : CPModuleWindow(rect) {
        SetColor(PCI_NORMAL, WHITE);
        name_ = new PegPrompt({7, 69, 118, 91}, u"");
        type_ = new PegPrompt({118, 69, 138, 91}, u"N");
        param_ = new PegTextEditor({139, 69, 316, 92});
        body_ = new PegTextEditor({3, 92, 316, 495});
        Add(name_, FALSE);
        Add(type_, FALSE);
        Add(param_, FALSE);
        Add(body_, FALSE);
    }

    void Load(MCS::File *file) {
        file_ = file;
        name_->SetText(file->name);
        type_->SetText(shortTypes[file->type]);
        param_->Load(file->parameter);
        body_->Load(file->text);
    }

    void Save() {
        if (file_) {
            MCS::Copy(file_->parameter, param_->Value(), 64);
            MCS::Copy(file_->text, body_->Value(), MCS::MaxText);
            trace("PEG program saved\n");
        }
    }

    PegTextEditor *InputTarget() {
        return Presentation()->GetCurrentThing() == param_ ? param_ : body_;
    }

    PegTextEditor *Body() {
        return body_;
    }

  private:
    MCS::File *file_ = nullptr;
    PegPrompt *name_, *type_;
    PegTextEditor *param_, *body_;
};

class ProgInputDialog : public CPDialog {
  public:
    ProgInputDialog(unsigned folder, bool newFolder)
        : CPDialog({10, 0, 308, 258}, newFolder ? u"New Folder" : u"New File"),
          newFolder_(newFolder) {
        for (unsigned i = 0; i < MCS::FolderCount(); ++i) {
            folderNames_[i] = MCS::FolderName(i);
        }
        if (!newFolder_) {
            Add(new PegPrompt({20, 45, 80, 70}, u"Type:"), FALSE);
            type_ = new PegComboBox({82, 45, 295, 70}, 1, types, 3, 0);
            Add(type_, FALSE);
            Add(new PegPrompt({20, 85, 82, 110}, u"Folder:"), FALSE);
            folders_ = new PegComboBox({84, 85, 295, 110}, 2, folderNames_,
                                       MCS::FolderCount(), folder);
            Add(folders_, FALSE);
        }
        Add(new PegPrompt({20, 125, 82, 152}, u"Name:"), FALSE);
        name_ = new PegTextEditor({84, 125, 295, 153});
        Add(name_, FALSE);
        notice_ = new PegPrompt({20, 165, 295, 192}, u"");
        Add(notice_, FALSE);
        AddActions(u"OK");
    }

    PegTextEditor *Name() {
        return name_;
    }

    MCS::File *Created() const {
        return file_;
    }

  protected:
    void Complete(bool accepted) override {
        if (accepted) {
            bool ok;
            if (newFolder_) {
                ok = MCS::AddFolder(name_->Value());
            } else {
                file_ = MCS::Create(folders_->SelectedIndex(), name_->Value(),
                                    type_->SelectedIndex());
                ok = file_ != nullptr;
            }
            if (!ok) {
                notice_->SetText(u"Invalid or duplicate name / full");
                Redraw(*this);
                return;
            }
        }
        PegMessage result(Parent(), DialogResult);
        result.iData = accepted;
        MessageQueue()->Push(result);
    }

  private:
    bool newFolder_;
    PegComboBox *type_ = nullptr, *folders_ = nullptr;
    PegTextEditor *name_;
    PegPrompt *notice_;
    MCS::File *file_ = nullptr;
    const TCHAR *folderNames_[MCS::MaxFolders]{};
};

class ProgramFrame : public CPMainFrame {
  public:
    explicit ProgramFrame(const PegRect &rect)
        : CPMainFrame(rect, nullptr, menus, u"Program Loader") {
        SetColor(PCI_NORMAL, WHITE);
        loader_ = new ProgLoader(mClient);
        editor_ = new ProgEditor(mClient);
        loaderBar_ = new PegToolBar({0, 28, 319, 63});
        editorBar_ = new PegToolBar({0, 28, 319, 63});
        using CPPEG::ToolIcon;
        loaderBar_->AddButton(CmdEdit, ToolIcon::Edit);
        loaderBar_->AddButton(CmdNew, ToolIcon::New);
        loaderBar_->AddButton(CmdOpen, ToolIcon::Open);
        loaderBar_->AddButton(CmdRun, ToolIcon::Run);
        loaderBar_->AddButton(CmdOutput, ToolIcon::Output);
        loaderBar_->AddButton(CmdMain, ToolIcon::Main, false);
        loaderBar_->AddButton(CmdVariable, ToolIcon::Common, false);
        editorBar_->AddButton(CmdBack, ToolIcon::Close);
        editorBar_->AddButton(CmdNew, ToolIcon::New);
        editorBar_->AddButton(CmdOpen, ToolIcon::Open);
        editorBar_->AddButton(CmdSave, ToolIcon::Save);
        editorBar_->AddButton(CmdCut, ToolIcon::Cut);
        editorBar_->AddButton(CmdCopy, ToolIcon::Copy);
        editorBar_->AddButton(CmdPaste, ToolIcon::Paste);
        editorBar_->AddButton(CmdOutput, ToolIcon::Output);
        editorBar_->AddButton(CmdVariable, ToolIcon::Common, false);
        AttachToolBar(loaderBar_);
        AttachModule(loader_);
        keyboard_ = new CPSoftKeyboard({2, 285, 317, 495}, loader_->Parameter());
    }

    bool Active() {
        if (!Parent()) {
            return false;
        }
        PegThing *focus = Presentation()->GetCurrentThing();
        while (focus && focus != this) {
            focus = focus->Parent();
        }
        return focus == this || Parent()->First() == this;
    }

    void Toggle() {
        if (keyboard_->Parent()) {
            Remove(keyboard_, FALSE);
            if (editing_) {
                editor_->Body()->Resize({3, 92, 316, 495});
            }
            trace("PEG keyboard hidden\n");
        } else {
            keyboard_->SetTarget(Target());
            if (editing_) {
                editor_->Body()->Resize({3, 92, 316, 283});
            }
            Add(keyboard_, FALSE);
            trace("PEG keyboard shown\n");
        }
        Redraw(*this);
    }

    bool Hardware(unsigned key, unsigned direction) {
        if (key == 0xb3) {
            if (direction == 1) {
                Toggle();
            }
            return true;
        }
        if (direction == 3) {
            return false;
        }
        if (!editing_ && !dialog_ && !keyboard_->Parent()) {
            if (key == 0x94 && direction == 1) {
                return OnCommand(CmdRun);
            }
            return false;
        }
        WORD translated = key;
        switch (key) {
        case 0x94: translated = 10; break;
        case 0x97: translated = 8; break;
        case 0x92: translated = CursorLeft; break;
        case 0x93: translated = CursorRight; break;
        case 0x90: translated = CursorUp; break;
        case 0x91: translated = CursorDown; break;
        }
        return Target()->Input(translated);
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType == DialogResult && dialog_) {
            MCS::File *created = dialog_->Created();
            if (keyboard_->Parent()) {
                Toggle();
            }
            Remove(dialog_, FALSE);
            delete dialog_;
            dialog_ = nullptr;
            if (message.iData && created) {
                loader_->Refresh(created->folder, created);
                Open(created);
                trace("PEG program created\n");
            } else {
                loader_->Refresh(loader_->Folder(), loader_->Selected());
                Redraw(*this);
            }
            return 0;
        }
        if (message.wType == PM_CLOSE) {
            if (keyboard_->Parent()) {
                Toggle();
            }
            if (editing_) {
                Back();
            }
        }
        return CPMainFrame::Message(message);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (dialog_) {
            return true;
        }
        if (id == FolderId || id == FileId) {
            if (id == FolderId) {
                loader_->Refresh(loader_->Folder(), nullptr);
            } else if (auto *file = loader_->Selected()) {
                loader_->Parameter()->Load(file->parameter);
            }
            trace("PEG program selection\n");
            return true;
        }
        if (id == CmdKeyboard) {
            Toggle();
            return true;
        }
        if (id == CmdNew || id == CmdNewFolder) {
            if (editing_) {
                Back();
            }
            if (keyboard_->Parent()) {
                Toggle();
            }
            dialog_ = new ProgInputDialog(loader_->Folder(), id == CmdNewFolder);
            dialog_->AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
            Add(dialog_, FALSE);
            Redraw(*this);
            trace("PEG program new dialog\n");
            return true;
        }
        if (id == CmdOpen || id == CmdEdit) {
            if (editing_) {
                Back();
            } else if (loader_->Selected()) {
                Open(loader_->Selected());
            }
            return true;
        }
        if (id == CmdSave && editing_) {
            editor_->Save();
            return true;
        }
        if (id == CmdBack) {
            Back();
            return true;
        }
        if (id == CmdRun || id == CmdOutput) {
            if (editing_) {
                Back();
            }
            loader_->SetNotice(u"Program execution not yet ported");
            trace("PEG program run requested (stub)\n");
            return true;
        }
        if (id == CmdCopy || id == CmdCut || id == CmdPaste) {
            if (editing_) {
                auto *body = editor_->Body();
                if (id == CmdPaste) {
                    for (unsigned i = 0; clipboard_[i]; ++i) {
                        body->Input(clipboard_[i]);
                    }
                } else {
                    MCS::Copy(clipboard_, body->Value(), MCS::MaxText);
                    if (id == CmdCut) {
                        body->Clear();
                    }
                }
            }
            return true;
        }
        if (id == CmdClose) {
            PegMessage close(this, PM_CLOSE);
            MessageQueue()->Push(close);
            return true;
        }
        return false;
    }

  private:
    ProgLoader *loader_;
    ProgEditor *editor_;
    PegToolBar *loaderBar_, *editorBar_;
    CPSoftKeyboard *keyboard_;
    ProgInputDialog *dialog_ = nullptr;
    bool editing_ = false;
    TCHAR clipboard_[MCS::MaxText + 1]{};

    PegTextEditor *Target() {
        if (dialog_) {
            return dialog_->Name();
        }
        return editing_ ? editor_->InputTarget() : loader_->Parameter();
    }

    void Open(MCS::File *file) {
        if (keyboard_->Parent()) {
            Toggle();
        }
        Remove(loader_, FALSE);
        Remove(loaderBar_, FALSE);
        editor_->Load(file);
        AttachToolBar(editorBar_);
        AttachModule(editor_);
        editing_ = true;
        Redraw(*this);
        trace("PEG program source open\n");
    }

    void Back() {
        if (!editing_) {
            return;
        }
        if (keyboard_->Parent()) {
            Toggle();
        }
        editor_->Save();
        Remove(editor_, FALSE);
        Remove(editorBar_, FALSE);
        AttachToolBar(loaderBar_);
        AttachModule(loader_);
        editing_ = false;
        loader_->Refresh(loader_->Folder(), loader_->Selected());
        Redraw(*this);
        trace("PEG program loader shown\n");
    }
};

ProgramFrame *frame = nullptr;
} // namespace

void OpenProgramEditor(PegPresentationManager *presentation) {
    if (!frame) {
        frame = new ProgramFrame(presentation->mClient);
    }
    if (!frame->Parent()) {
        presentation->Add(frame);
    }
    trace("PEG program editor open\n");
}

bool HandleEditorHardwareKey(unsigned key, unsigned direction) {
    return frame && frame->Active() && frame->Hardware(key, direction);
}
