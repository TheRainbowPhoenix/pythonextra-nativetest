#include <gui/peg/cpcontrols.hpp>

extern PegFont StockFont3;

namespace {
#include "cppeg_program_icons.inc"
#include "cppeg_sheet_icons.inc"
#include "cppeg_system_icons.inc"
#include "cppeg_toolbar.inc"
constexpr WORD ComboResult = FIRST_USER_MESSAGE + 40;
PegBitmap toolbarFace[] = {
    {BMF_HAS_TRANS, 16, 41, 36, 0x410, reinterpret_cast<UCHAR *>(toolbarNormal)},
    {BMF_HAS_TRANS, 16, 41, 36, 0x410, reinterpret_cast<UCHAR *>(toolbarPressed)},
};
PegBitmap comboFace[] = {
    {BMF_HAS_TRANS, 16, 25, 26, 0x410, reinterpret_cast<UCHAR *>(comboNormal)},
    {BMF_HAS_TRANS, 16, 25, 26, 0x410, reinterpret_cast<UCHAR *>(comboPressed)},
};

void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

void DrawMask(PegThing &thing, const UCHAR *bits, SIGNED x, SIGNED y, COLORVAL color,
              SIGNED width = 29, SIGNED height = 24, SIGNED stride = 4) {
    for (SIGNED row = 0; row < height; ++row) {
        for (SIGNED col = 0; col < width; ++col) {
            if (bits[row * stride + (col >> 3)] & (0x80 >> (col & 7))) {
                thing.Line(x + col, y + row, x + col, y + row, PegColor(color, 0, CF_NONE));
            }
        }
    }
}

class ComboList : public PegThing {
  public:
    ComboList(const PegRect &rect, PegComboBox *owner, const TCHAR *const *items,
              unsigned count, unsigned selected)
        : PegThing(rect, 0, FF_NONE), owner_(owner), items_(items), count_(count),
          selected_(selected) {
        AddStatus(PSF_ALWAYS_ON_TOP | PSF_NONCLIENT | PSF_VIEWPORT);
        RemoveStatus(PSF_ACCEPTS_FOCUS);
    }

    void Draw() override {
        BeginDraw();
        Rectangle(mReal, PegColor(0x8410, WHITE, CF_FILL), 1);
        for (unsigned i = 0; i < count_; ++i) {
            SIGNED y = mReal.wTop + 1 + i * 26;
            PegRect row = {SIGNED(mReal.wLeft + 1), y, SIGNED(mReal.wRight - 1),
                           SIGNED(y + 25)};
            bool selected = i == selected_;
            if (selected) {
                CPPEG::DrawSelectionPattern(*this, row);
            }
            SIGNED ty = y + (26 - TextHeight(items_[i], &StockFont3)) / 2;
            CPPEG::DrawShadowText(*this, {SIGNED(row.wLeft + 11), ty}, items_[i], &StockFont3,
                                  selected ? BLACK : 0x5acb, !selected);
        }
        EndDraw();
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType == PM_LBUTTONUP || message.wType == PM_LBUTTONDOWN) {
            if (message.wType == PM_LBUTTONDOWN && mReal.Contains(message.Point)) {
                SIGNED top = mReal.wTop + 1;
                for (unsigned i = 0; i < count_; ++i, top += 26) {
                    if (message.Point.y >= top && message.Point.y < top + 26) {
                        selected_ = i;
                        Repaint(*this);
                        break;
                    }
                }
            }
            if (message.wType == PM_LBUTTONUP) {
                PegMessage result(owner_, ComboResult);
                result.iData = -1;
                if (mReal.Contains(message.Point)) {
                    SIGNED top = mReal.wTop + 1;
                    for (unsigned i = 0; i < count_; ++i, top += 26) {
                        if (message.Point.y >= top && message.Point.y < top + 26) {
                            result.iData = i;
                            break;
                        }
                    }
                }
                MessageQueue()->Push(result);
            }
            return 0;
        }
        if (message.wType == PM_HIDE && StatusIs(PSF_OWNS_POINTER)) {
            ReleasePointer();
        }
        return PegThing::Message(message);
    }

