#include <gui/peg/cpcontrols.hpp>

extern "C" void trace(const char *);

namespace {
void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}
} // namespace

CPSplitFrame::CPSplitFrame(const PegRect &rect, const PegMenuDescription *menu,
                           const TCHAR *status)
    : CPMainFrame(rect, nullptr, menu, status) {
}

void CPSplitFrame::AttachPanes(CPModuleWindow *top, CPModuleWindow *bottom) {
    if (!top || !bottom || top_ || bottom_) {
        return;
    }
    top_ = active_ = top;
    bottom_ = bottom;
    top_->AddStatus(PSF_NONCLIENT);
    bottom_->AddStatus(PSF_NONCLIENT);
    Add(top_, FALSE);
    Add(bottom_, FALSE);
    LayoutPanes();
}

void CPSplitFrame::LayoutPanes() {
    if (!top_ || !bottom_) {
        return;
    }
    PegRect full = FullAppRectangle(mReal);
    if (!split_) {
        auto *other = active_ == top_ ? bottom_ : top_;
        if (other->Parent()) {
            Remove(other, FALSE);
        }
        active_->Resize(full);
        if (!active_->Parent()) {
            Add(active_, FALSE);
        }
    } else {
        SIGNED half = (mReal.Height() - 107) / 2;
        PegRect upper = {full.wLeft, full.wTop, full.wRight, SIGNED(mReal.wTop + 69 + half)};
        PegRect lower = {full.wLeft, SIGNED(mReal.wTop + 75 + half), full.wRight,
                         SIGNED(mReal.wTop + 75 + half * 2)};
        top_->Resize(upper);
        bottom_->Resize(lower);
        if (!top_->Parent()) {
            Add(top_, FALSE);
        }
        if (!bottom_->Parent()) {
            Add(bottom_, FALSE);
        }
    }
    UpdateChildClipping();
    Repaint(*this);
}

void CPSplitFrame::SelectPane(CPModuleWindow *pane) {
    if (pane && pane->Parent() == this && (pane == top_ || pane == bottom_)) {
        active_ = pane;
    }
}

void CPSplitFrame::ToggleSecondWindow() {
    if (!top_ || !bottom_) {
        return;
    }
    split_ = !split_;
    LayoutPanes();
    trace(split_ ? "PEG split restored\n" : "PEG split expanded\n");
}

void CPSplitFrame::SwapWindows() {
    if (!top_ || !bottom_) {
        return;
    }
    auto *old = top_;
    top_ = bottom_;
    bottom_ = old;
    if (!split_) {
        active_ = active_ == top_ ? bottom_ : top_;
    }
    LayoutPanes();
    trace("PEG split swapped\n");
}

SIGNED CPSplitFrame::Message(const PegMessage &m) {
    if (m.wType == PM_SIZE) {
        CPMainFrame::Message(m);
        LayoutPanes();
        return 0;
    }
    return CPMainFrame::Message(m);
}

bool CPSplitFrame::OnCommand(WORD id) {
    if (id == ResizeCommand) {
        ToggleSecondWindow();
        return true;
    }
    if (id == SwapCommand) {
        SwapWindows();
        return true;
    }
    return CPMainFrame::OnCommand(id);
}

CPScrollBar::CPScrollBar(const PegRect &rect, WORD id, unsigned total, unsigned page)
    : PegThing(rect, id, AF_ENABLED), total_(total), page_(page) {
    SetSignals(SIGMASK(PSF_CLICKED));
    RemoveStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
}

void CPScrollBar::SetRange(unsigned total, unsigned page, unsigned value) {
    total_ = total;
    page_ = page;
    unsigned max = total > page ? total - page : 0;
    value_ = value > max ? max : value;
    Repaint(*this);
}

