#include <gui/peg/cpcontrols.hpp>

extern PegFont StockFont3;

namespace {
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

void DrawMask(PegThing &thing, const UCHAR *bits, SIGNED x, SIGNED y, COLORVAL color) {
    for (SIGNED row = 0; row < 24; ++row) {
        for (SIGNED col = 0; col < 29; ++col) {
            if (bits[row * 4 + (col >> 3)] & (0x80 >> (col & 7))) {
                thing.Line(x + col, y + row, x + col, y + row,
                           PegColor(color, 0, CF_NONE));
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
            if (i == selected_) {
                Rectangle({SIGNED(mReal.wLeft + 1), y, SIGNED(mReal.wRight - 1),
                           SIGNED(y + 25)},
                          PegColor(0xdedf, 0xdedf, CF_FILL), 0);
            }
            CPPEG::DrawShadowText(*this, {SIGNED(mReal.wLeft + 6), SIGNED(y + 4)},
                                  items_[i], &StockFont3);
        }
        EndDraw();
    }

    SIGNED Message(const PegMessage &message) override {
        if (message.wType == PM_LBUTTONUP || message.wType == PM_LBUTTONDOWN) {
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
    const UCHAR *bits = icon_ == CPPEG::ToolIcon::Transmit ? transmitIcon
                        : icon_ == CPPEG::ToolIcon::Receive ? receiveIcon
                                                          : screenIcon;
    SIGNED x = mReal.wLeft + 6;
    SIGNED y = mReal.wTop + 5;
    if (Enabled() && !Pressed()) {
        DrawMask(*this, bits, x, y + 2, 0xe71c);
    }
    DrawMask(*this, bits, x, y, Enabled() ? (Pressed() ? BLACK : 0x5acb) : 0xbdf7);
    EndDraw();
}

PegToolBar::PegToolBar(const PegRect &rect) : PegThing(rect, 0, FF_NONE) {
    Type(TYPE_TOOL_BAR);
    AddStatus(PSF_NONCLIENT);
    RemoveStatus(PSF_SELECTABLE | PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
}

void PegToolBar::AddButton(WORD id, CPPEG::ToolIcon icon, bool enabled) {
    AddToEnd(new PegBitmapButton(mReal, id, icon, enabled ? AF_ENABLED : 0), FALSE);
    LayoutButtons();
}

void PegToolBar::LayoutButtons() {
    SIGNED x = mReal.wLeft + 2;
    for (PegThing *child = First(); child; child = child->Next(), x += 42) {
        child->Resize({x, mReal.wTop, SIGNED(x + 40), SIGNED(mReal.wTop + 35)});
    }
}

void PegToolBar::Resize(PegRect rect) {
    PegThing::Resize(rect);
    LayoutButtons();
}

void PegToolBar::Draw() {
    BeginDraw();
    CPPEG::DrawMenuPattern(*this, mReal);
    DrawChildren();
    EndDraw();
}

SIGNED PegToolBar::Message(const PegMessage &message) {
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

void PegComboBox::Draw() {
    BeginDraw();
    Rectangle(mReal, PegColor(0x8410, WHITE, CF_FILL), 1);
    SIGNED x = mReal.wRight - 24;
    Bitmap({x, mReal.wTop}, &comboFace[Pressed() || popup_ ? 1 : 0]);
    for (SIGNED i = 0; i < 5; ++i) {
        Line(x + 7 + i, mReal.wTop + 10 + i, x + 17 - i, mReal.wTop + 10 + i,
             PegColor(Enabled() ? 0x5acb : 0xbdf7, 0, CF_NONE));
    }
    CPPEG::DrawShadowText(*this, {SIGNED(mReal.wLeft + 5), SIGNED(mReal.wTop + 4)},
                          items_[selected_], &StockFont3, Enabled() ? 0x5acb : 0xbdf7);
    EndDraw();
}

void PegComboBox::OpenList() {
    if (!Parent() || popup_) {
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