  private:
    PegComboBox *owner_;
    const TCHAR *const *items_;
    unsigned count_, selected_;
};
} // namespace

PegBitmapButton::PegBitmapButton(const PegRect &rect, WORD id, CPPEG::ToolIcon icon, WORD style)
    : PegButton(rect, id, style), icon_(icon) {
    Type(TYPE_BMBUTTON);
}

void PegBitmapButton::Draw() {
    BeginDraw();
    Bitmap({mReal.wLeft, mReal.wTop}, &toolbarFace[Pressed() ? 1 : 0]);
    const UCHAR *const icons[] = {transmitIcon, receiveIcon, screenIcon, iconEdit, iconNew,
                                  iconOpen,     iconRun,     iconOutput, iconMain, iconClose,
                                  iconSave,     iconCut,     iconCopy,   iconPaste};
    static constexpr UCHAR resizeMask[] = {
        0,    0,    0,    0, 0,    0, 0,    0, 0,    0,    0,    0, 0,    0,    0,    0,
        0x0f, 0xff, 0xe0, 0, 0x08, 0, 0x20, 0, 0x08, 0,    0x20, 0, 0x08, 0,    0x20, 0,
        0x0f, 0xff, 0xe0, 0, 0,    0, 0,    0, 0x01, 0x80, 0,    0, 0x03, 0xc0, 0,    0,
        0x07, 0xe0, 0,    0, 0,    0, 0,    0, 0x0f, 0xff, 0xe0, 0, 0x08, 0,    0x20, 0,
        0x08, 0,    0x20, 0, 0x08, 0, 0x20, 0, 0x0f, 0xff, 0xe0, 0, 0,    0,    0,    0,
        0,    0,    0,    0, 0,    0, 0,    0, 0,    0,    0,    0, 0,    0,    0,    0};
    static constexpr UCHAR swapMask[] = {
        0,    0,    0,    0, 0,    0,    0,    0, 0,    0,    0,    0, 0,    0,    0,    0,
        0x03, 0xc0, 0,    0, 0x07, 0xe0, 0,    0, 0x0f, 0xf0, 0,    0, 0x03, 0xc0, 0,    0,
        0x03, 0xc0, 0,    0, 0x03, 0xc0, 0,    0, 0x03, 0xc0, 0,    0, 0x03, 0xc0, 0,    0,
        0,    0x03, 0xc0, 0, 0,    0x03, 0xc0, 0, 0,    0x03, 0xc0, 0, 0,    0x03, 0xc0, 0,
        0,    0x03, 0xc0, 0, 0,    0x0f, 0xf0, 0, 0,    0x07, 0xe0, 0, 0,    0x03, 0xc0, 0,
        0,    0,    0,    0, 0,    0,    0,    0, 0,    0,    0,    0, 0,    0,    0,    0};
    static const UCHAR *const sheetIcons[] = {iconDecimal, iconBold,   iconMath,   iconJustify,
                                              iconCell,    iconPlot,   iconDelRow, iconDelCol,
                                              iconInsRow,  iconInsCol, iconFill,   iconSort};
    static const UCHAR *const systemIcons[] = {iconSysReset, iconSysInit,    iconSysDisplay,
                                               iconSysPower, iconSysLang,    iconSysKeyboard,
                                               iconSysShift, iconSysMemory,  iconSysEnding,
                                               iconSysTouch, iconSysBattery, iconSysAbout};
    const UCHAR *bits =
        static_cast<unsigned>(icon_) >= static_cast<unsigned>(CPPEG::ToolIcon::SysReset)
            ? systemIcons[static_cast<unsigned>(icon_) -
                          static_cast<unsigned>(CPPEG::ToolIcon::SysReset)]
        : icon_ == CPPEG::ToolIcon::Resize ? resizeMask
        : icon_ == CPPEG::ToolIcon::Swap   ? swapMask
        : static_cast<unsigned>(icon_) >= static_cast<unsigned>(CPPEG::ToolIcon::Decimal)
            ? sheetIcons[static_cast<unsigned>(icon_) -
                         static_cast<unsigned>(CPPEG::ToolIcon::Decimal)]
            : icons[static_cast<unsigned>(icon_)];
    SIGNED x = mReal.wLeft + (mReal.Width() - 29) / 2;
    SIGNED y = mReal.wTop + (mReal.Height() - 24) / 2 - 1;
    if (Enabled() && !Pressed()) {
        DrawMask(*this, bits, x, y + 2, 0xe71c);
    }
    DrawMask(*this, bits, x, y, Enabled() ? (Pressed() ? BLACK : 0x5acb) : 0xbdf7);
    EndDraw();
}