PegRect CPScrollBar::Thumb() const {
    SIGNED top = mReal.wTop + 18, bottom = mReal.wBottom - 18;
    SIGNED length = bottom - top + 1;
    unsigned slots = total_ > page_ ? total_ - page_ : 0;
    if (!slots || length < 20) {
        return {mReal.wLeft + 1, top, mReal.wRight - 1, bottom};
    }
    // Avoid a variable divide on the freestanding SH compiler.
    SIGNED height = 0;
    while ((unsigned)(height + 1) * total_ <= (unsigned)length * page_) {
        ++height;
    }
    if (height < 16) {
        height = 16;
    }
    SIGNED shift = 0;
    while ((unsigned)(shift + 1) * slots <= (unsigned)(length - height) * value_) {
        ++shift;
    }
    return {mReal.wLeft + 1, SIGNED(top + shift), mReal.wRight - 1,
            SIGNED(top + shift + height - 1)};
}

void CPScrollBar::Draw() {
    BeginDraw();
    Rectangle(mReal, PegColor(0x8410, 0xef7d, CF_FILL), 1);
    PegRect up = {mReal.wLeft, mReal.wTop, mReal.wRight, SIGNED(mReal.wTop + 17)};
    PegRect down = {mReal.wLeft, SIGNED(mReal.wBottom - 17), mReal.wRight, mReal.wBottom};
    CPPEG::DrawButtonPattern(*this, up, false);
    CPPEG::DrawButtonPattern(*this, down, false);
    SIGNED center = (mReal.wLeft + mReal.wRight) / 2;
    for (SIGNED i = 0; i < 5; ++i) {
        Line(center - i, up.wTop + 6 + i, center + i, up.wTop + 6 + i,
             PegColor(0x5acb, 0, CF_NONE));
        Line(center - i, down.wTop + 10 - i, center + i, down.wTop + 10 - i,
             PegColor(0x5acb, 0, CF_NONE));
    }
    CPPEG::DrawButtonPattern(*this, Thumb(), dragging_);
    EndDraw();
}

void CPScrollBar::Change(unsigned value) {
    unsigned max = total_ > page_ ? total_ - page_ : 0;
    value = value > max ? max : value;
    if (value != value_) {
        value_ = value;
        Repaint(*this);
        CheckSendSignal(PSF_CLICKED);
        trace("PEG scroll changed\n");
    }
}

SIGNED CPScrollBar::Message(const PegMessage &m) {
    if (m.wType == PM_LBUTTONDOWN) {
        auto thumb = Thumb();
        if (m.Point.y < mReal.wTop + 18) {
            Change(value_ ? value_ - 1 : 0);
        } else if (m.Point.y > mReal.wBottom - 18) {
            Change(value_ + 1);
        } else if (thumb.Contains(m.Point)) {
            dragging_ = true;
            offset_ = m.Point.y - thumb.wTop;
            CapturePointer();
        } else if (m.Point.y < thumb.wTop) {
            Change(value_ > page_ ? value_ - page_ : 0);
        } else {
            Change(value_ + page_);
        }
        return 0;
    }
    if (m.wType == PM_POINTER_MOVE && dragging_) {
        auto thumb = Thumb();
        SIGNED travel = mReal.Height() - 36 - thumb.Height();
        SIGNED position = m.Point.y - offset_ - mReal.wTop - 18;
        unsigned max = total_ > page_ ? total_ - page_ : 0;
        if (position < 0) {
            position = 0;
        }
        if (position > travel) {
            position = travel;
        }
        unsigned value = 0;
        if (travel > 0) {
            while (value < max && (value + 1) * unsigned(travel) <= unsigned(position) * max) {
                ++value;
            }
        }
        Change(value);
        return 0;
    }
    if ((m.wType == PM_LBUTTONUP || m.wType == PM_HIDE) && dragging_) {
        dragging_ = false;
        ReleasePointer();
        if (m.wType == PM_LBUTTONUP) {
            Repaint(*this);
            return 0;
        }
    }
    return PegThing::Message(m);
}
