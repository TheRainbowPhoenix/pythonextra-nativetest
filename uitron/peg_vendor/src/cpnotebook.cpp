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

// Manager PegNotebook::DrawBk (442079): r.wRight+1 is the shared edge.
void CPPEG::DrawNotebookTab(PegThing &thing, const PegRect &r, bool active) {
    const SIGNED l = r.wLeft, t = r.wTop, rr = r.wRight, b = r.wBottom;
    const COLORVAL shade = active ? 0xffdf : 0xf79e;
    auto h = [&](SIGNED x1, SIGNED x2, SIGNED y, COLORVAL c) {
        thing.Line(x1, y, x2, y, PegColor(c, 0, CF_NONE));
    };
    auto v = [&](SIGNED x, SIGNED y1, SIGNED y2, COLORVAL c) {
        thing.Line(x, y1, x, y2, PegColor(c, 0, CF_NONE));
    };
    auto dot = [&](SIGNED x, SIGNED y, COLORVAL c) { h(x, x, y, c); };
    if (b - t < 10) {
        return;
    }
    h(l + 5, rr - 4, t, 0x8410);
    h(l + 3, rr - 2, t + 1, 0xdedb);
    h(l + 2, rr - 1, t + 2, 0xffdf);
    h(l + 1, rr, t + 3, WHITE);
    h(l, rr + 1, t + 4, 0xef7d);
    h(l, rr + 1, t + 5, 0xef7d);
    h(l, rr + 1, t + 6, 0xf7be);
    h(l, rr + 1, t + 7, shade);
    thing.Rectangle({l, SIGNED(t + 8), SIGNED(rr + 1), SIGNED(b - 2)},
                    PegColor(active ? WHITE : 0xf7be, active ? WHITE : 0xf7be, CF_FILL), 0);
    v(l, t + 5, b, 0x8410);
    v(l + 1, t + 6, b, 0xef5d);
    v(l + 2, t + 6, b, 0xf7be);
    v(l + 3, t + 6, b - 2, 0xffdf);
    v(rr - 1, t + 6, b, shade);
    v(rr, t + 6, b, 0xf7be);
    v(rr + 1, t + 5, b, 0x8410);
    if (!active) {
        h(l + 4, rr, b - 2, 0xef7d);
        h(l + 3, rr, b - 1, 0xef7d);
        h(l + 3, rr, b, 0xef5d);
        v(l + 1, t + 5, b, 0xdefb);
        v(l + 2, t + 3, b, 0xdefb);
        v(l + 3, t + 6, b - 2, 0xf7be);
        v(l + 4, t + 6, b - 4, 0xf79e);
    } else {
        h(l + 1, rr, b, WHITE);
        h(l + 1, rr, b + 1, WHITE);
    }
    dot(l + 1, t + 3, 0x8410);
    dot(l + 1, t + 4, 0x8410);
    dot(l + 2, t + 2, 0x8410);
    dot(l + 3, t + 1, 0x8410);
    dot(l + 4, t + 1, 0x8410);
    dot(l + 3, t + 2, 0xef7d);
    dot(rr, t + 3, 0x8410);
    dot(rr, t + 4, 0x8410);
    dot(rr - 1, t + 2, 0x8410);
    dot(rr - 2, t + 1, 0x8410);
    dot(rr - 3, t + 1, 0x8410);
    dot(rr - 2, t + 2, 0xef7d);
    dot(rr - 1, t + 3, 0xef7d);
}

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
    return {x, mReal.wTop, SIGNED(x + width - 2), SIGNED(mReal.wTop + 29)};
}

void PegResizableNotebook::DrawTab(unsigned index) {
    PegRect r = TabRect(index);
    bool active = index == selected_;
    CPPEG::DrawNotebookTab(*this, r, active);
    if (labels_[index]) {
        SIGNED x = r.wLeft + (r.Width() - TextWidth(labels_[index], &StockFont3)) / 2;
        if (x < r.wLeft + 3) {
            x = r.wLeft + 3;
        }
        SIGNED y = r.wTop + (r.Height() - TextHeight(labels_[index], &StockFont3)) / 2;
        CPPEG::DrawShadowText(*this, {x, SIGNED(y + 1)}, labels_[index], &StockFont3, 0x5acb,
                              false);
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