PegToolBar::PegToolBar(const PegRect &rect) : PegThing(rect, 0, FF_NONE) {
    Type(TYPE_TOOL_BAR);
    AddStatus(PSF_NONCLIENT);
    RemoveStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
}

void PegToolBar::AddButton(WORD id, CPPEG::ToolIcon icon, bool enabled) {
    AddToEnd(new PegBitmapButton(mReal, id, icon, enabled ? AF_ENABLED : 0), FALSE);
    ++count_;
    LayoutButtons();
}

void PegToolBar::LayoutButtons() {
    unsigned index = 0;
    for (PegThing *child = First(); child; child = child->Next(), ++index) {
        SIGNED x = mReal.wRight + 10;
        if (index >= page_ * 7 && index < page_ * 7 + 7) {
            x = mReal.wLeft + (index - page_ * 7) * 41;
        }
        child->Resize({x, mReal.wTop, SIGNED(x + 41), mReal.wBottom});
    }
}

void PegToolBar::Resize(PegRect rect) {
    PegThing::Resize(rect);
    LayoutButtons();
}

void PegToolBar::Draw() {
    BeginDraw();
    // VFT_Class_0115::virtual_1dc; RGB565 table at ROM 0xebbd7c.
    constexpr COLORVAL palette[] = {0x9db8, 0x4a8b, 0x4acb, 0x5b0d, 0x638f, 0x7c52, 0x8cd4,
                                    0x9536, 0x9d77, 0xa5b8, 0xadf9, 0xbe39, 0xce9b};
    Rectangle(mReal, PegColor(palette[0], palette[0], CF_FILL), 0);
    for (SIGNED i = 0; i < 8; ++i) {
        SIGNED y = mReal.wTop + i;
        Line(mReal.wLeft, y, mReal.wRight, y, PegColor(palette[i + 1], 0, CF_NONE));
    }
    for (SIGNED i = 0; i < 4; ++i) {
        SIGNED y = mReal.wBottom - 3 + i;
        Line(mReal.wLeft, y, mReal.wRight, y, PegColor(palette[i + 9], 0, CF_NONE));
    }
    DrawChildren();
    // The original reserves a 25-pixel overflow control (24 visible at x=296).
    constexpr UCHAR arrow[] = {0x60, 0,    0x78, 0,    0x7e, 0,    0x7f, 0x80, 0x7f,
                               0x80, 0x7e, 0,    0x78, 0,    0x60, 0,    0,    0};
    SIGNED x = mReal.wRight - 23;
    Bitmap({x, mReal.wTop}, &toolbarFace[0]);
    DrawMask(*this, arrow, x + 8, mReal.wTop + 13, count_ > 7 ? 0x5acb : 0xe71c, 9, 9, 2);
    EndDraw();
}

SIGNED PegToolBar::Message(const PegMessage &message) {
    if (message.wType == PM_LBUTTONUP && count_ > 7 && message.Point.x >= mReal.wRight - 23) {
        ++page_;
        if (page_ * 7 >= count_) {
            page_ = 0;
        }
        LayoutButtons();
        Repaint(*this);
        return 0;
    }
    if (Parent() && message.pSource && message.pSource->Parent() == this &&
        message.wType == SIGNAL(message.iData, PSF_CLICKED)) {
        PegMessage forwarded(Parent(), message.wType);
        forwarded.iData = message.iData;
        forwarded.pSource = this;
        MessageQueue()->Push(forwarded);
        return 0;
    }
    return PegThing::Message(message);
}

PegComboBox::PegComboBox(const PegRect &rect, WORD id, const TCHAR *const *items,
                         unsigned count, unsigned selected)
    : PegButton(rect, id), items_(items), count_(count), selected_(selected) {
    Type(TYPE_COMBO);
}

