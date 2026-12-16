#include <gui/peg/cpcontrols.hpp>

extern PegFont StockFont1;
extern PegFont StockFont3;
extern "C" void trace(const char *);

namespace {
constexpr WORD KeyBase = 0x300;
constexpr WORD KeyShift = 0x340, KeyAlphabet = 0x341, KeySpace = 0x342, KeyBack = 0x343,
               KeyEnter = 0x344, KeyLeft = 0x345, KeyRight = 0x346;
constexpr WORD CmdClose = 0x350, CmdNew = 0x351, CmdKeyboard = 0x352;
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
        } else if (key == 10 || (key >= 32 && key <= 126)) {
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

class CPSoftKeyboard : public PegWindow {
  public:
    CPSoftKeyboard(const PegRect &rect, PegTextEditor *target)
        : PegWindow(rect, FF_NONE), target_(target) {
        SetColor(PCI_NORMAL, 0xdedb);
        AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
        const TCHAR *tabs[] = {u"QWERTY", u"abc", u"Shift"};
        const WORD ids[] = {KeyAlphabet + 10, KeyAlphabet, KeyShift};
        for (unsigned i = 0; i < 3; ++i) {
            SIGNED x = mReal.wLeft + 3 + i * 68;
            Add(new PegTextButton(
                    {x, SIGNED(mReal.wTop + 3), SIGNED(x + 65), SIGNED(mReal.wTop + 28)},
                    tabs[i], ids[i]),
                FALSE);
        }
        unsigned index = 0;
        const unsigned lengths[] = {11, 11, 11, 9};
        for (unsigned row = 0; row < 4; ++row) {
            SIGNED x = mReal.wLeft + 4 + (row == 3 ? 26 : 0);
            SIGNED y = mReal.wTop + 32 + row * 33;
            for (unsigned col = 0;
                 col < lengths[row] && index < sizeof(lower) / sizeof(TCHAR) - 1;
                 ++col, ++index, x += 28) {
                labels_[index][0] = lower[index];
                Add(new PegTextButton({x, y, SIGNED(x + 26), SIGNED(y + 31)}, labels_[index],
                                      KeyBase + index),
                    FALSE);
            }
        }
        const TCHAR *names[] = {u"Space", u"Del", u"EXE", u"<", u">"};
        const WORD special[] = {KeySpace, KeyBack, KeyEnter, KeyLeft, KeyRight};
        SIGNED x = mReal.wLeft + 4, y = mReal.wBottom - 36;
        for (unsigned i = 0; i < 5; ++i) {
            SIGNED width = i == 0 ? 105 : 49;
            Add(new PegTextButton({x, y, SIGNED(x + width - 2), SIGNED(y + 34)}, names[i],
                                  special[i]),
                FALSE);
            x += width;
        }
    }

    SIGNED Message(const PegMessage &message) override {
        WORD id = message.iData;
        if (message.pSource && message.pSource->Parent() == this &&
            message.wType == SIGNAL(id, PSF_CLICKED)) {
            if (id == KeyShift || id == KeyAlphabet || id == KeyAlphabet + 10) {
                if (id == KeyShift) {
                    shift_ = !shift_;
                } else {
                    alpha_ = id == KeyAlphabet;
                }
                const TCHAR *keys = alpha_ ? (shift_ ? ABC : abc) : (shift_ ? upper : lower);
                for (unsigned i = 0; i < sizeof(lower) / sizeof(TCHAR) - 1; ++i) {
                    labels_[i][0] = keys[i];
                }
                Redraw(*this);
            } else if (id >= KeyBase && id < KeyBase + sizeof(lower) / sizeof(TCHAR) - 1) {
                target_->Input(labels_[id - KeyBase][0]);
            } else if (id == KeySpace || id == KeyBack || id == KeyEnter || id == KeyLeft ||
                       id == KeyRight) {
                WORD key = id == KeySpace   ? 32
                           : id == KeyBack  ? 8
                           : id == KeyEnter ? 10
                           : id == KeyLeft  ? CursorLeft
                                            : CursorRight;
                target_->Input(key);
            }
            return 0;
        }
        return PegWindow::Message(message);
    }

  private:
    PegTextEditor *target_;
    bool shift_ = false, alpha_ = false;
    TCHAR labels_[42][2]{};
};

const PegMenuDescription fileMenu[] = {
    {u"New", CmdNew, AF_ENABLED, nullptr},
    {u"Close", CmdClose, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription keyboardMenu[] = {
    {u"Show / Hide", CmdKeyboard, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription menus[] = {
    {u"File", 0, AF_ENABLED, fileMenu},
    {u"Keyboard", 0, AF_ENABLED, keyboardMenu},
    {nullptr, 0, 0, nullptr},
};

class EditorFrame : public CPMainFrame {
  public:
    EditorFrame(const PegRect &rect, bool program)
        : CPMainFrame(rect, nullptr, menus, program ? u"Program Editor" : u"Notepad") {
        SetColor(PCI_NORMAL, WHITE);
        auto *module = new CPModuleWindow(mClient);
        module->SetColor(PCI_NORMAL, WHITE);
        AttachModule(module);
        module_ = module;
        module_->Add(new PegPrompt({8, 72, 310, 93}, program ? u"Program Editor" : u"Notepad"),
                     FALSE);
        editor_ = new PegTextEditor({8, 96, 311, 490});
        module_->Add(editor_, FALSE);
        keyboard_ = new CPSoftKeyboard({2, 285, 317, 495}, editor_);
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
        PegRect rect = editor_->mReal;
        if (keyboard_->Parent()) {
            Remove(keyboard_, FALSE);
            rect.wBottom = 490;
            trace("PEG keyboard hidden\n");
        } else {
            rect.wBottom = 283;
            Add(keyboard_, FALSE);
            trace("PEG keyboard shown\n");
        }
        editor_->Resize(rect);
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
        WORD translated = key;
        switch (key) {
        case 0x94:
            translated = 10;
            break;
        case 0x97:
            translated = 8;
            break;
        case 0x92:
            translated = CursorLeft;
            break;
        case 0x93:
            translated = CursorRight;
            break;
        case 0x90:
            translated = CursorUp;
            break;
        case 0x91:
            translated = CursorDown;
            break;
        }
        return editor_->Input(translated);
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType == PM_CLOSE && keyboard_->Parent()) {
            Toggle();
        }
        return CPMainFrame::Message(message);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == CmdKeyboard) {
            Toggle();
            return true;
        }
        if (id == CmdNew) {
            editor_->Clear();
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
    CPModuleWindow *module_;
    PegTextEditor *editor_;
    CPSoftKeyboard *keyboard_;
};

EditorFrame *frames[2]{};
} // namespace

void OpenTextEditor(PegPresentationManager *presentation, bool program) {
    EditorFrame *&frame = frames[program ? 1 : 0];
    if (!frame) {
        frame = new EditorFrame(presentation->mClient, program);
    }
    if (!frame->Parent()) {
        presentation->Add(frame);
    }
    trace(program ? "PEG program editor open\n" : "PEG notepad open\n");
}

bool HandleEditorHardwareKey(unsigned key, unsigned direction) {
    for (auto *frame : frames) {
        if (frame && frame->Active()) {
            return frame->Hardware(key, direction);
        }
    }
    return false;
}
