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

CPScrollBar::CPScrollBar(const PegRect &rect, WORD id, unsigned total, unsigned page,
                         bool horizontal)
    : PegThing(rect, id, AF_ENABLED), total_(total), page_(page), horizontal_(horizontal) {
    Type(horizontal ? TYPE_HSCROLL : TYPE_VSCROLL);
    SetSignals(SIGMASK(PSF_CLICKED));
    RemoveStatus(PSF_ACCEPTS_FOCUS | PSF_TAB_STOP);
}
SIGNED CPScrollBar::Along(const PegPoint &p) const {
    return horizontal_ ? p.x : p.y;
}
SIGNED CPScrollBar::Start() const {
    return horizontal_ ? mReal.wLeft : mReal.wTop;
}
SIGNED CPScrollBar::End() const {
    return horizontal_ ? mReal.wRight : mReal.wBottom;
}
PegRect CPScrollBar::AxisRect(SIGNED start, SIGNED end) const {
    if (horizontal_) {
        return {start, mReal.wTop, end, mReal.wBottom};
    }
    return {mReal.wLeft, start, mReal.wRight, end};
}
void CPScrollBar::SetRange(unsigned total, unsigned page, unsigned value) {
    total_ = total;
    page_ = page;
    unsigned max = total > page ? total - page : 0;
    value_ = value > max ? max : value;
    Repaint(*this);
}
PegRect CPScrollBar::Thumb() const {
    SIGNED top = Start() + 25, bottom = End() - 25;
    SIGNED length = bottom - top + 1;
    unsigned slots = total_ > page_ ? total_ - page_ : 0;
    if (!slots || length < 14) {
        return AxisRect(top, bottom);
    }
    SIGNED height = 0;
    while ((unsigned)(height + 1) * total_ <= (unsigned)length * page_) {
        ++height;
    }
    SIGNED min = length < 50 ? 14 : 24;
    if (height < min) height = min;
    SIGNED shift = 0;
    while ((unsigned)(shift + 1) * slots <= (unsigned)(length - height) * value_) {
        ++shift;
    }
    return AxisRect(top + shift, top + shift + height - 1);
}
// ROM descriptors 0x8c1a740c/741c, four arrow masks at 0x8c1a73cc.
void CPScrollBar::DrawArrow(bool end, bool pressed) {
    static constexpr UCHAR glyphs[4][8] = {
        {0x18,0x18,0x3c,0x3c,0x7e,0x7e,0xff,0xff},
        {0xff,0xff,0x7e,0x7e,0x3c,0x3c,0x18,0x18},
        {0x03,0x0f,0x3f,0xff,0xff,0x3f,0x0f,0x03},
        {0xc0,0xf0,0xfc,0xff,0xff,0xfc,0xf0,0xc0}
    };
    PegRect r = end ? AxisRect(End() - 24, End()) : AxisRect(Start(), Start() + 24);
    SIGNED x = r.wLeft, y = r.wTop;
    COLORVAL edge = pressed ? 0xad55 : 0xd69a;
    COLORVAL face = pressed ? 0x5acb : 0xad55;
    // The bitmap's transparent border reveals the white track.
    for (SIGNED dy = 1; dy < 23; ++dy) {
        if (dy == 1 || dy == 22) {
            Line(x+3, y+dy, x+20, y+dy, PegColor(face,0,CF_NONE));
            Line(x+2,y+dy,x+2,y+dy,PegColor(edge,0,CF_NONE));
            Line(x+21,y+dy,x+21,y+dy,PegColor(edge,0,CF_NONE));
        } else if (dy == 2 || dy == 21) {
            Line(x+2,y+dy,x+21,y+dy,PegColor(face,0,CF_NONE));
        } else {
            Line(x+1,y+dy,x+22,y+dy,PegColor(face,0,CF_NONE));
        }
    }
    unsigned which = horizontal_ ? (end ? 3 : 2) : (end ? 1 : 0);
    for (SIGNED dy=0;dy<8;++dy) {
        for (SIGNED dx=0;dx<8;++dx) {
            if (glyphs[which][dy] & (0x80 >> dx)) {
                Line(x+8+dx,y+8+dy,x+8+dx,y+8+dy,PegColor(WHITE,0,CF_NONE));
            }
        }
    }
}
void CPScrollBar::Draw() {
    BeginDraw();
    Rectangle(mReal, PegColor(WHITE,WHITE,CF_FILL), 0);
    DrawArrow(false, arrow_ == -1);
    DrawArrow(true, arrow_ == 1);
    PegRect t = Thumb();
    if (horizontal_) --t.wBottom; else --t.wRight;
    if (t.Width() > 2 && t.Height() > 2) {
        Rectangle(t, PegColor(0xad55,0xad55,CF_FILL), 1);
        auto pixel = [&](SIGNED x,SIGNED y,COLORVAL c) {
            Line(x,y,x,y,PegColor(c,0,CF_NONE));
        };
        for (unsigned i=0;i<4;++i) {
            SIGNED x = i & 1 ? t.wRight : t.wLeft;
            SIGNED y = i & 2 ? t.wBottom : t.wTop;
            pixel(x,y,WHITE);
            pixel(x + (i & 1 ? -1 : 1), y, 0xd69a);
            pixel(x, y + (i & 2 ? -1 : 1), 0xd69a);
        }
    }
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
        SIGNED point = Along(m.Point);
        if (point < Start() + 25 || point > End() - 25) {
            arrow_ = point < Start() + 25 ? -1 : 1;
            CapturePointer();
            Change(arrow_ < 0 ? (value_ ? value_-1 : 0) : value_+1);
            Repaint(*this);
            SetTimer(9, 3, 1);
        } else if (thumb.Contains(m.Point)) {
            dragging_ = true;
            offset_ = point - (horizontal_ ? thumb.wLeft : thumb.wTop);
            CapturePointer();
        } else if (point < (horizontal_ ? thumb.wLeft : thumb.wTop)) {
            Change(value_ > page_ ? value_-page_ : 0);
        } else {
            Change(value_ + page_);
        }
        return 0;
    }
    if (m.wType == PM_TIMER && m.iData == 9 && arrow_) {
        Change(arrow_ < 0 ? (value_ ? value_-1 : 0) : value_+1);
        return 0;
    }
    if (m.wType == PM_POINTER_MOVE && dragging_) {
        auto thumb = Thumb();
        SIGNED travel = End()-Start()+1-50-(horizontal_ ? thumb.Width() : thumb.Height());
        SIGNED position = Along(m.Point)-offset_-Start()-25;
        unsigned max = total_ > page_ ? total_-page_ : 0;
        if (position < 0) position=0;
        if (position > travel) position=travel;
        unsigned value=0;
        if (travel > 0) {
            while (value < max && (value+1)*unsigned(travel) <= unsigned(position)*max) ++value;
        }
        Change(value);
        return 0;
    }
    if ((m.wType == PM_LBUTTONUP || m.wType == PM_HIDE) && (dragging_ || arrow_)) {
        dragging_=false;
        arrow_=0;
        KillTimer(9);
        if (StatusIs(PSF_OWNS_POINTER)) ReleasePointer();
        if (m.wType == PM_LBUTTONUP) {
            Repaint(*this);
            return 0;
        }
    }
    return PegThing::Message(m);
}