unsigned PegComboBox::SelectedIndex() const {
    return selected_;
}

void PegComboBox::Select(unsigned index) {
    if (index < count_) {
        selected_ = index;
        Repaint(*this);
    }
}

void PegComboBox::SetItems(const TCHAR *const *items, unsigned count, unsigned selected) {
    CloseList();
    items_ = items;
    count_ = count;
    selected_ = selected < count ? selected : 0;
    Repaint(*this);
}

void PegComboBox::Draw() {
    BeginDraw();
    Rectangle(mReal, PegColor(0x8410, WHITE, CF_FILL), 1);
    SIGNED x = mReal.wRight - 24;
    bool open = Pressed() || popup_;
    // The prompt and open button are separate stock objects. Opening the
    // list presses the arrow, not the current-value prompt.
    PegRect field = {mReal.wLeft, mReal.wTop, SIGNED(x - 1), mReal.wBottom};
    Rectangle(field, PegColor(0x8410, WHITE, CF_FILL), 1);
    Line(field.wLeft + 1, field.wTop + 1, field.wRight - 1, field.wTop + 1,
         PegColor(0xdedb, 0, CF_NONE), 3);
    Line(field.wLeft + 1, field.wTop + 1, field.wLeft + 1, field.wBottom - 1,
         PegColor(0xe73c, 0, CF_NONE));
    Line(field.wLeft + 1, field.wBottom - 1, field.wRight - 1, field.wBottom - 1,
         PegColor(0xef7d, 0, CF_NONE));
    Bitmap({x, mReal.wTop}, &comboFace[open ? 1 : 0]);
    for (SIGNED i = 0; i < 5; ++i) {
        if (!open && Enabled()) {
            Line(x + 7 + i, mReal.wTop + 12 + i, x + 17 - i, mReal.wTop + 12 + i,
                 PegColor(0xe71c, 0, CF_NONE));
        }
    }
    for (SIGNED i = 0; i < 5; ++i) {
        COLORVAL ink = open ? BLACK : (Enabled() ? 0x5acb : 0xbdf7);
        Line(x + 7 + i, mReal.wTop + 10 + i, x + 17 - i, mReal.wTop + 10 + i,
             PegColor(ink, 0, CF_NONE));
    }
    CPPEG::DrawShadowText(*this, {SIGNED(mReal.wLeft + 5), SIGNED(mReal.wTop + 4)},
                          count_ ? items_[selected_] : u"", &StockFont3,
                          Enabled() ? 0x5acb : 0xbdf7, Enabled());
    EndDraw();
}

void PegComboBox::OpenList() {
    if (!Parent() || popup_ || !count_) {
        return;
    }
    SIGNED top = mReal.wBottom + 1;
    SIGNED bottom = top + count_ * 26 + 1;
    popup_ = new ComboList({mReal.wLeft, top, mReal.wRight, bottom}, this, items_, count_,
                           selected_);
    Parent()->Add(popup_, FALSE);
    popup_->CapturePointer();
    Repaint(*Parent());
}

void PegComboBox::CloseList() {
    if (!popup_) {
        return;
    }
    PegThing *old = popup_;
    popup_ = nullptr;
    if (old->StatusIs(PSF_OWNS_POINTER)) {
        old->ReleasePointer();
    }
    if (old->Parent()) {
        old->Parent()->Remove(old, FALSE);
    }
    MessageQueue()->Purge(old);
    delete old;
}

SIGNED PegComboBox::Message(const PegMessage &message) {
    if (message.wType == ComboResult) {
        CloseList();
        if (message.iData >= 0 && unsigned(message.iData) < count_) {
            selected_ = message.iData;
            CheckSendSignal(PSF_CLICKED);
        }
        if (Parent()) {
            Repaint(*Parent());
        }
        return 0;
    }
    if (message.wType == PM_HIDE) {
        CloseList();
    }
    if (message.wType == PM_LBUTTONUP && Pressed() && Enabled() &&
        mReal.Contains(message.Point)) {
        if (StatusIs(PSF_OWNS_POINTER)) {
            ReleasePointer();
        }
        SetPressed(false);
        OpenList();
        return 0;
    }
    return PegButton::Message(message);
}
