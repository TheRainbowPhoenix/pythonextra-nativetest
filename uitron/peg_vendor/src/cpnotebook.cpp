#include <gui/peg/cpcontrols.hpp>
extern PegFont StockFont3;
extern "C" void trace(const char *);

namespace {
void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}
} // namespace

PegResizableNotebook::PegResizableNotebook(const PegRect &rect, WORD id, unsigned count)
    : PegWindow(rect, FF_NONE), count_(count > MaxTabs ? MaxTabs
                                       : count         ? count
                                                       : 1) {
    Id(id);
    Type(TYPE_NOTEBOOK);
    SetColor(PCI_NORMAL, WHITE);
    AddStatus(PSF_SELECTABLE | PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
    RemoveStatus(PSF_SIZEABLE | PSF_MOVEABLE);
    SetSignals(SIGMASK(PSF_CLICKED));
}

PegResizableNotebook::~PegResizableNotebook() {
    for (unsigned i = 0; i < count_; ++i) {
        if (pages_[i] && pages_[i]->Parent() != this) {
            delete pages_[i];
        }
    }
}

PegRect PegResizableNotebook::PageRectangle() const {
    return {SIGNED(mReal.wLeft + 3), SIGNED(mReal.wTop + 32), SIGNED(mReal.wRight - 3),
            SIGNED(mReal.wBottom - 3)};
}

void PegResizableNotebook::SetTabString(unsigned index, const TCHAR *text) {
    if (index < count_) {
        labels_[index] = text;
        Repaint(*this);
    }
}

void PegResizableNotebook::SetPageClient(unsigned index, PegThing *page) {
    if (index >= count_ || !page || pages_[index] || page->Parent()) {
        return;
    }
    pages_[index] = page;
    page->Resize(PageRectangle());
    if (index == selected_) {
        Add(page, FALSE);
    }
    Repaint(*this);
}

void PegResizableNotebook::SelectTab(unsigned index) {
    if (index >= count_ || index == selected_) {
        return;
    }
    if (pages_[selected_] && pages_[selected_]->Parent() == this) {
        Remove(pages_[selected_], FALSE);
    }
    selected_ = index;
    if (pages_[index]) {
        pages_[index]->Resize(PageRectangle());
        Add(pages_[index], FALSE);
    }
    Repaint(*this);
    CheckSendSignal(PSF_CLICKED);
    trace("PEG notebook tab changed\n");
}

void PegResizableNotebook::Resize(PegRect rect) {
    PegWindow::Resize(rect);
    for (unsigned i = 0; i < count_; ++i) {
        if (pages_[i]) {
            pages_[i]->Resize(PageRectangle());
        }
    }
}

PegRect PegResizableNotebook::TabRect(unsigned index) {
    SIGNED available = mReal.Width() - 4, width = 0;
    while ((width + 1) * SIGNED(count_) <= available) {
        ++width;
    }
    SIGNED x = mReal.wLeft + 2 + width * index;
    return {x, SIGNED(mReal.wTop + (index == selected_ ? 0 : 3)), SIGNED(x + width - 2),
            SIGNED(mReal.wTop + 29)};
}

void PegResizableNotebook::DrawTab(unsigned index) {
    PegRect r = TabRect(index);
    bool active = index == selected_;
    Rectangle({r.wLeft, r.wTop + 5, r.wRight, r.wBottom},
              PegColor(0x8410, active ? WHITE : 0xf7be, CF_FILL), 1);
    static constexpr COLORVAL rows[] = {0x8410, 0xdedb, 0xffdf, 0xffff, 0xef7d, 0xef7d, 0xf7be};
    static constexpr SIGNED inset[] = {5, 3, 2, 1, 0, 0, 0};
    for (SIGNED y = 0; y < 7; ++y) {
        Line(r.wLeft + inset[y], r.wTop + y, r.wRight - inset[y], r.wTop + y,
             PegColor(rows[y], 0, CF_NONE));
    }
    Line(r.wLeft + 1, r.wTop + 6, r.wLeft + 1, r.wBottom - 1, PegColor(0xef5d, 0, CF_NONE));
    Line(r.wRight - 1, r.wTop + 6, r.wRight - 1, r.wBottom - 1, PegColor(0xf7be, 0, CF_NONE));
    if (active) {
        Line(r.wLeft + 1, r.wBottom, r.wRight - 1, r.wBottom, PegColor(WHITE, 0, CF_NONE));
        Line(r.wLeft + 1, r.wBottom + 1, r.wRight - 1, r.wBottom + 1,
             PegColor(WHITE, 0, CF_NONE));
    }
    if (labels_[index]) {
        SIGNED x = r.wLeft + (r.Width() - TextWidth(labels_[index], &StockFont3)) / 2;
        if (x < r.wLeft + 3) {
            x = r.wLeft + 3;
        }
        SIGNED y = r.wTop + (r.Height() - TextHeight(labels_[index], &StockFont3)) / 2;
        CPPEG::DrawShadowText(*this, {x, y}, labels_[index], &StockFont3);
    }
}

void PegResizableNotebook::Draw() {
    BeginDraw();
    Rectangle(mReal, PegColor(WHITE, WHITE, CF_FILL), 0);
    Rectangle({mReal.wLeft, mReal.wTop + 29, mReal.wRight, mReal.wBottom},
              PegColor(0x8410, WHITE, CF_FILL), 1);
    for (unsigned i = 0; i < count_; ++i) {
        if (i != selected_) {
            DrawTab(i);
        }
    }
    DrawTab(selected_);
    DrawChildren();
    EndDraw();
}

SIGNED PegResizableNotebook::Message(const PegMessage &m) {
    if (m.wType == PM_LBUTTONDOWN && m.Point.y < mReal.wTop + 30) {
        for (unsigned i = 0; i < count_; ++i) {
            if (TabRect(i).Contains(m.Point)) {
                SelectTab(i);
                break;
            }
        }
        return 0;
    }
    if (m.wType == PM_KEY &&
        (m.iData == 0x92 || m.iData == 0x93 || m.iData == 608 || m.iData == 609)) {
        if ((m.iData == 0x92 || m.iData == 608) && selected_) {
            SelectTab(selected_ - 1);
        } else if ((m.iData == 0x93 || m.iData == 609) && selected_ + 1 < count_) {
            SelectTab(selected_ + 1);
        }
        return 0;
    }
    return PegWindow::Message(m);
}
