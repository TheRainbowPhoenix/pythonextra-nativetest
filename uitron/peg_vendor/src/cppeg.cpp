#include <gui/peg/cppeg.hpp>
extern "C" void trace(const char *);

extern PegFont StockFont3;
void OpenSettings(PegPresentationManager *);
bool HandleAuxHardwareKey(unsigned, unsigned);
bool HandleEditorHardwareKey(unsigned, unsigned);

namespace {
#include "cppeg_chrome.inc"
#include "cppeg_menu_close.inc"

PegBitmap closeImages[] = {
    {BMF_HAS_TRANS, 16, 24, 24, 0x410, reinterpret_cast<UCHAR *>(closeOff)},
    {BMF_HAS_TRANS, 16, 24, 24, 0x410, reinterpret_cast<UCHAR *>(closeOn)},
};
PegBitmap menuCloseImages[] = {
    {BMF_HAS_TRANS, 16, 24, 24, 0x410,
     reinterpret_cast<UCHAR *>(const_cast<COLORVAL *>(menuCloseOff))},
    {BMF_HAS_TRANS, 16, 24, 24, 0x410,
     reinterpret_cast<UCHAR *>(const_cast<COLORVAL *>(menuCloseOn))},
};
TCHAR clipboardText[1025]{};
PegBitmap warningImage = {
    BMF_HAS_TRANS, 16, 75, 75, 0x410, reinterpret_cast<UCHAR *>(warningPixels)};

// Big-endian RGB565 words from fw3070(1).bin, initialized RAM copy in 7002.
// See CPPEG-PORT.md for the address mapping and extraction command.
constexpr COLORVAL menuPalette[] = {0xdedb, 0xef3d, 0xffff, 0xf7be, 0xef7d,
                                    0xf79e, 0xf7de, 0xe71c, 0x4a8a};
constexpr COLORVAL statusPalette[] = {0xffff, 0x9492, 0xef7d, 0xffdf, 0xf79e, 0xf7be};
constexpr COLORVAL titlePalette[] = {0x6b4d, 0x0841, 0xa514, 0x18c3, 0x2104, 0x2945,
                                     0x3186, 0x39c7, 0x4a49, 0x528a, 0x5acb, 0x1082};
constexpr COLORVAL popupPalette[] = {0x8410, 0xffff, 0x7bcf, 0x9cd3, 0xce59, 0xef5d};
constexpr SIGNED RowHeight = 22;

// SH PegMenuButton minimum rectangle is 0..23, or 0..0 for a separator.
SIGNED MenuRowHeight(const PegMenuDescription &desc, bool native) {
    return native ? (desc.wStyle & BF_SEPARATOR ? 1 : 24) : RowHeight;
}

constexpr WORD MenuDismiss = 0x7f;

void Fill(PegThing &thing, const PegRect &rect, COLORVAL color) {
    if (rect.Width() > 0 && rect.Height() > 0) {
        thing.Rectangle(rect, PegColor(color, color, CF_FILL), 0);
    }
}

void Row(PegThing &thing, const PegRect &rect, SIGNED y, COLORVAL color, SIGNED height = 1) {
    if (y < rect.wTop || y > rect.wBottom) {
        return;
    }
    SIGNED bottom = y + height - 1;
    if (bottom > rect.wBottom) {
        bottom = rect.wBottom;
    }
    Fill(thing, {rect.wLeft, y, rect.wRight, bottom}, color);
}

void Redraw(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

bool Click(const PegMessage &message) {
    return message.wType >= FIRST_SIGNAL && message.pSource && message.iData > 0 &&
           message.wType == SIGNAL(message.iData, PSF_CLICKED);
}
} // namespace

void CPPEG::SetClipboardText(const TCHAR *text, unsigned length) {
    if (!text) {
        return;
    }
    if (length > 1024) {
        length = 1024;
    }
    for (unsigned i = 0; i < length; ++i) {
        clipboardText[i] = text[i];
    }
    clipboardText[length] = 0;
    PegThing::SharedPresentation()->SetScratchPad(clipboardText);
}

const TCHAR *CPPEG::GetClipboardText() {
    const TCHAR *value = PegThing::SharedPresentation()->GetScratchPad();
    return value ? value : u"";
}

unsigned CPPEG::ClipboardLength() {
    const TCHAR *value = GetClipboardText();
    unsigned length = 0;
    while (length < 1024 && value[length]) {
        ++length;
    }
    return length;
}

// FUN_800f9e5a: white CPPEG text-button face, raised and selected palettes.
void CPPEG::DrawButtonPattern(PegThing &thing, const PegRect &rect, bool pressed) {
    constexpr COLORVAL normal[] = {0x738e, 0xad75, 0xdefb, 0xef7d, 0xad75, 0xffdf,
                                   0xef3d, 0xef5d, 0xef7d, 0xf79e, 0xf7be};
    constexpr COLORVAL selected[] = {0x738e, 0x5cb5, 0x5dda, 0x5e5d, 0x84f5, 0xb77f,
                                     0x8ebd, 0x4e7e, 0x56bf, 0x56bf, 0x5ebf};
    const COLORVAL *colors = pressed ? selected : normal;
    Fill(thing, rect, WHITE);
    if (rect.Width() < 15 || rect.Height() < 17) {
        return;
    }
    auto line = [&](SIGNED x1, SIGNED y1, SIGNED x2, SIGNED y2, COLORVAL color) {
        thing.Line(x1, y1, x2, y2, PegColor(color, 0, CF_NONE));
    };
    SIGNED l = rect.wLeft, t = rect.wTop, r = rect.wRight, b = rect.wBottom;
    line(r - 1, t + 1, r - 1, b - (pressed ? 2 : 1), 0xef5d);
    line(r, t + 2, r, b - (pressed ? 3 : 2), 0xf7be);
    line(l + 1, b - 2, r - 2, b - 2, pressed ? 0xd69a : 0xc618);
    line(l + 2, b - 1, r - 2, b - 1, pressed ? 0xef5d : 0xd69a);
    line(l + 3, b, r - 2, b, pressed ? 0xf7be : 0xef5d);
    PegRect face = {l, t, SIGNED(r - 2), SIGNED(b - 3)};
    COLORVAL fill = pressed ? 0x5edf : WHITE;
    thing.Rectangle(face, PegColor(0xb596, fill, CF_FILL), 1);
    face--;
    for (unsigned i = 0; i < 4; ++i) {
        thing.Rectangle(face, PegColor(colors[i], fill, CF_FILL), 1);
        if (i != 0) {
            SIGNED inset = i == 2 ? 2 : 1;
            line(face.wLeft + inset, face.wTop, face.wRight - inset, face.wTop, colors[i + 3]);
        }
        face--;
    }
    for (SIGNED i = 0; i < 4; ++i) {
        Row(thing, face, face.wTop + i, colors[i + 7]);
    }
}

// FUN_800fef34: original line order matters at the inner corners.
void CPPEG::DrawDialogPattern(PegThing &thing, const PegRect &rect, SIGNED titleHeight) {
    Fill(thing, rect, WHITE);
    constexpr COLORVAL sides[] = {0x5acb, 0xbdd7, 0xdedb, 0xef5d, 0xf79e};
    constexpr COLORVAL top[] = {0xbdd7, 0xad55, 0xce59, 0xe71c, 0xf79e};
    constexpr COLORVAL bottom[] = {0xb596, 0x5acb, 0x9492, 0xa514, 0xbdd7, 0xdedb, 0xf79e};
    constexpr SIGNED topInset[] = {1, 1, 2, 3, 4};
    SIGNED y = rect.wTop + titleHeight;
    for (SIGNED n = 0; n < 5; ++n) {
        PegColor edge(sides[n], 0, CF_NONE);
        thing.Line(rect.wLeft + n, y, rect.wLeft + n, rect.wBottom, edge);
        thing.Line(rect.wRight - n, y, rect.wRight - n, rect.wBottom, edge);
    }
    for (SIGNED n = 0; n < 5; ++n) {
        SIGNED inset = topInset[n];
        thing.Line(rect.wLeft + inset, y + n, rect.wRight - inset, y + n,
                   PegColor(top[n], 0, CF_NONE));
    }
    for (SIGNED n = 0; n < 7; ++n) {
        SIGNED inset = n < 2 ? 1 : 0;
        thing.Line(rect.wLeft + inset, rect.wBottom - 6 + n, rect.wRight - inset,
                   rect.wBottom - 6 + n, PegColor(bottom[n], 0, CF_NONE));
    }
}

void CPPEG::DrawShadowText(PegThing &thing, PegPoint point, const TCHAR *text, PegFont *font,
                           COLORVAL foreground, bool shadow, COLORVAL shadowColor) {
    // FUN_801200d0, PegThing default shadowType == 1: no horizontal shift.
    if (shadow) {
        PegColor ink(shadowColor, WHITE, CF_NONE);
        thing.DrawText({point.x, SIGNED(point.y + 2)}, text, ink, font);
    }
    PegColor ink(foreground, WHITE, CF_NONE);
    thing.DrawText(point, text, ink, font);
}

PegBitmap *CPPEG::WarningBitmap() {
    return &warningImage;
}

// PegScreen::InversionBkCP, ROM palette 0x8c1a420e.
void CPPEG::DrawSelectionPattern(PegThing &thing, const PegRect &rect) {
    constexpr COLORVAL colors[] = {0x23d5, 0x9e5c, 0x3d3a, 0x3dbc, 0x4e1e,
                                   0x569f, 0x4e5e, 0x45fd, 0x353b, 0x2373};
    Fill(thing, rect, colors[5]);
    for (SIGNED i = 0; i < 5; ++i) {
        Row(thing, rect, rect.wTop + i, colors[i]);
    }
    for (SIGNED i = 0; i < 4; ++i) {
        Row(thing, rect, rect.wBottom - 3 + i, colors[i + 6]);
    }
    for (SIGNED i = 0; i < 4; ++i) {
        thing.Line(rect.wLeft + i, rect.wTop + i + 1, rect.wLeft + i, rect.wBottom - i - 1,
                   PegColor(colors[i ? i + 1 : 0], 0, CF_NONE));
        thing.Line(rect.wRight - i, rect.wTop + i + 1, rect.wRight - i, rect.wBottom - i - 1,
                   PegColor(colors[9 - i], 0, CF_NONE));
    }
    thing.Line(rect.wLeft + 1, rect.wTop + 1, rect.wLeft + 1, rect.wTop + 1,
               PegColor(0x54d8, 0, CF_NONE));
}

void CPPEG::DrawMenuPattern(PegThing &thing, const PegRect &rect) {
    Fill(thing, rect, menuPalette[6]);
    for (SIGNED i = 0; i < 4; ++i) {
        Row(thing, rect, rect.wTop + i, menuPalette[i]);
    }
    Row(thing, rect, rect.wTop + 4, menuPalette[4], 3);
    Row(thing, rect, rect.wTop + 7, menuPalette[5], 4);
    Row(thing, rect, rect.wTop + 11, menuPalette[3], 3);
    Row(thing, rect, rect.wBottom - 2, menuPalette[3]);
    Row(thing, rect, rect.wBottom - 1, menuPalette[7]);
    Row(thing, rect, rect.wBottom, menuPalette[8]);
}

void CPPEG::DrawStatusPattern(PegThing &thing, const PegRect &rect) {
    Fill(thing, rect, statusPalette[0]);
    for (SIGNED i = 0; i < 4; ++i) {
        Row(thing, rect, rect.wTop + i, statusPalette[i + 1]);
    }
    Row(thing, rect, rect.wTop + 4, statusPalette[5], 2);
    Row(thing, rect, rect.wTop + 6, statusPalette[3], 2);
    Row(thing, rect, rect.wBottom, statusPalette[3]);
}

void CPPEG::DrawTitlePattern(PegThing &thing, const PegRect &rect) {
    Fill(thing, rect, titlePalette[0]);
    Row(thing, rect, rect.wTop, titlePalette[1], 2);
    if (rect.Width() >= 6) {
        Row(thing, {SIGNED(rect.wLeft + 2), rect.wTop, SIGNED(rect.wRight - 3), rect.wBottom},
            rect.wTop + 1, titlePalette[2]);
    }
    for (SIGNED i = 2; i <= 9; ++i) {
        Row(thing, rect, rect.wTop + i, titlePalette[i + 1]);
    }
    constexpr unsigned bottom[] = {10, 9, 8, 5, 3};
    for (SIGNED i = 0; i < 5; ++i) {
        Row(thing, rect, rect.wBottom - 4 + i, titlePalette[bottom[i]]);
    }
    if (rect.Width() > 8 && rect.Height() > 15) {
        constexpr SIGNED start[] = {1, 6, 8, 10};
        constexpr SIGNED end[] = {1, 2, 3, 4};
        constexpr unsigned shade[] = {11, 6, 8, 10};
        for (SIGNED i = 0; i < 4; ++i) {
            PegColor color(titlePalette[shade[i]], 0, CF_NONE);
            thing.Line(rect.wLeft + i, rect.wTop + start[i], rect.wLeft + i,
                       rect.wBottom - end[i], color);
            thing.Line(rect.wRight - i, rect.wTop + start[i], rect.wRight - i,
                       rect.wBottom - end[i], color);
        }
    }
}

PegButton::PegButton(const PegRect &rect, WORD id, WORD style)
    : PegThing(rect, id, style & ~BF_SELECTED) {
    Type(TYPE_BUTTON);
    muColors[PCI_NORMAL] = 0xffff;
    muColors[PCI_SELECTED] = 0x07ff;
    muColors[PCI_NTEXT] = 0x5acb;
    muColors[PCI_STEXT] = 0;
    SetSignals(SIGMASK(PSF_CLICKED));
    AddStatus(PSF_MOVEABLE | PSF_SIZEABLE);
    RemoveStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
    if (!Enabled()) {
        RemoveStatus(PSF_SELECTABLE);
    }
}

bool PegButton::Enabled() const {
    return (mwStyle & AF_ENABLED) != 0;
}

bool PegButton::Pressed() const {
    return (mwStyle & BF_SELECTED) != 0;
}

void PegButton::SetPressed(bool pressed) {
    if (pressed == Pressed()) {
        return;
    }
    if (pressed) {
        mwStyle |= BF_SELECTED;
    } else {
        mwStyle &= ~BF_SELECTED;
    }
    Redraw(*this);
}

void PegButton::DrawFace() {
    if (mwStyle & AF_TRANSPARENT) {
        return;
    }
    Fill(*this, mReal, muColors[PCI_NORMAL]);
    if (mReal.Width() < 3 || mReal.Height() < 3 || (mwStyle & FF_NONE)) {
        return;
    }
    PegColor edge(0x8410, 0, CF_NONE);
    Rectangle(mReal, edge, 1);
    SIGNED l = mReal.wLeft + 1, r = mReal.wRight - 1, t = mReal.wTop + 1, b = mReal.wBottom - 1;
    if (Pressed()) {
        Line(l, t, r, t, edge);
        Line(l, t, l, b, edge);
    } else {
        Line(r, t, r, b, edge);
        Line(l, b, r, b, edge);
    }
}

void PegButton::Draw() {
    BeginDraw();
    DrawFace();
    DrawChildren();
    EndDraw();
}

void PegButton::Style(WORD style) {
    if (!(style & AF_ENABLED)) {
        if (StatusIs(PSF_OWNS_POINTER)) {
            ReleasePointer();
        }
        KillTimer(1);
        style &= ~BF_SELECTED;
        RemoveStatus(PSF_SELECTABLE);
    } else {
        AddStatus(PSF_SELECTABLE);
    }
    PegThing::Style(style);
    Redraw(*this);
}

void PegButton::Enable() {
    Style(mwStyle | AF_ENABLED);
}

void PegButton::Disable() {
    Style(mwStyle & ~AF_ENABLED);
}

SIGNED PegButton::Message(const PegMessage &message) {
    switch (message.wType) {
    case PM_LBUTTONDOWN:
        if (!Enabled() || !mReal.Contains(message.Point) || StatusIs(PSF_OWNS_POINTER)) {
            return 0;
        }
        CapturePointer();
        SetPressed(true);
        if (mwStyle & BF_REPEAT) {
            SetTimer(1, 2, 1);
        }
        if (mwStyle & BF_DOWNACTION) {
            CheckSendSignal(PSF_CLICKED);
        }
        return 0;
    case PM_POINTER_MOVE:
        if (StatusIs(PSF_OWNS_POINTER)) {
            SetPressed(Enabled() && mReal.Contains(message.Point));
        }
        return 0;
    case PM_LBUTTONUP: {
        bool clicked = Enabled() && Pressed() && mReal.Contains(message.Point);
        if (StatusIs(PSF_OWNS_POINTER)) {
            ReleasePointer();
        }
        KillTimer(1);
        SetPressed(false);
        if (clicked && !(mwStyle & BF_DOWNACTION)) {
            CheckSendSignal(PSF_CLICKED);
        }
        return 0;
    }
    case PM_TIMER:
        if (message.iData == 1 && Enabled() && Pressed() && (mwStyle & BF_REPEAT)) {
            CheckSendSignal(PSF_CLICKED);
        }
        return 0;
    case PM_HIDE:
        if (StatusIs(PSF_OWNS_POINTER)) {
            ReleasePointer();
        }
        KillTimer(1);
        mwStyle &= ~BF_SELECTED;
        break;
    default:
        break;
    }
    return PegThing::Message(message);
}

PegTextButton::PegTextButton(const PegRect &rect, const TCHAR *text, WORD id, WORD style)
    : PegButton(rect, id, style), text_(text), font_(&StockFont3) {
    Type(TYPE_TEXTBUTTON);
}

void PegTextButton::SetFont(PegFont *font) {
    font_ = font ? font : &StockFont3;
    Redraw(*this);
}

void PegTextButton::DrawLabel(bool leftAligned) {
    if (!text_) {
        return;
    }
    SIGNED x = leftAligned ? mReal.wLeft + 5
                           : mReal.wLeft + (mReal.Width() - TextWidth(text_, font_)) / 2;
    if (x < mReal.wLeft + 2) {
        x = mReal.wLeft + 2;
    }
    SIGNED y = mReal.wTop + (mReal.Height() - TextHeight(text_, font_)) / 2;
    if (Type() == TYPE_TEXTBUTTON) {
        x = mReal.wLeft + 5 + (mReal.Width() - 12 - TextWidth(text_, font_)) / 2;
        SIGNED height = mReal.Height() - 13;
        y = mReal.wTop + 5;
        if (height >= TextHeight(text_, font_)) {
            y += (height - TextHeight(text_, font_)) / 2;
        }
    }
    if (Type() == TYPE_MENU_BUTTON || Pressed()) {
        ++y;
    }
    COLORVAL color =
        Enabled() ? (Pressed() ? muColors[PCI_STEXT] : muColors[PCI_NTEXT]) : 0x8410;
    CPPEG::DrawShadowText(*this, {x, y}, text_, font_, color, !Pressed());
}

void PegTextButton::Draw() {
    BeginDraw();
    if (mwStyle & (AF_TRANSPARENT | FF_NONE)) {
        DrawFace();
    } else {
        CPPEG::DrawButtonPattern(*this, mReal, Pressed());
    }
    DrawLabel(false);
    DrawChildren();
    EndDraw();
}

PegMenuButton::PegMenuButton(const PegRect &rect, const PegMenuDescription &desc, WORD id,
                             bool inBar)
    : PegTextButton(rect, desc.pText, id, desc.wStyle), inBar_(inBar),
      submenu_(desc.pSubMenu) {
    Type(TYPE_MENU_BUTTON);
    if (desc.wStyle & BF_SEPARATOR) {
        RemoveStatus(PSF_SELECTABLE);
    }
}

void PegMenuButton::Draw() {
    BeginDraw();
    if (mwStyle & BF_SEPARATOR) {
        Row(*this, mReal, mReal.wTop + mReal.Height() / 2, 0x8410);
    } else {
        if (Pressed()) {
            Fill(*this, mReal, 0x07ff);
        } else if (inBar_) {
            CPPEG::DrawMenuPattern(*this, Parent() ? Parent()->mReal : mReal);
        } else {
            Fill(*this, mReal, 0xffff);
        }
        DrawLabel(!inBar_);
        if (!inBar_ && submenu_) {
            SIGNED x = mReal.wRight - 9;
            SIGNED y = (mReal.wTop + mReal.wBottom) / 2;
            for (SIGNED i = 0; i < 5; ++i) {
                Line(x + i, y - 4 + i, x + i, y + 4 - i, PegColor(0x5acb, 0, CF_NONE));
            }
        }
    }
    EndDraw();
}

PegMenu::PegMenu(const PegRect &rect, const PegMenuDescription *desc, PegThing *owner,
                 bool native)
    : PegThing(rect, 0, FF_NONE), owner_(owner) {
    Type(TYPE_MENU);
    AddStatus(PSF_ALWAYS_ON_TOP | PSF_NONCLIENT | PSF_VIEWPORT);
    RemoveStatus(PSF_ACCEPTS_FOCUS);
    SIGNED y = rect.wTop + 1;
    for (; desc->pText; ++desc) {
        SIGNED height = MenuRowHeight(*desc, native);
        PegRect row = {SIGNED(rect.wLeft + 1), y, SIGNED(rect.wRight - 2),
                       SIGNED(y + height - 1)};
        AddToEnd(new PegMenuButton(row, *desc, desc->wId, false), FALSE);
        y += height;
    }
}

void PegMenu::Draw() {
    BeginDraw();
    Rectangle(mReal, PegColor(popupPalette[0], popupPalette[1], CF_FILL), 1);
    for (SIGNED i = 0; i < 4; ++i) {
        Row(*this, mReal, mReal.wBottom - 3 + i, popupPalette[i + 2]);
    }
    DrawChildren();
    EndDraw();
}

SIGNED PegMenu::Message(const PegMessage &message) {
    if (message.wType == PM_HIDE) {
        if (StatusIs(PSF_OWNS_POINTER)) {
            ReleasePointer();
        }
    } else if (message.wType == PM_LBUTTONDOWN) {
        for (PegThing *child = First(); child; child = child->Next()) {
            if (child->StatusIs(PSF_SELECTABLE) && child->mClip.Contains(message.Point)) {
                return child->Message(message);
            }
        }
        if (mReal.Contains(message.Point)) {
            return 0;
        }
        PegMessage cancel(owner_, MenuDismiss);
        cancel.iData = 0;
        cancel.pSource = this;
        MessageQueue()->Push(cancel);
        return 0;
    } else if (message.wType == PM_KEY && message.iData == PK_ESC) {
        PegMessage cancel(owner_, MenuDismiss);
        cancel.iData = 0;
        cancel.pSource = this;
        MessageQueue()->Push(cancel);
        return 0;
    } else if (Click(message) && message.pSource->Parent() == this) {
        PegMessage command(owner_, message.wType);
        command.iData = message.iData;
        command.pSource = this;
        MessageQueue()->Push(command);
        return 0;
    } else if (message.wType == PM_LBUTTONUP || message.wType == PM_POINTER_MOVE) {
        return 0;
    }
    return PegThing::Message(message);
}

namespace {
constexpr WORD CogButton = 0x76c, CloseButton = 0x37;
const PegMenuDescription systemEntries[] = {
    {u"Close", CPPEG::SystemClose, AF_ENABLED, nullptr},
    {u"Keyboard", CPPEG::SystemKeyboard, AF_ENABLED, nullptr},
    {u"Settings", CPPEG::SystemSettings, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription splitEntries[] = {
    {u"Close", CPPEG::SystemClose, AF_ENABLED, nullptr},
    {u"Keyboard", CPPEG::SystemKeyboard, AF_ENABLED, nullptr},
    {u"Settings", CPPEG::SystemSettings, AF_ENABLED, nullptr},
    {u"Resize", CPPEG::SystemZoom, AF_ENABLED, nullptr},
    {u"Swap", CPPEG::SystemSwap, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription cog = {u"\ueea0", CogButton, AF_ENABLED, systemEntries};

class PegMenuCloseButton : public PegButton {
  public:
    explicit PegMenuCloseButton(const PegRect &r) : PegButton(r, CloseButton) {
    }

    void Draw() override {
        BeginDraw();
        Bitmap({mReal.wLeft, mReal.wTop}, &menuCloseImages[Pressed() ? 1 : 0]);
        EndDraw();
    }
};
} // namespace

PegMenuBar::PegMenuBar(const PegRect &rect, const PegMenuDescription *desc, bool application)
    : PegThing(rect, 0, FF_NONE), desc_(desc), application_(application) {
    Type(TYPE_MENU_BAR);
    AddStatus(PSF_NONCLIENT | PSF_ALWAYS_ON_TOP);
    RemoveStatus(PSF_ACCEPTS_FOCUS);
    generatedCog_ = application_ && desc_[0].pText && desc_[0].pText[0] != 0xeea0;
    if (generatedCog_) {
        AddToEnd(new PegMenuButton(rect, cog, CogButton, true), FALSE);
    }
    WORD id = 1;
    for (auto *item = desc_; item->pText; ++item, ++id) {
        AddToEnd(new PegMenuButton(rect, *item, id, true), FALSE);
    }
    if (application_) {
        AddToEnd(new PegMenuCloseButton(rect), FALSE);
    }
    LayoutButtons();
}

void PegMenuBar::LayoutButtons() {
    PegRect bar = mReal;
    // VFT_Class_0181::virtual_1c4: first app button starts at (3, 2).
    SIGNED x = bar.wLeft + (application_ ? 3 : 0);
    SIGNED limit = bar.wRight - (application_ ? 26 : 0);
    for (PegThing *child = First(); child; child = child->Next()) {
        if (application_ && child->Id() == CloseButton) {
            child->Resize({SIGNED(bar.wRight - 25), SIGNED(bar.wTop + 2),
                           SIGNED(bar.wRight - 2), SIGNED(bar.wTop + 25)});
            continue;
        }
        const TCHAR *label =
            child->Id() == CogButton ? cog.pText : desc_[child->Id() - 1].pText;
        // GetMinSize returns text width + 8 as an inclusive right coordinate;
        // PositionButtons adds one more pixel before the next button.
        SIGNED width = TextWidth(label, &StockFont3) + (application_ ? 10 : 18);
        SIGNED right = x + width - 1;
        if (right > limit) {
            right = limit;
        }
        SIGNED top = bar.wTop + (application_ ? 2 : 0);
        SIGNED bottom = application_ ? top + 23 : bar.wBottom;
        child->Resize({x, top, right, bottom});
        x = right + 1;
    }
}

void PegMenuBar::OpenSystemMenu() {
    if (!application_ || !Parent()) {
        return;
    }
    if (popup_) {
        CloseMenu();
        return;
    }
    auto *frame = static_cast<CPMainFrame *>(Parent());
    const PegMenuDescription *entries =
        generatedCog_ ? (frame->HasSecondWindow() ? splitEntries : systemEntries)
                      : desc_[0].pSubMenu;
    OpenMenu(entries, mReal.wLeft + 3);
}

void PegMenuBar::Draw() {
    BeginDraw();
    CPPEG::DrawMenuPattern(*this, mReal);
    DrawChildren();
    EndDraw();
}

void PegMenuBar::Resize(PegRect rect) {
    CloseMenu(false);
    PegThing::Resize(rect);
    LayoutButtons();
}

void PegMenuBar::OpenMenu(const PegMenuDescription *desc, SIGNED left) {
    if (!desc || !desc->pText || !Parent()) {
        return;
    }
    PegRect bar = mReal;
    // FUN_80100662: text width + 32, inclusive rectangle, 3px frame.
    SIGNED width = application_ ? 36 : 80, height = 6;
    for (auto *item = desc; item->pText; ++item) {
        SIGNED need = TextWidth(item->pText, &StockFont3) + (application_ ? 36 : 20);
        if (need > width) {
            width = need;
        }
        height += MenuRowHeight(*item, application_);
    }
    if (width > bar.Width()) {
        width = bar.Width();
    }
    if (left + width - 1 > bar.wRight) {
        left = bar.wRight - width + 1;
    }
    // FUN_80102eb6 anchors an app popup two pixels below its button.
    SIGNED top = bar.wBottom + (application_ ? 0 : 1);
    SIGNED bottom = top + height - 1;
    if (bottom > Parent()->mReal.wBottom) {
        return;
    }
    popup_ =
        new PegMenu({left, top, SIGNED(left + width - 1), bottom}, desc, this, application_);
    Parent()->Add(popup_, FALSE);
    popup_->CapturePointer();
    Redraw(*Parent());
}

void PegMenuBar::CloseMenu(bool redraw) {
    DestroyMenu(submenu_);
    DestroyMenu(popup_);
    if (redraw && Parent()) {
        Redraw(*Parent());
    }
}

void PegMenuBar::DestroyMenu(PegMenu *&menu) {
    if (!menu) {
        return;
    }
    if (menu->StatusIs(PSF_OWNS_POINTER)) {
        menu->ReleasePointer();
    }
    if (menu->Parent()) {
        menu->Parent()->Remove(menu, FALSE);
    }
    for (PegThing *child = menu->First(); child; child = child->Next()) {
        MessageQueue()->Purge(child);
    }
    MessageQueue()->Purge(menu);
    delete menu;
    menu = nullptr;
}

void PegMenuBar::OpenSubMenu(const PegMenuDescription *desc, const PegRect &anchor) {
    DestroyMenu(submenu_);
    SIGNED width = 36, height = 6;
    for (auto *item = desc; item->pText; ++item) {
        SIGNED need = TextWidth(item->pText, &StockFont3) + 36;
        if (need > width) {
            width = need;
        }
        height += MenuRowHeight(*item, application_);
    }
    const PegRect bounds = Parent()->mReal;
    if (width > bounds.Width() || height > bounds.Height()) {
        return;
    }
    SIGNED x = anchor.wRight + 1;
    if (x + width - 1 > bounds.wRight) {
        x = anchor.wLeft - width;
    }
    if (x < bounds.wLeft) {
        x = bounds.wRight - width + 1;
    }
    SIGNED y = anchor.wTop - 1;
    if (y + height - 1 > bounds.wBottom) {
        y = bounds.wBottom - height + 1;
    }
    submenu_ = new PegMenu({x, y, SIGNED(x + width - 1), SIGNED(y + height - 1)}, desc,
                           this, application_);
    Parent()->Add(submenu_, FALSE);
    submenu_->CapturePointer();
    Redraw(*Parent());
    trace("PEG submenu opened\n");
}

void PegMenuBar::ForwardCommand(WORD id) {
    if (!Parent() || !id) {
        return;
    }
    PegMessage command(Parent(), SIGNAL(id, PSF_CLICKED));
    command.iData = id;
    command.pSource = this;
    MessageQueue()->Push(command);
}

SIGNED PegMenuBar::Message(const PegMessage &message) {
    if (submenu_ && message.pSource == submenu_) {
        if (message.wType == MenuDismiss) {
            DestroyMenu(submenu_);
            Redraw(*Parent());
            return 0;
        }
        if (Click(message)) {
            WORD id = message.iData;
            CloseMenu();
            ForwardCommand(id);
            return 0;
        }
    }
    if (popup_ && message.pSource == popup_) {
        if (message.wType == MenuDismiss) {
            CloseMenu();
            return 0;
        }
        if (Click(message)) {
            WORD id = message.iData;
            for (PegThing *child = popup_->First(); child; child = child->Next()) {
                if (child->Id() == id) {
                    auto *button = static_cast<PegMenuButton *>(child);
                    if (button->SubMenu()) {
                        OpenSubMenu(button->SubMenu(), button->mReal);
                        return 0;
                    }
                    break;
                }
            }
            CloseMenu();
            ForwardCommand(id);
            return 0;
        }
    }
    if (Click(message) && message.pSource->Parent() == this) {
        if (application_ && message.iData == CloseButton) {
            CloseMenu(false);
            ForwardCommand(CPPEG::SystemClose);
            return 0;
        }
        if (application_ &&
            (message.iData == CogButton || (!generatedCog_ && message.iData == 1))) {
            OpenSystemMenu();
            return 0;
        }
        const auto &item = desc_[message.iData - 1];
        SIGNED left = message.pSource->mReal.wLeft;
        CloseMenu(false);
        if (item.pSubMenu) {
            OpenMenu(item.pSubMenu, left);
        } else {
            ForwardCommand(item.wId);
        }
        return 0;
    }
    if (message.wType == PM_HIDE) {
        SIGNED result = PegThing::Message(message);
        CloseMenu(false);
        return result;
    }
    return PegThing::Message(message);
}

PegTitle::PegTitle(const PegRect &rect, const TCHAR *text)
    : PegThing(rect, 0, FF_NONE), text_(text ? text : u"") {
    Type(TYPE_TITLE);
    AddStatus(PSF_NONCLIENT | PSF_SIZEABLE);
    RemoveStatus(PSF_ACCEPTS_FOCUS);
}

void PegTitle::SetCloseButton(bool enabled) {
    closeEnabled_ = enabled;
}

void PegTitle::Draw() {
    BeginDraw();
    CPPEG::DrawTitlePattern(*this, mReal);
    SIGNED y = mReal.wTop + (CPPEG::TitleHeight - TextHeight(text_, &StockFont3)) / 2 + 1;
    PegRect saved = mClip;
    if (closeEnabled_ && mClip.wRight > mReal.wRight - 25) {
        mClip.wRight = mReal.wRight - 25;
    }
    CPPEG::DrawShadowText(*this, {SIGNED(mReal.wLeft + 13), y}, text_, &StockFont3, WHITE, true,
                          BLACK);
    mClip = saved;
    if (closeEnabled_) {
        Bitmap({SIGNED(mReal.wRight - 27), SIGNED(mReal.wTop + 4)},
               &closeImages[closePressed_ ? 1 : 0]);
    }
    EndDraw();
}

SIGNED PegTitle::Message(const PegMessage &message) {
    PegRect closeRect = {SIGNED(mReal.wRight - 27), SIGNED(mReal.wTop + 4),
                         SIGNED(mReal.wRight - 4), SIGNED(mReal.wTop + 27)};
    if (message.wType == PM_LBUTTONDOWN && Parent()) {
        if (closeEnabled_ && closeRect.Contains(message.Point)) {
            CapturePointer();
            closePressed_ = true;
            Redraw(*this);
        } else {
            PegMessage move(Parent(), PM_BEGIN_MOVE);
            move.Point = message.Point;
            move.iData = PMM_MOVEALL;
            Parent()->Message(move);
        }
        return 0;
    }
    if (message.wType == PM_POINTER_MOVE && StatusIs(PSF_OWNS_POINTER)) {
        bool pressed = closeRect.Contains(message.Point);
        if (pressed != closePressed_) {
            closePressed_ = pressed;
            Redraw(*this);
        }
        return 0;
    }
    if (message.wType == PM_LBUTTONUP && StatusIs(PSF_OWNS_POINTER)) {
        ReleasePointer();
        closePressed_ = false;
        Redraw(*this);
        if (closeRect.Contains(message.Point) && Parent()) {
            PegMessage close(Parent(), PM_CLOSE);
            MessageQueue()->Push(close);
        }
        return 0;
    }
    if (message.wType == PM_HIDE && StatusIs(PSF_OWNS_POINTER)) {
        ReleasePointer();
        closePressed_ = false;
    }
    return PegThing::Message(message);
}

PegStatusBar::PegStatusBar(const PegRect &rect, const TCHAR *text)
    : PegThing(rect, 0, FF_NONE), text_(text) {
    Type(TYPE_STATUS_BAR);
    AddStatus(PSF_NONCLIENT);
    RemoveStatus(PSF_ACCEPTS_FOCUS | PSF_SELECTABLE);
}

void PegStatusBar::SetText(const TCHAR *text) {
    text_ = text;
    if (StatusIs(PSF_VISIBLE)) {
        Invalidate(mReal);
        Draw();
    }
}

void CPMainFrame::SetStatusText(const TCHAR *text) {
    if (status_) {
        status_->SetText(text);
    }
}

void PegStatusBar::Draw() {
    BeginDraw();
    CPPEG::DrawStatusPattern(*this, mReal);
    PegColor ink(0x5acb, 0, CF_NONE);
    DrawText({SIGNED(mReal.wLeft + 5),
              SIGNED(mReal.wTop + (mReal.Height() - TextHeight(text_, &StockFont3)) / 2)},
             text_, ink, &StockFont3);
    EndDraw();
}

CPWindow::CPWindow(const PegRect &rect, WORD style) : PegWindow(rect, style) {
}

CPMainFrame *CPWindow::GetMainFrame() {
    for (PegThing *p = Parent(); p; p = p->Parent()) {
        if (p->Type() == CPMainFrame::TypeId) {
            return static_cast<CPMainFrame *>(p);
        }
    }
    return nullptr;
}

SIGNED CPWindow::Message(const PegMessage &message) {
    switch (message.wType) {
    case PM_LBUTTONDOWN:
        OnLButtonDown(message.Point);
        break;
    case PM_LBUTTONUP:
        OnLButtonUp(message.Point);
        break;
    case PM_POINTER_MOVE:
        OnPointerMove(message.Point);
        break;
    default:
        break;
    }
    return PegWindow::Message(message);
}

CPModuleWindow::CPModuleWindow(const PegRect &rect) : CPWindow(rect, FF_THIN) {
    AddStatus(PSF_NONCLIENT);
}

void CPModuleWindow::DrawFrame(BOOL fill) {
    if (fill) {
        Rectangle(mReal, PegColor(0x8410, GetColor(PCI_NORMAL), CF_FILL), 1);
    }
}

SIGNED CPModuleWindow::Message(const PegMessage &message) {
    if (message.wType == PM_CURRENT) {
        if (auto *frame = GetMainFrame()) {
            frame->SelectPane(this);
        }
    }
    if (message.wType == PM_CURRENT && !StatusIs(PSF_CURRENT)) {
        OnGetFocus();
    }
    if (message.wType == PM_NONCURRENT && StatusIs(PSF_CURRENT)) {
        OnLoseFocus();
    }
    if (Click(message)) {
        if (auto *frame = GetMainFrame()) {
            PegMessage command(frame, message.wType);
            command.iData = message.iData;
            command.pSource = message.pSource;
            MessageQueue()->Push(command);
            return 0;
        }
    }
    return CPWindow::Message(message);
}

CPMainFrame::CPMainFrame(const PegRect &rect, const TCHAR *title,
                         const PegMenuDescription *menu, const TCHAR *status, bool dialogChrome)
    : PegDecoratedWindow(rect, title ? FF_THICK : FF_NONE), dialogChrome_(dialogChrome) {
    Type(TypeId);
    if (title) {
        title_ = new PegTitle(rect, title);
        Add(title_, FALSE);
    }
    if (menu) {
        PegRect bar = mClient;
        bar.wBottom = bar.wTop + CPPEG::MenuHeight - 1;
        menu_ = new PegMenuBar(bar, menu, !title && !dialogChrome);
        Add(menu_, FALSE);
    }
    if (status) {
        status_ = new PegStatusBar(rect, status);
        Add(status_, FALSE);
    }
    LayoutChrome();
}

void CPMainFrame::SetCloseButton(bool enabled) {
    if (title_) {
        title_->SetCloseButton(enabled);
    }
}

void CPMainFrame::InitClient() {
    PegDecoratedWindow::InitClient();
    if (!title_ && menu_) {
        mClient = FullAppRectangle(mReal);
        return;
    }
    if (title_) {
        mClient.wTop += CPPEG::TitleHeight;
    }
    if (menu_) {
        mClient.wTop += CPPEG::MenuHeight;
    }
    if (status_) {
        mClient.wBottom -= CPPEG::StatusHeight;
    }
}

void CPMainFrame::LayoutChrome() {
    PegDecoratedWindow::InitClient();
    PegRect inner = mClient;
    if (title_) {
        PegRect titleRect = dialogChrome_ ? mReal : inner;
        titleRect.wBottom = titleRect.wTop + CPPEG::TitleHeight - 1;
        title_->Resize(titleRect);
    }
    if (menu_) {
        SIGNED top = inner.wTop + (title_ ? CPPEG::TitleHeight : 0);
        SIGNED height = title_ ? CPPEG::MenuHeight : 28;
        menu_->Resize({inner.wLeft, top, inner.wRight, SIGNED(top + height - 1)});
    }
    if (toolbar_) {
        toolbar_->Resize(
            {inner.wLeft, SIGNED(inner.wTop + 28), inner.wRight, SIGNED(inner.wTop + 63)});
    }
    if (status_) {
        SIGNED height = title_ ? CPPEG::StatusHeight : 28;
        status_->Resize(
            {inner.wLeft, SIGNED(inner.wBottom - height + 1), inner.wRight, inner.wBottom});
    }
    InitClient();
    if (top_ && bottom_) {
        LayoutPanes();
    } else if (module_) {
        module_->Resize(mClient);
    }
    if (StatusIs(PSF_VISIBLE)) {
        UpdateChildClipping();
    }
}

void CPMainFrame::Resize(PegRect rect) {
    const SIGNED minHeight = 2 * PEG_FRAME_WIDTH + CPPEG::TitleHeight +
                             (menu_ ? CPPEG::MenuHeight : 0) +
                             (status_ ? CPPEG::StatusHeight : 0) + 16;
    if (rect.Width() < 80) {
        rect.wRight = rect.wLeft + 79;
    }
    if (rect.Height() < minHeight) {
        rect.wBottom = rect.wTop + minHeight - 1;
    }
    bool sizeChanged = rect.Width() != mReal.Width() || rect.Height() != mReal.Height();
    if (sizeChanged && menu_) {
        menu_->CloseMenu(false);
    }
    PegDecoratedWindow::Resize(rect);
    if (sizeChanged) {
        LayoutChrome();
    }
}

void CPMainFrame::SetFullScreen(bool enabled) {
    if (dialogChrome_ || enabled == fullScreen_ || !Parent()) {
        return;
    }
    if (enabled) {
        restoreRect_ = mReal;
        fullScreen_ = true;
        Resize(FullAppRectangle(Presentation()->mClient));
    } else {
        fullScreen_ = false;
        Resize(restoreRect_);
    }
    Presentation()->Invalidate(Presentation()->mReal);
    Presentation()->Draw();
}

bool CPMainFrame::IsFullScreen() const {
    return fullScreen_;
}

void CPMainFrame::AttachPanes(CPModuleWindow *top, CPModuleWindow *bottom, bool show) {
    if (!top || !bottom || top_ || bottom_) {
        return;
    }
    if ((top->Parent() && top->Parent() != this) || bottom->Parent()) {
        return;
    }
    top_ = active_ = top;
    bottom_ = bottom;
    split_ = show;
    if (!top_->Parent()) {
        Add(top_, FALSE);
    }
    LayoutPanes();
}

void CPMainFrame::AttachSecondWindow(CPModuleWindow *bottom) {
    if (module_ && !top_) {
        AttachPanes(module_, bottom, true);
    }
}

void CPMainFrame::DetachSecondWindow() {
    if (!top_ || !bottom_) {
        return;
    }
    CPModuleWindow *primary = module_ ? module_ : top_;
    if (primary != top_ && primary != bottom_) {
        primary = top_;
    }
    CPModuleWindow *other = OtherWindow(primary);
    if (other && other->Parent()) {
        Remove(other, FALSE);
    }
    if (!primary->Parent()) {
        Add(primary, FALSE);
    }
    top_ = bottom_ = active_ = nullptr;
    split_ = false;
    module_ = primary;
    primary->Resize(FullAppRectangle(mReal));
    Redraw(*this);
}

CPModuleWindow *CPMainFrame::OtherWindow(CPModuleWindow *pane) const {
    return pane == top_ ? bottom_ : pane == bottom_ ? top_ : nullptr;
}

void CPMainFrame::LayoutPanes() {
    if (!top_ || !bottom_) {
        return;
    }
    PegRect full = FullAppRectangle(mReal);
    if (split_) {
        SIGNED half = (mReal.Height() - 107) / 2;
        top_->Resize({full.wLeft, full.wTop, full.wRight, SIGNED(mReal.wTop + 69 + half)});
        bottom_->Resize({full.wLeft, SIGNED(mReal.wTop + 75 + half), full.wRight,
                         SIGNED(mReal.wTop + 75 + half * 2)});
        if (!top_->Parent()) {
            Add(top_, FALSE);
        }
        if (!bottom_->Parent()) {
            Add(bottom_, FALSE);
        }
    } else {
        auto *other = OtherWindow(active_);
        if (other && other->Parent()) {
            Remove(other, FALSE);
        }
        active_->Resize(full);
        if (!active_->Parent()) {
            Add(active_, FALSE);
        }
    }
    if (StatusIs(PSF_VISIBLE)) {
        UpdateChildClipping();
        Redraw(*this);
    }
}

void CPMainFrame::SelectPane(CPModuleWindow *pane) {
    if (pane && pane->Parent() == this && (pane == top_ || pane == bottom_) &&
        pane != active_) {
        active_ = pane;
        Redraw(*this);
    }
}

bool CPMainFrame::ShowSecondWindow() {
    if (!top_ || !bottom_ || split_) {
        return false;
    }
    split_ = true;
    LayoutPanes();
    trace("PEG split restored\n");
    return true;
}

bool CPMainFrame::HideSecondWindow() {
    if (!top_ || !bottom_ || !split_) {
        return false;
    }
    split_ = false;
    LayoutPanes();
    trace("PEG split expanded\n");
    return true;
}

void CPMainFrame::ToggleSecondWindow() {
    if (split_) {
        HideSecondWindow();
    } else {
        ShowSecondWindow();
    }
}

void CPMainFrame::SwapWindows() {
    if (!top_ || !bottom_) {
        return;
    }
    auto *old = top_;
    top_ = bottom_;
    bottom_ = old;
    if (!split_) {
        active_ = OtherWindow(active_);
    }
    LayoutPanes();
    trace("PEG split swapped\n");
}

void CPMainFrame::Draw() {
    BeginDraw();
    PegDecoratedWindow::Draw();
    if (split_ && active_ && active_->Parent() == this) {
        PegRect r = active_->mReal;
        r.wLeft -= 3;
        r.wTop -= 3;
        r.wRight += 3;
        r.wBottom += 3;
        Rectangle(r, PegColor(0x45bc, 0, CF_NONE), 3);
    }
    EndDraw();
}

bool CPMainFrame::ClipboardCommand(WORD command) {
    PegThing *focus = Presentation()->GetCurrentThing();
    if (!focus) {
        return false;
    }
    PegThing *owner = focus;
    while (owner && owner != this) {
        owner = owner->Parent();
    }
    if (owner != this) {
        return false;
    }
    WORD type = command == CPPEG::SystemCut     ? PM_CUT
                : command == CPPEG::SystemCopy  ? PM_COPY
                : command == CPPEG::SystemPaste ? PM_PASTE
                                                : command;
    PegMessage m(focus, type);
    focus->Message(m);
    return true;
}

SIGNED CPMainFrame::Message(const PegMessage &message) {
    WORD command = Click(message) ? message.iData : message.wType;
    if (IsApplication()) {
        if (command == CPPEG::SystemOption) {
            menu_->OpenSystemMenu();
            return 0;
        }
        if (command == CPPEG::SystemClose) {
            menu_->CloseMenu(false);
            trace("PEG system close\n");
            PegMessage close(this, PM_CLOSE);
            MessageQueue()->Push(close);
            return 0;
        }
        if (command == CPPEG::SystemKeyboard) {
            HandleAuxHardwareKey(0xb3, 1) || HandleEditorHardwareKey(0xb3, 1);
            return 0;
        }
        if (command == CPPEG::SystemSettings) {
            OpenSettings(Presentation());
            return 0;
        }
        if (command >= CPPEG::SystemCut && command <= CPPEG::SystemSelectAll) {
            ClipboardCommand(command);
            return 0;
        }
    }
    // Stock HM_SYS_ZOOM=42, HM_SYS_SWAP=43. The upstream PEG 1.0 PM_*
    // namespace overlaps these values; the native bridge uses the 0x328/338
    // alternate command messages instead.
    if (top_ && bottom_ &&
        (message.wType == ResizeCommand || message.wType == SwapCommand ||
         (Click(message) &&
          (message.iData == ResizeCommand || message.iData == SwapCommand)))) {
        WORD command = Click(message) ? message.iData : message.wType;
        if (command == ResizeCommand) {
            ToggleSecondWindow();
        } else {
            SwapWindows();
        }
        return 0;
    }
    if (message.wType == PM_MAXIMIZE || message.wType == PM_RESTORE) {
        SetFullScreen(message.wType == PM_MAXIMIZE);
        return 0;
    }
    if (fullScreen_ && message.wType == PM_BEGIN_MOVE) {
        return 0;
    }
    if (message.wType == PM_CLOSE) {
        // Desktop owns its persistent task/editor windows even when hidden.
        if (Parent()) {
            Parent()->Remove(this);
        }
        return 0;
    }
    if (Click(message) && OnCommand(message.iData)) {
        return 0;
    }
    return PegDecoratedWindow::Message(message);
}

PegRect CPMainFrame::FullAppRectangle(const PegRect &screen) {
    return {SIGNED(screen.wLeft + 3), SIGNED(screen.wTop + 69), SIGNED(screen.wRight - 3),
            SIGNED(screen.wBottom - 32)};
}

bool CPMainFrame::OnCommand(WORD) {
    return false;
}

bool CPMainFrame::AttachModule(CPModuleWindow *module) {
    if (!module || module_ || module->Parent()) {
        return false;
    }
    module_ = module;
    module_->Resize(mClient);
    Add(module_, FALSE);
    Redraw(*this);
    return true;
}

bool CPMainFrame::AttachToolBar(PegThing *toolbar) {
    if (!toolbar || toolbar_ || toolbar->Parent() || title_) {
        return false;
    }
    toolbar_ = toolbar;
    Add(toolbar_, FALSE);
    LayoutChrome();
    return true;
}

PegThing *CPMainFrame::Remove(PegThing *who, BOOL draw) {
    if (who == toolbar_) {
        toolbar_ = nullptr;
    }
    if (who == module_ && !top_) {
        module_ = nullptr;
    }
    return PegDecoratedWindow::Remove(who, draw);
}
