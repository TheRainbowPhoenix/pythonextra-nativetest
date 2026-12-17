#include <gui/peg/cpcontrols.hpp>
#include <gui/peg/mcs_stub.hpp>

extern PegFont StockFont1;
extern PegFont StockFont3;
extern "C" void trace(const char *);

namespace {
constexpr WORD KeyBase = 0x300;
constexpr WORD KeyShift = 0x340, KeyAlphabet = 0x341, KeySpace = 0x342, KeyBack = 0x343,
               KeyEnter = 0x344, KeyLeft = 0x345, KeyRight = 0x346, KeyPrev = 0x360,
               KeyNext = 0x361;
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
        size_ = cursor_ = top_ = anchor_ = 0;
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
        cursor_ = top_ = anchor_ = 0;
        Refresh();
    }

    bool Clipboard(WORD command) {
        if (command == CPPEG::SystemSelectAll) {
            anchor_ = 0;
            cursor_ = size_;
            Refresh();
            trace("PEG clipboard select all\n");
            return true;
        }
        if (command == CPPEG::SystemCopy || command == CPPEG::SystemCut || command == PM_COPY ||
            command == PM_CUT) {
            if (anchor_ == cursor_) {
                return true;
            }
            unsigned begin = SelectionStart(), end = SelectionEnd();
            CPPEG::SetClipboardText(text_ + begin, end - begin);
            bool cut = command == CPPEG::SystemCut || command == PM_CUT;
            if (cut) {
                DeleteSelection();
                Refresh();
            }
            trace(cut ? "PEG clipboard cut\n" : "PEG clipboard copy\n");
            return true;
        }
        if (command == CPPEG::SystemPaste || command == PM_PASTE) {
            unsigned count = CPPEG::ClipboardLength();
            if (!count) {
                return true;
            }
            DeleteSelection();
            if (count > Capacity - size_) {
                count = Capacity - size_;
            }
            if (!count) {
                return true;
            }
            for (unsigned i = size_ + 1; i > cursor_; --i) {
                text_[i + count - 1] = text_[i - 1];
            }
            const TCHAR *value = CPPEG::GetClipboardText();
            for (unsigned i = 0; i < count; ++i) {
                text_[cursor_ + i] = value[i];
            }
            cursor_ += count;
            size_ += count;
            anchor_ = cursor_;
            Refresh();
            trace("PEG clipboard paste\n");
            return true;
        }
        return false;
    }

    __attribute__((noinline)) bool Input(WORD key) {
        if (key == CursorLeft) {
            if (anchor_ != cursor_) {
                cursor_ = SelectionStart();
            } else if (cursor_) {
                --cursor_;
            }
        } else if (key == CursorRight) {
            if (anchor_ != cursor_) {
                cursor_ = SelectionEnd();
            } else if (cursor_ < size_) {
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
            if (anchor_ != cursor_) {
                DeleteSelection();
                trace("PEG editor erase\n");
            } else if (cursor_) {
                --cursor_;
                for (unsigned i = cursor_; i < size_; ++i) {
                    text_[i] = text_[i + 1];
                }
                --size_;
                trace("PEG editor erase\n");
            }
        } else if (key == 10 || (key >= 32 && key < 0xf000)) {
            DeleteSelection();
            if (size_ == Capacity) {
                return true;
            }
            for (unsigned i = size_; i > cursor_; --i) {
                text_[i] = text_[i - 1];
            }
            text_[cursor_++] = key;
            text_[++size_] = 0;
            trace("PEG editor input ");
            char report[3];
            report[0] = key == 10 ? '~' : char(key);
            report[1] = '\n';
            report[2] = 0;
            trace(report);
        } else {
            return false;
        }
        anchor_ = cursor_;
        Refresh();
        return true;
    }

    void Resize(PegRect rect) override {
        PegThing::Resize(rect);
        Layout();
    }

    SIGNED Message(const PegMessage &message) override {
        if (Clipboard(message.wType)) {
            return 0;
        }
        if (message.wType == PM_LBUTTONDOWN) {
            cursor_ = IndexAt(message.Point);
            anchor_ = cursor_;
            selecting_ = true;
            CapturePointer();
            Refresh();
            return 0;
        }
        if (message.wType == PM_POINTER_MOVE && selecting_) {
            cursor_ = IndexAt(message.Point);
            Refresh();
            return 0;
        }
        if (message.wType == PM_LBUTTONUP && selecting_) {
            cursor_ = IndexAt(message.Point);
            selecting_ = false;
            ReleasePointer();
            Refresh();
            if (anchor_ != cursor_) {
                trace("PEG clipboard selection\n");
            }
            return 0;
        }
        if (message.wType == PM_HIDE && selecting_) {
            selecting_ = false;
            if (StatusIs(PSF_OWNS_POINTER)) {
                ReleasePointer();
            }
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
            unsigned from = starts_[row] > SelectionStart() ? starts_[row] : SelectionStart();
            unsigned to = end < SelectionEnd() ? end : SelectionEnd();
            if (from < to) {
                SIGNED x = mReal.wLeft + 4, right = x;
                for (unsigned i = starts_[row]; i < from; ++i) {
                    x += WidthOf(text_[i]);
                }
                right = x;
                for (unsigned i = from; i < to; ++i) {
                    right += WidthOf(text_[i]);
                }
                Rectangle({x, y, SIGNED(right - 1), SIGNED(y + height - 2)},
                          PegColor(0x9edf, 0x9edf, CF_FILL), 0);
            }
            if (end > starts_[row]) {
                DrawText({SIGNED(mReal.wLeft + 4), y}, text_ + starts_[row], ink, &StockFont1,
                         end - starts_[row]);
            }
            if (row == cursorRow && anchor_ == cursor_) {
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
    unsigned size_ = 0, cursor_ = 0, rows_ = 1, top_ = 0, anchor_ = 0;
    bool selecting_ = false;

    unsigned SelectionStart() const {
        return anchor_ < cursor_ ? anchor_ : cursor_;
    }

    unsigned SelectionEnd() const {
        return anchor_ > cursor_ ? anchor_ : cursor_;
    }

    void DeleteSelection() {
        unsigned begin = SelectionStart(), end = SelectionEnd();
        if (begin == end) {
            return;
        }
        for (unsigned i = end; i <= size_; ++i) {
            text_[begin + i - end] = text_[i];
        }
        size_ -= end - begin;
        cursor_ = anchor_ = begin;
    }

    unsigned IndexAt(const PegPoint &point) {
        SIGNED y = mReal.wTop + 4;
        unsigned row = top_;
        while (row + 1 < rows_ && y + Height() <= point.y) {
            ++row;
            y += Height();
        }
        unsigned index = starts_[row];
        SIGNED x = mReal.wLeft + 4;
        while (index < EndOf(row) && x + WidthOf(text_[index]) / 2 < point.x) {
            x += WidthOf(text_[index++]);
        }
        return index;
    }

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
constexpr COLORVAL keyColors[] = {0x8410, 0xce59, 0xd69a, 0xdedb, 0xe73c,
                                  0xef7d, 0xf79e, 0xf7be, 0xffdf, 0xffff};
const char *const keyRows[] = {
    "00000000000000000000000000000", "01111111111111111111111111110",
    "03333333333333333333333333330", "04559999999999999999999977330",
    "04557777777777777777777774430", "04555555555555555555555555530",
    "04555555555555555555555555530", "04566666666666666666666666530",
    "04577777777777777777777777530", "04577888888888888888888877530",
    "04578888888888888888888887530", "04578999999999999999999987530",
    "04578888888888888888888887530", "04577777777777777777777777530",
    "04555555555555555555555555530", "02222222222222222222222222220",
    "00000000000000000000000000000",
};

class CPKey : public PegButton {
  public:
    CPKey(const PegRect &rect, WORD id, const TCHAR *label)
        : PegButton(rect, id), label_(label) {
    }

    void Draw() override {
        BeginDraw();
        if (!label_[0]) {
            Rectangle(mReal, PegColor(0x8410, 0xc618, CF_FILL), 1);
        } else if (Pressed()) {
            CPPEG::DrawSelectionPattern(*this, mReal);
        } else {
            // Same edge pixels at all widths; repeat the middle run for wide keys.
            for (SIGNED y = 0; y < mReal.Height(); ++y) {
                unsigned row = y < 11                   ? y
                               : y < mReal.Height() - 5 ? 11
                                                        : 12 + y - (mReal.Height() - 5);
                const char *line = keyRows[row];
                SIGNED x = 0;
                while (x < mReal.Width()) {
                    auto pixel = [&](SIGNED pos) {
                        SIGNED src = pos < 7                    ? pos
                                     : pos >= mReal.Width() - 7 ? 29 - (mReal.Width() - pos)
                                                                : 14;
                        return keyColors[line[src] - '0'];
                    };
                    COLORVAL c = pixel(x);
                    SIGNED end = x + 1;
                    while (end < mReal.Width() && pixel(end) == c) {
                        ++end;
                    }
                    Line(mReal.wLeft + x, mReal.wTop + y, mReal.wLeft + end - 1, mReal.wTop + y,
                         PegColor(c, 0, CF_NONE));
                    x = end;
                }
            }
        }
        SIGNED x = mReal.wLeft + (mReal.Width() - TextWidth(label_, &StockFont3)) / 2;
        SIGNED y = mReal.wTop + (mReal.Height() - TextHeight(label_, &StockFont3)) / 2;
        CPPEG::DrawShadowText(*this, {x, y}, label_, &StockFont3, Pressed() ? BLACK : 0x5acb,
                              !Pressed());
        EndDraw();
    }

  private:
    const TCHAR *label_;
};

// Character tables from FUN_8018272a / firmware pointer tables 0x8c1a6bf0..6c14.
const TCHAR *const greekPages[][4] = {
    {u"\ued67\ued68\ued69\ued6a\ued6b\ued6c\ued6d\ued6e\ued6f\ued70",
     u"\ued71\ued72\ued73\ued74\ued75\ued76\ued77\ued78\ued79\ued7a",
     u"\ued7b\ued7c\ued7d\ued7e",
     u"\ued01\ued02\ued03\ued04\ued05\ued06\ued07\ued08\ued09\ued0a"},
    {u"\ued0b\ued0c\ued0d\ued0e\ued0f\ued10\ued11\ued12\ued13\ued14",
     u"\ued15\ued16\ued17\ued18\ued19\ued1a\ued1b\ued1c\ued1d\ued1e", u"\ued1f\ued20",
     u"\ued21\ued22\ued23\ued24\ued25\ued26\ued27\ued28\ued29\ued2a"},
    {u"\ued2b\ued2c\ued2d\ued2e\ued2f\ued30\ued31\ued32\ued33\ued34",
     u"\ued35\ued36\ued37\ued38\ued39\ued3a\ued3b\ued3c\ued3d\ued3e",
     u"\ued3f\ued40\ued41\ued42\ued43\ued44\ued45\ued46\ued47\ued48",
     u"\ued49\ued4a\ued4b\ued4c\ued4d\ued4e\ued4f\ued50\ued51\ued52"},
    {u"\ued53\ued54\ued55\ued56\ued57\ued58\ued59\ued5a\ued5b\ued5c",
     u"\ued5d\ued5e\ued5f\ued60\ued61\ued62\ued63\ued64\ued65\ued66",
     u"\ued7f\ued80\ued81\ued82\ued83\ued84\ued85\ued86\ued87\ued88",
     u"\ued89\ued8a\ued8b\ued8c\ued8d\ued8e\ued8f\ued90\ued91\ued92"},
    {u"\ued93\ued94\ued95\ued96\ued97\ued98\ued99\ued9a\ued9b\ued9c",
     u"\ued9d\ued9e\ued9f\ueda0", u"", u""},
};
const TCHAR *const mathPages[][4] = {
    {u"+-\uee10/^\uee15=\uee11<>",
     u"\uee12\uee13\uee14\uee40\uee16\uee41\uee17\uee18\uee01\uee02",
     u"\uee03\uee04\uee05\uec69\uee50\uee51\uee52\uee53\uee54\uee55",
     u"\uee56\uede4\uede5\uedfc\uedfd\uedfe\uedfa\uedfb\uecea\ueceb"},
    {u"\uedf0\uedf1\uedf2\uedf3\uedf4\uedf5\uedf6\uedf7\uedf8\uedf9",
     u"\uece0\uece1\uece2\uece3\uece4\uece5\uece6\uece7\uece8\uece9",
     u"\uecf0\uecf1\uecf2\uecf3\uecf4\uecf5\uecf6\uecf7\uecf8\uecf9",
     u"\uecfa\uecfb\uecfc\uede8\uede9\uedea\uecfd\uecfe\uede6\uede7"},
    {u"\ueea9\ueeaa\ueeab\ueeac\uee0c\uee0d\ueea8\uee0e\uee5f\uee91",
     u"\uee0b\uee06\uee07\uee08\uee0a\uee19\uee1a\uee1b\uee1c\uee1d",
     u"\uee1e\uee1f\uee20\uee44\uee47\uee46\uee49\uee45\uee48\uec18",
     u"\uee42\uee43\uee21\uee22\uee23\uee24\ueea2\ueea3\ueea4\ueea5"},
    {u"\uee25\uee26\uee4e\uee4d~\uee4c\uee4b\uee4f\uee74\ueea6",
     u"\ueea7\uee27\uee28\uee29\uee7d\uee84\uee89\uee2a\uee2b\uede1", u"\uede2\uede3", u""},
};
const TCHAR *const symbolPages[][4] = {
    {u"!\"#$%&'()*", u",.;:?@[\\]_", u"`{|}~\uee0f\uee2a\uee2b\uee2c\uee2d",
     u"\uee2e\uee2f\uee57\uee58\uee59\uee5a\uee5b\uee5c\uee5d\uee5e"},
    {u"\uee5f\uee60\uee61\uee62\uee63\uee64\uee65\uee66\uee67\uee68",
     u"\uee69\uee6a\uee6b\uee6c\uee6d\uee6e\uee6f\uee70\uee71\uee72",
     u"\uee73\uee74\uee75\uee76\uee77\uee78\uee79\uee7a\uee7b\uee7c",
     u"\uee7d\uee7e\uee7f\uee80\uee81\uee82\uee83\uee84\uee85\uee86"},
    {u"\uee87\uee88\uee89\uee8a\uee8b\uee8c\uee8d\uee8e\uee8f\uee90",
     u"\uee91\uee92\uee93\uee94\uee95\uee96\uee97\uee9c\uee9d\ueea1",
     u"\uee9e\uee9f\ueea0\ueead", u""},
};

class CPKeyboardTab : public PegButton {
  public:
    CPKeyboardTab(const PegRect &r, WORD id, const TCHAR *label)
        : PegButton(r, id), label_(label) {
    }

    void Select(bool selected) {
        selected_ = selected;
    }

    void Draw() override {
        BeginDraw();
        const auto r = mReal;
        CPPEG::DrawNotebookTab(*this, r, selected_);
        SIGNED x = r.wLeft + (r.Width() - TextWidth(label_, &StockFont3)) / 2;
        SIGNED y = r.wTop + (r.Height() - TextHeight(label_, &StockFont3)) / 2;
        CPPEG::DrawShadowText(*this, {x, SIGNED(y + 1)}, label_, &StockFont3, 0x5acb, false);
        EndDraw();
    }

  private:
    const TCHAR *label_;
    bool selected_ = false;
};

class CPSoftKeyboard : public PegWindow {
  public:
    CPSoftKeyboard(const PegRect &rect, PegTextEditor *target)
        : PegWindow(rect, FF_NONE), target_(target) {
        SetColor(PCI_NORMAL, WHITE);
        AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
        static const TCHAR *const tabs[] = {u"abc", u"\ued67\ued68\ued69", u"Math", u"Symbol"};
        for (unsigned i = 0; i < 4; ++i) {
            SIGNED x = mReal.wLeft + 2 + i * 78;
            tabs_[i] =
                new CPKeyboardTab({x, mReal.wTop, SIGNED(x + 76), SIGNED(mReal.wTop + 30)},
                                  KeyAlphabet + 10 + i, tabs[i]);
            Add(tabs_[i], FALSE);
        }
        for (unsigned i = 0; i < 42; ++i) {
            keys_[i] = new CPKey({5, 318, 33, 351}, KeyBase + i, labels_[i]);
            Add(keys_[i], FALSE);
        }
        shiftKey_ = new CPKey({5, 417, 33, 450}, KeyShift, u"\uee9d");
        capsKey_ = new CPKey({285, 417, 313, 450}, KeyAlphabet, u"\uee9c");
        prev_ = new CPKey({285, 318, 313, 384}, KeyPrev, u"\u2191");
        next_ = new CPKey({285, 384, 313, 450}, KeyNext, u"\u2193");
        Add(shiftKey_, FALSE);
        Add(capsKey_, FALSE);
        Add(prev_, FALSE);
        Add(next_, FALSE);
        SIGNED y = mReal.wBottom - 37;
        Add(new CPKey({4, SIGNED(y + 2), 66, SIGNED(y + 35)}, KeyLeft, u"\uee9e"), FALSE);
        Add(new CPKey({69, y, 118, SIGNED(y + 33)}, KeyBack, u"\ueea1"), FALSE);
        Add(new CPKey({118, y, 265, SIGNED(y + 33)}, KeySpace, u"Space"), FALSE);
        Add(new CPKey({265, y, 314, SIGNED(y + 33)}, KeyEnter, u"EXE"), FALSE);
        UpdateKeys();
    }

    void SetTarget(PegTextEditor *target) {
        target_ = target;
    }

    SIGNED Message(const PegMessage &message) override {
        WORD id = message.iData;
        if (message.pSource && message.pSource->Parent() == this &&
            message.wType == SIGNAL(id, PSF_CLICKED)) {
            if (id == KeyShift || id == KeyAlphabet || id == KeyPrev || id == KeyNext ||
                (id >= KeyAlphabet + 10 && id <= KeyAlphabet + 13)) {
                if (id == KeyShift) {
                    shift_ = !shift_;
                } else if (id == KeyAlphabet) {
                    caps_ = !caps_;
                } else if (id == KeyPrev || id == KeyNext) {
                    unsigned count = tab_ == 1 ? 5 : tab_ == 2 ? 4 : 3;
                    if (id == KeyPrev && page_) {
                        --page_;
                    } else if (id == KeyNext && page_ + 1 < count) {
                        ++page_;
                    }
                } else {
                    tab_ = id - KeyAlphabet - 10;
                    page_ = 0;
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
            } else if (id == KeyLeft) {
                tab_ = tab_ == 0 ? 2 : 0;
                page_ = 0;
                UpdateKeys();
            } else if (target_ && (id == KeySpace || id == KeyBack || id == KeyEnter ||
                                   id == KeyLeft || id == KeyRight)) {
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
    bool shift_ = false, caps_ = false;
    unsigned tab_ = 0, page_ = 0;
    TCHAR labels_[42][2]{};
    CPKey *keys_[42]{}, *shiftKey_, *capsKey_, *prev_, *next_;
    CPKeyboardTab *tabs_[4]{};

    __attribute__((noinline)) void Place(CPKey *key, bool visible, SIGNED x, SIGNED y,
                                         SIGNED height = 34) {
        if (!visible) {
            x = mReal.wRight + 10;
        }
        key->Resize({x, y, SIGNED(x + 28), SIGNED(y + height - 1)});
    }

    __attribute__((noinline)) void UpdateKeys() {
        for (unsigned i = 0; i < 4; ++i) {
            tabs_[i]->Select(i == tab_);
        }
        bool alpha = tab_ == 0;
        const TCHAR *text = (shift_ != caps_) ? upper : lower;
        const TCHAR *const *rows = tab_ == 1   ? greekPages[page_]
                                   : tab_ == 2 ? mathPages[page_]
                                               : symbolPages[page_];
        unsigned index = 0;
        for (unsigned row = 0; row < 4; ++row) {
            unsigned count = alpha ? (row == 3 ? 9 : 11) : 10;
            bool ended = false;
            for (unsigned col = 0; col < count; ++col, ++index) {
                if (!alpha && !ended && !rows[row][col]) {
                    ended = true;
                }
                labels_[index][0] = alpha ? text[index] : ended ? 0 : rows[row][col];
                SIGNED x = 5 + (col + (alpha && row == 3 ? 1 : 0)) * 28;
                Place(keys_[index], true, x, 318 + row * 33);
            }
        }
        for (; index < 42; ++index) {
            labels_[index][0] = 0;
            Place(keys_[index], false, 5, 318);
        }
        Place(shiftKey_, alpha, 5, 417);
        Place(capsKey_, alpha, 285, 417);
        Place(prev_, !alpha, 285, 318, 67);
        Place(next_, !alpha, 285, 384, 67);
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
    {u"Select All", CPPEG::SystemSelectAll, AF_ENABLED, nullptr},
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
            folders_ = new PegComboBox({84, 85, 295, 110}, 2, folderNames_, MCS::FolderCount(),
                                       folder);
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

// The loader and its output share CPMainFrame's window pair, like ProgAplWindow.
class ProgOutputPane : public CPModuleWindow {
  public:
    explicit ProgOutputPane(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
    }

    void SetProgram(MCS::File *file) {
        file_ = file;
        Redraw(*this);
    }

    void Draw() override {
        BeginDraw();
        DrawFrame();
        const auto r = mReal;
        CPPEG::DrawStatusPattern(*this, {r.wLeft + 1, r.wTop + 1, r.wRight - 1, r.wTop + 24});
        CPPEG::DrawShadowText(*this, {r.wLeft + 6, r.wTop + 4}, u"Program Output", &StockFont3);
        if (file_) {
            CPPEG::DrawShadowText(*this, {r.wLeft + 7, r.wTop + 32}, file_->name, &StockFont3);
        }
        CPPEG::DrawShadowText(*this, {r.wLeft + 7, r.wTop + 58}, u"Interpreter not yet ported",
                              &StockFont3);
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_LBUTTONDOWN) {
            if (auto *frame = GetMainFrame()) {
                frame->SelectPane(this);
            }
            return 0;
        }
        return CPModuleWindow::Message(m);
    }

  private:
    MCS::File *file_ = nullptr;
};

class ProgramFrame : public CPMainFrame {
  public:
    explicit ProgramFrame(const PegRect &rect)
        : CPMainFrame(rect, nullptr, menus, u"Program Loader") {
        SetColor(PCI_NORMAL, WHITE);
        loader_ = new ProgLoader(mClient);
        editor_ = new ProgEditor(mClient);
        output_ = new ProgOutputPane(mClient);
        loaderBar_ = new PegToolBar({0, 28, 319, 63});
        editorBar_ = new PegToolBar({0, 28, 319, 63});
        using CPPEG::ToolIcon;
        loaderBar_->AddButton(CmdEdit, ToolIcon::Edit);
        loaderBar_->AddButton(CmdNew, ToolIcon::New);
        loaderBar_->AddButton(CmdOpen, ToolIcon::Open);
        loaderBar_->AddButton(CmdRun, ToolIcon::Run);
        loaderBar_->AddButton(CmdOutput, ToolIcon::Output);
        loaderBar_->AddButton(CmdMain, ToolIcon::Main, false);
        loaderBar_->AddButton(CmdVariable, ToolIcon::Common);
        editorBar_->AddButton(CmdBack, ToolIcon::Close);
        editorBar_->AddButton(CmdNew, ToolIcon::New);
        editorBar_->AddButton(CmdOpen, ToolIcon::Open);
        editorBar_->AddButton(CmdSave, ToolIcon::Save);
        editorBar_->AddButton(CmdCut, ToolIcon::Cut);
        editorBar_->AddButton(CmdCopy, ToolIcon::Copy);
        editorBar_->AddButton(CmdPaste, ToolIcon::Paste);
        editorBar_->AddButton(CmdOutput, ToolIcon::Output);
        editorBar_->AddButton(CmdVariable, ToolIcon::Common);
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
            if (OtherWindow(loader_)) {
                DetachSecondWindow();
            }
            keyboard_->SetTarget(Target());
            if (editing_) {
                editor_->Body()->Resize({3, 92, 316, 279});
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
        return Target()->Input(translated);
    }

    bool ClipboardCommand(WORD command) override {
        return Target()->Clipboard(command);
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
            if (OtherWindow(loader_)) {
                DetachSecondWindow();
            }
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
            if (OtherWindow(loader_)) {
                DetachSecondWindow();
            }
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
        if (id == CmdVariable) {
            OpenMCSBrowser(Presentation());
            return true;
        }
        if (id == CmdRun || id == CmdOutput) {
            if (editing_) {
                Back();
            }
            if (keyboard_->Parent()) {
                Toggle();
            }
            output_->SetProgram(loader_->Selected());
            if (!OtherWindow(loader_)) {
                AttachSecondWindow(output_);
            } else if (!Split()) {
                ShowSecondWindow();
            }
            trace("PEG program output opened\n");
            trace("PEG program run requested (stub)\n");
            return true;
        }
        if (id == CmdCopy || id == CmdCut || id == CmdPaste) {
            return ClipboardCommand(id == CmdCopy  ? CPPEG::SystemCopy
                                    : id == CmdCut ? CPPEG::SystemCut
                                                   : CPPEG::SystemPaste);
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
    ProgOutputPane *output_;
    PegToolBar *loaderBar_, *editorBar_;
    CPSoftKeyboard *keyboard_;
    ProgInputDialog *dialog_ = nullptr;
    bool editing_ = false;

    PegTextEditor *Target() {
        if (dialog_) {
            return dialog_->Name();
        }
        return editing_ ? editor_->InputTarget() : loader_->Parameter();
    }

    void Open(MCS::File *file) {
        if (OtherWindow(loader_)) {
            DetachSecondWindow();
        }
        if (keyboard_->Parent()) {
            Toggle();
        }
        Remove(loader_, FALSE);
        Remove(loaderBar_, FALSE);
        editor_->Load(file);
        AttachToolBar(editorBar_);
        AttachModule(editor_);
        editing_ = true;
        SetStatusText(u"Program Editor");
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
        SetStatusText(u"Program Loader");
        loader_->Refresh(loader_->Folder(), loader_->Selected());
        Redraw(*this);
        trace("PEG program loader shown\n");
    }
};

constexpr WORD TestDone = FIRST_USER_MESSAGE + 47;

class KeyboardTestDialog : public CPDialog {
  public:
    KeyboardTestDialog() : CPDialog({10, 0, 308, 258}, u"Text Input") {
        Add(new PegPrompt({20, 52, 295, 80}, u"Enter text:"), FALSE);
        field_ = new PegTextEditor({20, 86, 296, 150});
        Add(field_, FALSE);
        Add(new PegTextButton({20, 160, 103, 195}, u"Copy", CPPEG::SystemCopy), FALSE);
        Add(new PegTextButton({110, 160, 193, 195}, u"Cut", CPPEG::SystemCut), FALSE);
        Add(new PegTextButton({200, 160, 296, 195}, u"Paste", CPPEG::SystemPaste), FALSE);
        AddActions(u"OK");
    }

    PegTextEditor *Field() {
        return field_;
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == CPPEG::SystemCopy || id == CPPEG::SystemCut || id == CPPEG::SystemPaste) {
            return field_->Clipboard(id);
        }
        return CPDialog::OnCommand(id);
    }

    void Complete(bool accepted) override {
        PegMessage result(Parent(), TestDone);
        result.iData = accepted;
        MessageQueue()->Push(result);
    }

  private:
    PegTextEditor *field_;
};

class KeyboardTestFrame : public CPMainFrame {
  public:
    explicit KeyboardTestFrame(const PegRect &r)
        : CPMainFrame(r, nullptr, menus, u"Keyboard Test") {
        SetColor(PCI_NORMAL, WHITE);
        auto *module = new CPModuleWindow(mClient);
        module->SetColor(PCI_NORMAL, WHITE);
        result_ = new PegPrompt({14, 80, 305, 110}, u"");
        module->Add(result_, FALSE);
        module->Add(new PegTextButton({20, 120, 200, 154}, u"Text Input", CmdNew), FALSE);
        AttachModule(module);
        dialog_ = new KeyboardTestDialog;
        dialog_->AddStatus(PSF_ALWAYS_ON_TOP | PSF_NONCLIENT | PSF_VIEWPORT);
        Add(dialog_, FALSE);
        keyboard_ = new CPSoftKeyboard({2, 285, 317, 495}, dialog_->Field());
    }

    bool Active() {
        return Parent() && Parent()->First() == this;
    }

    bool Hardware(unsigned key, unsigned direction) {
        if (key == 0xb3) {
            if (direction == 1 && dialog_) {
                Toggle();
            }
            return true;
        }
        if (dialog_ && direction != 3 && key >= 32 && key <= 126) {
            return dialog_->Field()->Input(key);
        }
        return false;
    }

    bool ClipboardCommand(WORD command) override {
        return dialog_ && dialog_->Field()->Clipboard(command);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == TestDone && dialog_) {
            if (keyboard_->Parent()) {
                Toggle();
            }
            if (m.iData) {
                MCS::Copy(text_, dialog_->Field()->Value(), MCS::MaxText);
                result_->SetText(text_);
                trace("PEG keyboard dialog accepted\n");
            }
            Remove(dialog_, FALSE);
            delete dialog_;
            dialog_ = nullptr;
            Redraw(*this);
            return 0;
        }
        return CPMainFrame::Message(m);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == CmdCut || id == CmdCopy || id == CmdPaste) {
            return ClipboardCommand(id == CmdCopy  ? CPPEG::SystemCopy
                                    : id == CmdCut ? CPPEG::SystemCut
                                                   : CPPEG::SystemPaste);
        }
        if (id == CmdNew && !dialog_) {
            dialog_ = new KeyboardTestDialog;
            dialog_->AddStatus(PSF_ALWAYS_ON_TOP | PSF_NONCLIENT | PSF_VIEWPORT);
            Add(dialog_, FALSE);
            keyboard_->SetTarget(dialog_->Field());
            Redraw(*this);
            return true;
        }
        if (id == CmdKeyboard && dialog_) {
            Toggle();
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
    KeyboardTestDialog *dialog_;
    CPSoftKeyboard *keyboard_;
    PegPrompt *result_;
    TCHAR text_[MCS::MaxText + 1]{};

    void Toggle() {
        if (keyboard_->Parent()) {
            Remove(keyboard_, FALSE);
            trace("PEG keyboard hidden\n");
        } else {
            keyboard_->SetTarget(dialog_->Field());
            Add(keyboard_, FALSE);
            trace("PEG keyboard shown\n");
        }
        Redraw(*this);
    }
};

KeyboardTestFrame *testFrame = nullptr;

constexpr WORD BrowseFind = 0x3ee, BrowseNext = 0x3ef, BrowseAll = 0x4c0, BrowseFolder = 0x9c6,
               BrowseScroll = 0x9c5, BrowseView = 0x9c8, BrowseKeyboard = 0x4c1,
               BrowseDone = FIRST_USER_MESSAGE + 61;
const PegMenuDescription browseSearch[] = {
    {u"Search", BrowseFind, AF_ENABLED, nullptr},
    {u"Next", BrowseNext, AF_ENABLED, nullptr},
    {u"All", BrowseAll, AF_ENABLED, nullptr},
    {u"Keyboard", BrowseKeyboard, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription browseMenus[] = {
    {u"Search", 0, AF_ENABLED, browseSearch},
    {nullptr, 0, 0, nullptr},
};

class MCSBrowserList : public PegWindow {
  public:
    explicit MCSBrowserList(const PegRect &r) : PegWindow(r, FF_NONE) {
        SetColor(PCI_NORMAL, WHITE);
        AddStatus(PSF_SELECTABLE);
        scroll_ = new CPScrollBar({r.wRight - 24, r.wTop + 21, r.wRight, r.wBottom},
                                  BrowseScroll, 0, 2);
        Add(scroll_, FALSE);
    }

    MCS::File *Selected() const {
        return count_ ? records_[selected_] : nullptr;
    }

    void Filter(unsigned folder, const TCHAR *query) {
        count_ = selected_ = 0;
        preview_ = false;
        for (unsigned f = 0; f < MCS::FolderCount(); ++f) {
            if (folder && folder != f + 1) {
                continue;
            }
            for (unsigned n = 0; n < MCS::FileCount(f); ++n) {
                auto *file = MCS::Find(f, n);
                if (file && Matches(file->name, query) && count_ < MCS::MaxFiles) {
                    records_[count_++] = file;
                }
            }
        }
        scroll_->SetRange(count_, 2, 0);
        Redraw(*this);
    }

    void Next() {
        if (count_) {
            if (++selected_ >= count_) {
                selected_ = 0;
            }
            unsigned offset = scroll_->Value();
            if (selected_ < offset) {
                offset = selected_;
            } else if (selected_ >= offset + 2) {
                offset = selected_ - 1;
            }
            scroll_->SetRange(count_, 3, offset);
            preview_ = false;
            Redraw(*this);
        }
    }

    void Preview() {
        preview_ = Selected() && !preview_;
        Redraw(*this);
        if (preview_) {
            trace("PEG MCS browser preview\n");
        }
    }

    void Draw() override {
        BeginDraw();
        Rectangle(mReal, PegColor(0x8410, WHITE, CF_FILL), 1);
        CPPEG::DrawMenuPattern(*this, {SIGNED(mReal.wLeft + 1), SIGNED(mReal.wTop + 1),
                                       SIGNED(mReal.wRight - 1), SIGNED(mReal.wTop + 20)});
        CPPEG::DrawShadowText(*this, {SIGNED(mReal.wLeft + 5), SIGNED(mReal.wTop + 2)},
                              preview_ ? u"Source preview" : u"Name          Type       Folder",
                              &StockFont3);
        if (preview_ && Selected()) {
            const TCHAR *value = Selected()->text;
            PegColor ink(BLACK, WHITE, CF_NONE);
            SIGNED y = mReal.wTop + 24;
            for (unsigned row = 0; row < 3 && *value; ++row, y += 18) {
                unsigned n = 0;
                while (value[n] && value[n] != u'\n' && n < 28) {
                    ++n;
                }
                if (n) {
                    DrawText({SIGNED(mReal.wLeft + 5), y}, value, ink, &StockFont1, n);
                }
                value += n;
                if (*value == u'\n') {
                    ++value;
                }
            }
        } else {
            SIGNED y = mReal.wTop + 21;
            for (unsigned i = scroll_->Value(); i < count_ && y + 23 <= mReal.wBottom;
                 ++i, y += 24) {
                PegRect row = {SIGNED(mReal.wLeft + 1), y, SIGNED(mReal.wRight - 25),
                               SIGNED(y + 23)};
                if (i == selected_) {
                    CPPEG::DrawSelectionPattern(*this, row);
                }
                const auto *f = records_[i];
                CPPEG::DrawShadowText(*this, {SIGNED(row.wLeft + 4), SIGNED(y + 3)}, f->name,
                                      &StockFont3, i == selected_ ? BLACK : 0x5acb,
                                      i != selected_);
                CPPEG::DrawShadowText(*this, {SIGNED(row.wLeft + 95), SIGNED(y + 3)},
                                      shortTypes[f->type], &StockFont3, 0x5acb, false);
                CPPEG::DrawShadowText(*this, {SIGNED(row.wLeft + 156), SIGNED(y + 3)},
                                      MCS::FolderName(f->folder), &StockFont3, 0x5acb, false);
                Line(row.wLeft, y + 23, row.wRight, y + 23, PegColor(0xef7d, 0, CF_NONE));
            }
            if (!count_) {
                CPPEG::DrawShadowText(*this, {SIGNED(mReal.wLeft + 6), SIGNED(mReal.wTop + 28)},
                                      u"No matching files", &StockFont3);
            }
        }
        DrawChildren();
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == SIGNAL(BrowseScroll, PSF_CLICKED)) {
            preview_ = false;
            Redraw(*this);
            return 0;
        }
        if (m.wType == PM_LBUTTONDOWN && m.Point.x < mReal.wRight - 24 &&
            m.Point.y >= mReal.wTop + 21) {
            unsigned n = scroll_->Value();
            SIGNED y = m.Point.y - mReal.wTop - 21;
            while (y >= 24) {
                ++n;
                y -= 24;
            }
            if (n < count_) {
                selected_ = n;
                preview_ = false;
                Redraw(*this);
                trace("PEG MCS browser selected\n");
            }
            return 0;
        }
        return PegWindow::Message(m);
    }

  private:
    MCS::File *records_[MCS::MaxFiles]{};
    unsigned count_ = 0, selected_ = 0;
    bool preview_ = false;
    CPScrollBar *scroll_;

    static TCHAR Fold(TCHAR c) {
        return c >= u'A' && c <= u'Z' ? TCHAR(c + 32) : c;
    }

    static bool Matches(const TCHAR *name, const TCHAR *query) {
        if (!*query) {
            return true;
        }
        for (unsigned i = 0; name[i]; ++i) {
            unsigned n = 0;
            while (query[n] && name[i + n] && Fold(query[n]) == Fold(name[i + n])) {
                ++n;
            }
            if (!query[n]) {
                return true;
            }
        }
        return false;
    }
};

class MCSBrowserDialog : public CPDialog {
  public:
    MCSBrowserDialog() : CPDialog({3, 0, 316, 283}, u"Variable Manager") {
        auto *bar = new PegMenuBar({8, 32, 311, 56}, browseMenus);
        Add(bar, FALSE);
        auto *tools = new PegToolBar({8, 58, 311, 93});
        tools->AddButton(BrowseView, CPPEG::ToolIcon::Open);
        tools->AddButton(BrowseFind, CPPEG::ToolIcon::Common);
        tools->AddButton(BrowseNext, CPPEG::ToolIcon::Transmit);
        tools->AddButton(BrowseAll, CPPEG::ToolIcon::Close);
        Add(tools, FALSE);
        Add(new PegPrompt({13, 96, 81, 120}, u"Folder:"), FALSE);
        folders_[0] = u"All folders";
        for (unsigned f = 0; f < MCS::FolderCount(); ++f) {
            folders_[f + 1] = MCS::FolderName(f);
        }
        folder_ = new PegComboBox({84, 96, 307, 121}, BrowseFolder, folders_,
                                  MCS::FolderCount() + 1, 0);
        Add(folder_, FALSE);
        Add(new PegPrompt({13, 124, 80, 149}, u"Search:"), FALSE);
        query_ = new PegTextEditor({84, 124, 307, 149});
        Add(query_, FALSE);
        list_ = new MCSBrowserList({13, 151, 307, 230});
        Add(list_, FALSE);
        AddActions(u"View", u"Close");
        list_->Filter(0, u"");
    }

    PegTextEditor *Query() {
        return query_;
    }

    void Search() {
        OnCommand(BrowseFind);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == BrowseFolder || id == BrowseFind) {
            list_->Filter(folder_->SelectedIndex(), query_->Value());
            trace("PEG MCS browser search\n");
            return true;
        }
        if (id == BrowseNext) {
            list_->Next();
            trace("PEG MCS browser next\n");
            return true;
        }
        if (id == BrowseAll) {
            query_->Clear();
            folder_->Select(0);
            list_->Filter(0, u"");
            return true;
        }
        if (id == BrowseView) {
            list_->Preview();
            return true;
        }
        if (id == BrowseKeyboard) {
            PegMessage m(Parent(), CPPEG::SystemKeyboard);
            MessageQueue()->Push(m);
            return true;
        }
        return CPDialog::OnCommand(id);
    }

    void Complete(bool accepted) override {
        if (accepted) {
            list_->Preview();
            return;
        }
        PegMessage m(Parent(), BrowseDone);
        MessageQueue()->Push(m);
    }

  private:
    const TCHAR *folders_[MCS::MaxFolders + 1]{};
    PegComboBox *folder_;
    PegTextEditor *query_;
    MCSBrowserList *list_;
};

class MCSBrowserFrame : public CPMainFrame {
  public:
    explicit MCSBrowserFrame(const PegRect &r)
        : CPMainFrame(r, nullptr, menus, u"MCS Browser") {
        SetColor(PCI_NORMAL, WHITE);
        dialog_ = new MCSBrowserDialog;
        dialog_->AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP | PSF_VIEWPORT);
        Add(dialog_, FALSE);
        keyboard_ = new CPSoftKeyboard({2, 285, 317, 495}, dialog_->Query());
    }

    bool Active() {
        return Parent() && Parent()->First() == this;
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
        if (key == 0x94) {
            dialog_->Search();
            return true;
        }
        return dialog_->Query()->Input(key == 0x97 ? 8 : key);
    }

    bool ClipboardCommand(WORD command) override {
        return dialog_->Query()->Clipboard(command);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == BrowseDone || m.wType == PM_CLOSE) {
            if (keyboard_->Parent()) {
                Toggle();
            }
            trace("PEG MCS browser closed\n");
            PegMessage close(this, PM_CLOSE);
            return CPMainFrame::Message(close);
        }
        return CPMainFrame::Message(m);
    }

  private:
    MCSBrowserDialog *dialog_;
    CPSoftKeyboard *keyboard_;

    void Toggle() {
        if (keyboard_->Parent()) {
            Remove(keyboard_, FALSE);
            trace("PEG keyboard hidden\n");
        } else {
            Add(keyboard_, FALSE);
            trace("PEG keyboard shown\n");
        }
        Redraw(*this);
    }
};

MCSBrowserFrame *browserFrame = nullptr;

constexpr WORD SheetSave = 0x411, SheetLeft = 0x381, SheetRight = 0x382, SheetScroll = 0x383,
               SheetClear = 0x405, SheetHScroll = 0x385;
constexpr WORD SheetPlot = 0x8d1, SheetCellViewer = 0xa46, SheetClearAll = 0x407;
const PegMenuDescription sheetEdit[] = {
    {u"Undo/Redo", 0xf06, 0, nullptr},
    {u"", 0, BF_SEPARATOR, nullptr},
    {u"Style", 0xa5d, 0, nullptr},
    {u"Format", 0xa3f, 0, nullptr},
    {u"Select", 0xa42, 0, nullptr},
    {u"Insert Rows", 0xa29, AF_ENABLED, nullptr},
    {u"Insert Columns", 0xa2a, AF_ENABLED, nullptr},
    {u"Delete Rows", 0xa2b, AF_ENABLED, nullptr},
    {u"Delete Columns", 0xa2c, AF_ENABLED, nullptr},
    {u"Cut", CmdCut, AF_ENABLED, nullptr},
    {u"Copy", CmdCopy, AF_ENABLED, nullptr},
    {u"Paste", CmdPaste, AF_ENABLED, nullptr},
    {u"Select All", CPPEG::SystemSelectAll, AF_ENABLED, nullptr},
    {u"Fill", 0xa44, 0, nullptr},
    {u"Sort/Search", 0xa49, 0, nullptr},
    {u"Clear All", SheetClearAll, AF_ENABLED, nullptr},
    {u"Clear Cell", SheetClear, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription sheetGraph[] = {
    {u"Line", SheetPlot, AF_ENABLED, nullptr},
    {u"Column", 0x8d4, AF_ENABLED, nullptr},
    {u"Bar", 0x8d7, 0, nullptr},
    {u"Pie", 0x8d0, 0, nullptr},
    {u"Scatter", 0x8cf, 0, nullptr},
    {u"Histogram", 0x8db, 0, nullptr},
    {u"Box Whisker", 0x8da, 0, nullptr},
    {u"", 0, BF_SEPARATOR, nullptr},
    {u"Row Series", 0x8f3, 0, nullptr},
    {u"Column Series", 0x8f4, 0, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription sheetCalc[] = {
    {u"One-Variable", 0x521, 0, nullptr},
    {u"Two-Variable", 0x520, 0, nullptr},
    {u"Regression", 0x522, 0, nullptr},
    {u"Test", 0xc80, 0, nullptr},
    {u"Interval", 0xc81, 0, nullptr},
    {u"Distribution", 0xc82, 0, nullptr},
    {u"Inv. Distribution", 0xc8b, 0, nullptr},
    {u"DispStat", 0x514, 0, nullptr},
    {u"", 0, BF_SEPARATOR, nullptr},
    {u"Cell-Calculation", 0x130, 0, nullptr},
    {u"List-Statistics", 0x16d, 0, nullptr},
    {u"List-Calculation", 0x16a, 0, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription sheetFile[] = {
    {u"New", SheetClearAll, AF_ENABLED, nullptr},
    {u"Open", 0x410, 0, nullptr},
    {u"Save", SheetSave, AF_ENABLED, nullptr},
    {u"CSV", 0xa4a, 0, nullptr},
    {u"Import", 0xa4c, 0, nullptr},
    {u"Export", 0xa4e, 0, nullptr},
    {u"Recalculate", 0xa4f, 0, nullptr},
    {u"Close", CmdClose, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription sheetMenus[] = {
    {u"File", 0, AF_ENABLED, sheetFile},
    {u"Edit", 0, AF_ENABLED, sheetEdit},
    {u"Graph", 0, AF_ENABLED, sheetGraph},
    {u"Calc", 0, AF_ENABLED, sheetCalc},
    {nullptr, 0, 0, nullptr},
};

class SpreadSheetModuleWindow : public CPModuleWindow {
  public:
    explicit SpreadSheetModuleWindow(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
        field_ = new PegTextEditor({49, 69, 316, 95});
        Add(field_, FALSE);
        scroll_ = new CPScrollBar({291, 121, 315, 470}, SheetScroll, Rows, VisibleRows());
        horizontal_ = new CPScrollBar({4, 471, 290, 495}, SheetHScroll, Cols, 4, true);
        Add(scroll_, FALSE);
        Add(horizontal_, FALSE);
        MCS::Copy(cells_[0][0], u"1", CellSize);
        MCS::Copy(cells_[1][0], u"2", CellSize);
        MCS::Copy(cells_[2][0], u"3", CellSize);
        field_->Load(cells_[0][0]);
    }

    PegTextEditor *Field() {
        return field_;
    }

    void Commit() {
        MCS::Copy(cells_[row_][col_], field_->Value(), CellSize);
        Redraw(*this);
        trace("PEG spreadsheet cell saved\n");
    }

    void Clear() {
        field_->Clear();
        Commit();
    }

    void ClearAll() {
        for (unsigned r = 0; r < Rows; ++r) {
            for (unsigned c = 0; c < Cols; ++c) {
                cells_[r][c][0] = 0;
            }
        }
        field_->Clear();
        Commit();
    }

    void ChangeStructure(WORD id) {
        Commit();
        if (id == 0xa29) {
            for (unsigned r = Rows - 1; r > row_; --r) {
                for (unsigned c = 0; c < Cols; ++c) {
                    MCS::Copy(cells_[r][c], cells_[r - 1][c], CellSize);
                }
            }
            for (unsigned c = 0; c < Cols; ++c) {
                cells_[row_][c][0] = 0;
            }
        } else if (id == 0xa2b) {
            for (unsigned r = row_; r + 1 < Rows; ++r) {
                for (unsigned c = 0; c < Cols; ++c) {
                    MCS::Copy(cells_[r][c], cells_[r + 1][c], CellSize);
                }
            }
            for (unsigned c = 0; c < Cols; ++c) {
                cells_[Rows - 1][c][0] = 0;
            }
        } else if (id == 0xa2a) {
            for (unsigned r = 0; r < Rows; ++r) {
                for (unsigned c = Cols - 1; c > col_; --c) {
                    MCS::Copy(cells_[r][c], cells_[r][c - 1], CellSize);
                }
                cells_[r][col_][0] = 0;
            }
        } else if (id == 0xa2c) {
            for (unsigned r = 0; r < Rows; ++r) {
                for (unsigned c = col_; c + 1 < Cols; ++c) {
                    MCS::Copy(cells_[r][c], cells_[r][c + 1], CellSize);
                }
                cells_[r][Cols - 1][0] = 0;
            }
        }
        field_->Load(cells_[row_][col_]);
        Redraw(*this);
        trace("PEG spreadsheet structure changed\n");
    }

    unsigned PlotValues(int *out, unsigned max) {
        unsigned n = 0;
        for (unsigned r = 0; r < Rows && n < max; ++r) {
            const TCHAR *p = cells_[r][col_];
            bool negative = *p == u'-';
            if (negative) {
                ++p;
            }
            if (*p < u'0' || *p > u'9') {
                continue;
            }
            int value = 0;
            while (*p >= u'0' && *p <= u'9' && value < 1000) {
                value = value * 10 + (*p++ - u'0');
            }
            if (*p || value > 999) {
                continue;
            }
            out[n++] = negative ? -value : value;
        }
        return n;
    }

    void MoveColumn(int direction) {
        Commit();
        if (direction < 0 && col_) {
            --col_;
        }
        if (direction > 0 && col_ + 1 < Cols) {
            ++col_;
        }
        if (col_ < left_) {
            left_ = col_;
        }
        if (col_ >= left_ + 4) {
            left_ = col_ - 3;
        }
        field_->Load(cells_[row_][col_]);
        Redraw(*this);
    }

    void Resize(PegRect r) override {
        CPModuleWindow::Resize(r);
        if (scroll_) {
            field_->Resize({49, r.wTop, r.wRight, SIGNED(r.wTop + 26)});
            scroll_->Resize({r.wRight - 25, r.wTop + 52, r.wRight - 1, r.wBottom - 25});
            horizontal_->Resize({r.wLeft + 1, r.wBottom - 24, r.wRight - 26, r.wBottom});
            scroll_->SetRange(Rows, VisibleRows(), scroll_->Value());
        }
    }

    void Draw() override {
        BeginDraw();
        DrawFrame();
        const auto r = mReal;
        TCHAR name[6] = {TCHAR(u'A' + col_), TCHAR(u'0' + (row_ + 1) / 10),
                         TCHAR(u'0' + (row_ + 1) % 10), 0};
        CPPEG::DrawStatusPattern(*this, {r.wLeft + 1, r.wTop + 1, 48, r.wTop + 26});
        CPPEG::DrawShadowText(*this, {r.wLeft + 4, r.wTop + 4}, name, &StockFont3);
        SIGNED header = r.wTop + 27;
        Rectangle({r.wLeft + 1, header, r.wRight - 26, header + 24},
                  PegColor(0x8410, 0xef7d, CF_FILL), 1);
        for (unsigned c = 0; c < 4; ++c) {
            SIGNED x = 33 + c * 64;
            TCHAR letter[] = {TCHAR(u'A' + left_ + c), 0};
            CPPEG::DrawShadowText(*this, {x + 25, header + 4}, letter, &StockFont3);
            Line(x, header, x, r.wBottom - 25, PegColor(0xbdf7, 0, CF_NONE));
        }
        SIGNED y = header + 25;
        for (unsigned row = scroll_->Value(); row < Rows && y + 23 <= r.wBottom - 25;
             ++row, y += 24) {
            Rectangle({r.wLeft + 1, y, 32, y + 23}, PegColor(0xbdf7, 0xef7d, CF_FILL), 1);
            TCHAR label[] = {TCHAR(u'0' + (row + 1) / 10), TCHAR(u'0' + (row + 1) % 10), 0};
            CPPEG::DrawShadowText(*this, {r.wLeft + 5, y + 3},
                                  label[0] == u'0' ? label + 1 : label, &StockFont3);
            for (unsigned c = 0; c < 4; ++c) {
                SIGNED x = 33 + c * 64;
                PegRect cell = {x, y, SIGNED(x + 63), SIGNED(y + 23)};
                bool selected = row == row_ && left_ + c == col_;
                Rectangle(
                    cell,
                    PegColor(selected ? 0x2493 : 0xbdf7, selected ? 0xe7ff : WHITE, CF_FILL),
                    selected ? 2 : 1);
                PegRect clip = mClip;
                mClip &= cell;
                CPPEG::DrawShadowText(*this, {x + 4, y + 3}, cells_[row][left_ + c],
                                      &StockFont3, BLACK, false);
                mClip = clip;
            }
        }
        DrawChildren();
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == SIGNAL(SheetHScroll, PSF_CLICKED)) {
            left_ = horizontal_->Value();
            Redraw(*this);
            return 0;
        }
        if (m.wType == SIGNAL(SheetScroll, PSF_CLICKED)) {
            Redraw(*this);
            return 0;
        }
        if (m.wType == PM_LBUTTONDOWN && m.Point.x >= 33 && m.Point.x < 289 &&
            m.Point.y >= mReal.wTop + 52 && m.Point.y < mReal.wBottom - 24) {
            if (auto *frame = GetMainFrame()) {
                frame->SelectPane(this);
            }
            Commit();
            unsigned row = scroll_->Value(), col = left_;
            SIGNED dy = m.Point.y - mReal.wTop - 52, dx = m.Point.x - 33;
            while (dy >= 24) {
                ++row;
                dy -= 24;
            }
            while (dx >= 64) {
                ++col;
                dx -= 64;
            }
            if (row < Rows && col < Cols) {
                row_ = row;
                col_ = col;
                field_->Load(cells_[row_][col_]);
                Redraw(*this);
                trace("PEG spreadsheet cell selected\n");
            }
            return 0;
        }
        return CPModuleWindow::Message(m);
    }

  private:
    static constexpr unsigned Rows = 40, Cols = 8, CellSize = 32;
    TCHAR cells_[Rows][Cols][CellSize + 1]{};
    unsigned row_ = 0, col_ = 0, left_ = 0;
    PegTextEditor *field_;
    CPScrollBar *scroll_ = nullptr, *horizontal_ = nullptr;

    unsigned VisibleRows() const {
        unsigned count = 0;
        while (SIGNED(count + 1) * 24 <= mReal.Height() - 77) {
            ++count;
        }
        return count ? count : 1;
    }
};

class SheetPlotPane : public CPModuleWindow {
  public:
    explicit SheetPlotPane(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
    }

    void Update(SpreadSheetModuleWindow *sheet, bool bars) {
        count_ = sheet->PlotValues(values_, 40);
        bars_ = bars;
        Redraw(*this);
    }

    void Draw() override {
        BeginDraw();
        DrawFrame();
        const auto r = mReal;
        CPPEG::DrawStatusPattern(*this, {r.wLeft + 1, r.wTop + 1, r.wRight - 1, r.wTop + 24});
        CPPEG::DrawShadowText(*this, {r.wLeft + 6, r.wTop + 4},
                              bars_ ? u"Column Graph" : u"Line Graph", &StockFont3);
        PegRect plot = {r.wLeft + 12, r.wTop + 36, r.wRight - 12, r.wBottom - 12};
        Rectangle(plot, PegColor(0x8410, WHITE, CF_FILL), 1);
        if (!count_) {
            CPPEG::DrawShadowText(*this, {plot.wLeft + 8, plot.wTop + 8}, u"No integer values",
                                  &StockFont3);
        } else {
            int scale = 1;
            for (unsigned i = 0; i < count_; ++i) {
                int mag = values_[i] < 0 ? -values_[i] : values_[i];
                if (mag > scale) {
                    scale = mag;
                }
            }
            SIGNED mid = (plot.wTop + plot.wBottom) / 2;
            SIGNED height = (plot.Height() - 12) / 2;
            Line(plot.wLeft + 1, mid, plot.wRight - 1, mid, PegColor(0xbdf7, 0, CF_NONE));
            SIGNED prevx = plot.wLeft + 5, prevy = mid;
            for (unsigned i = 0; i < count_; ++i) {
                SIGNED x = plot.wLeft + 5 + 7 * i;
                if (x >= plot.wRight - 3) {
                    break;
                }
                unsigned mag = values_[i] < 0 ? -values_[i] : values_[i];
                SIGNED h = 0;
                while ((unsigned)(h + 1) * unsigned(scale) <= mag * unsigned(height)) {
                    ++h;
                }
                SIGNED y = mid + (values_[i] < 0 ? h : -h);
                if (bars_) {
                    SIGNED top = y < mid ? y : mid, bottom = y < mid ? mid : y;
                    Rectangle({x, top, x + 4, bottom}, PegColor(0x45bc, 0x45bc, CF_FILL), 0);
                } else {
                    if (i) {
                        Line(prevx, prevy, x, y, PegColor(0x45bc, 0, CF_NONE), 2);
                    }
                    Rectangle({x - 1, y - 1, x + 1, y + 1}, PegColor(0x45bc, 0x45bc, CF_FILL),
                              0);
                }
                prevx = x;
                prevy = y;
            }
        }
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_LBUTTONDOWN) {
            if (auto *frame = GetMainFrame()) {
                frame->SelectPane(this);
            }
            return 0;
        }
        return CPModuleWindow::Message(m);
    }

  private:
    int values_[40]{};
    unsigned count_ = 0;
    bool bars_ = true;
};

class SpreadsheetFrame : public CPMainFrame {
  public:
    explicit SpreadsheetFrame(const PegRect &r)
        : CPMainFrame(r, nullptr, sheetMenus, u"Spreadsheet") {
        SetColor(PCI_NORMAL, WHITE);
        auto *bar = new PegToolBar({0, 28, 319, 63});
        using CPPEG::ToolIcon;
        // Order and IDs from VFT_Class_0908::virtual_29c / AddUI.
        bar->AddButton(0xa36, ToolIcon::Decimal, false);
        bar->AddButton(0x40c, ToolIcon::Bold, false);
        bar->AddButton(0xa47, ToolIcon::Math, false);
        bar->AddButton(0xa39, ToolIcon::Justify, false);
        bar->AddButton(SheetCellViewer, ToolIcon::Cell);
        bar->AddButton(0x8d4, ToolIcon::Plot);
        bar->AddButton(0xa2b, ToolIcon::DelRow);
        bar->AddButton(0xa2c, ToolIcon::DelCol);
        bar->AddButton(0xa29, ToolIcon::InsRow);
        bar->AddButton(0xa2a, ToolIcon::InsCol);
        bar->AddButton(0xa3d, ToolIcon::Fill, false);
        bar->AddButton(0xa44, ToolIcon::Sort, false);
        AttachToolBar(bar);
        sheet_ = new SpreadSheetModuleWindow(mClient);
        AttachModule(sheet_);
        plot_ = new SheetPlotPane(mClient);
        keyboard_ = new CPSoftKeyboard({2, 285, 317, 495}, sheet_->Field());
    }

    bool Active() {
        return Parent() && Parent()->First() == this;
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
        if (key == 0x94) {
            sheet_->Commit();
            return true;
        }
        return sheet_->Field()->Input(key == 0x97 ? 8 : key);
    }

    bool ClipboardCommand(WORD command) override {
        return sheet_->Field()->Clipboard(command);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_CLOSE) {
            if (keyboard_->Parent()) {
                Toggle();
            }
            if (OtherWindow(sheet_)) {
                DetachSecondWindow();
            }
        }
        return CPMainFrame::Message(m);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == CmdKeyboard) {
            Toggle();
        } else if (id == CmdCut || id == CmdCopy || id == CmdPaste) {
            ClipboardCommand(id == CmdCopy  ? CPPEG::SystemCopy
                             : id == CmdCut ? CPPEG::SystemCut
                                            : CPPEG::SystemPaste);
            if (id != CmdCopy) {
                sheet_->Commit();
            }
        } else if (id == SheetSave) {
            sheet_->Commit();
        } else if (id == SheetClear) {
            sheet_->Clear();
        } else if (id == SheetClearAll) {
            sheet_->ClearAll();
        } else if (id >= 0xa29 && id <= 0xa2c) {
            sheet_->ChangeStructure(id);
        } else if (id == SheetPlot || id == 0x8d4) {
            if (keyboard_->Parent()) {
                Toggle();
            }
            sheet_->Commit();
            plot_->Update(sheet_, id == 0x8d4);
            if (!OtherWindow(sheet_)) {
                AttachSecondWindow(plot_);
            } else if (!Split()) {
                ShowSecondWindow();
            }
            trace("PEG spreadsheet plot opened\n");
        } else if (id == SheetCellViewer) {
            if (OtherWindow(sheet_)) {
                DetachSecondWindow();
            }
            if (!keyboard_->Parent()) {
                Toggle();
            }
        } else if (id == SheetLeft || id == SheetRight) {
            sheet_->MoveColumn(id == SheetLeft ? -1 : 1);
        } else if (id == CmdClose) {
            sheet_->Commit();
            PegMessage close(this, PM_CLOSE);
            MessageQueue()->Push(close);
            trace("PEG spreadsheet closed\n");
        } else {
            return false;
        }
        return true;
    }

  private:
    SpreadSheetModuleWindow *sheet_;
    SheetPlotPane *plot_;
    CPSoftKeyboard *keyboard_;

    void Toggle() {
        if (keyboard_->Parent()) {
            Remove(keyboard_, FALSE);
            sheet_->Resize({3, 69, 316, 495});
            trace("PEG keyboard hidden\n");
        } else {
            if (OtherWindow(sheet_)) {
                DetachSecondWindow();
            }
            sheet_->Resize({3, 69, 316, 279});
            Add(keyboard_, FALSE);
            trace("PEG keyboard shown\n");
        }
        Redraw(*this);
    }
};

SpreadsheetFrame *sheetFrame = nullptr;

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

void OpenKeyboardTest(PegPresentationManager *presentation) {
    if (!testFrame) {
        testFrame = new KeyboardTestFrame(presentation->mClient);
    }
    if (!testFrame->Parent()) {
        presentation->Add(testFrame);
    }
    trace("PEG keyboard dialog open\n");
}

bool HandleAuxHardwareKey(unsigned key, unsigned direction) {
    if (browserFrame && browserFrame->Active()) {
        return browserFrame->Hardware(key, direction);
    }
    if (testFrame && testFrame->Active()) {
        return testFrame->Hardware(key, direction);
    }
    return sheetFrame && sheetFrame->Active() && sheetFrame->Hardware(key, direction);
}

void OpenSpreadsheet(PegPresentationManager *presentation) {
    if (!sheetFrame) {
        sheetFrame = new SpreadsheetFrame(presentation->mClient);
    }
    if (!sheetFrame->Parent()) {
        presentation->Add(sheetFrame);
    }
    trace("PEG spreadsheet opened\n");
}

void OpenMCSBrowser(PegPresentationManager *presentation) {
    if (!browserFrame) {
        browserFrame = new MCSBrowserFrame(presentation->mClient);
    }
    if (!browserFrame->Parent()) {
        presentation->Add(browserFrame);
    }
    trace("PEG MCS browser opened\n");
}
