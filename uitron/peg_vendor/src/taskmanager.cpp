#include <gui/peg/cpcontrols.hpp>

extern PegFont StockFont3;
extern "C" void trace(const char *);
extern "C" void peg_task_snapshot_all(unsigned *, unsigned *, unsigned *);
extern "C" void peg_cpu_snapshot(unsigned *, unsigned *);
extern "C" unsigned peg_heap_used();

namespace {
constexpr WORD Close = 0x370, Refresh = 0x371, Scroll = 0x372, Sample = 0x373;
constexpr unsigned Slots = 48;
const PegMenuDescription file[] = {
    {u"Close", Close, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription view[] = {
    {u"Refresh", Refresh, AF_ENABLED, nullptr},
    {u"Resize", CPSplitFrame::ResizeCommand, AF_ENABLED, nullptr},
    {u"Swap", CPSplitFrame::SwapCommand, AF_ENABLED, nullptr},
    {nullptr, 0, 0, nullptr},
};
const PegMenuDescription menus[] = {
    {u"File", 0, AF_ENABLED, file},
    {u"View", 0, AF_ENABLED, view},
    {nullptr, 0, 0, nullptr},
};

void Repaint(PegThing &thing) {
    if (thing.StatusIs(PSF_VISIBLE)) {
        thing.Invalidate(thing.mReal);
        thing.Draw();
    }
}

void Number(TCHAR *buf, unsigned v) {
    unsigned divisor = 10000;
    bool seen = false;
    while (divisor) {
        unsigned digit = 0;
        while (v >= divisor && digit < 9) {
            v -= divisor;
            ++digit;
        }
        if (digit || seen || divisor == 1) {
            *buf++ = u'0' + digit;
            seen = true;
        }
        divisor = divisor == 10000  ? 1000
                  : divisor == 1000 ? 100
                  : divisor == 100  ? 10
                  : divisor == 10   ? 1
                                    : 0;
    }
    *buf = 0;
}

const TCHAR *TaskName(unsigned id, bool exists) {
    static const TCHAR *const names[] = {u"",      u"Manager", u"Dispatcher", u"Pen",
                                         u"KEYSC", u"Timer",   u"Standby",    u"",
                                         u"MMENU", u"ALERT",   u"RESET"};
    if (!exists) {
        return u"-";
    }
    return id < sizeof(names) / sizeof(names[0]) && names[id][0] ? names[id] : u"(unnamed)";
}

const TCHAR *State(unsigned value, bool exists) {
    if (!exists) {
        return u"Unused";
    }
    if (value & 0x800) {
        return u"Dormant";
    }
    if (value & 0x400) {
        return u"Suspended";
    }
    if (value & 0x200) {
        return u"Waiting";
    }
    if (value & 0x100) {
        return u"Ready";
    }
    return u"Running";
}

class TaskList : public CPModuleWindow {
  public:
    explicit TaskList(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
        scroll_ = new CPScrollBar({r.wRight - 26, r.wTop + 43, r.wRight - 2, r.wBottom - 2},
                                  Scroll, Slots, Page());
        Add(scroll_, FALSE);
        Update();
    }

    void Update() {
        peg_task_snapshot_all(states_, priorities_, exists_);
        Repaint(*this);
    }

    void Resize(PegRect r) override {
        CPModuleWindow::Resize(r);
        if (scroll_) {
            scroll_->Resize({r.wRight - 26, r.wTop + 43, r.wRight - 2, r.wBottom - 2});
            scroll_->SetRange(Slots, Page(), scroll_->Value());
        }
    }

    void Draw() override {
        BeginDraw();
        DrawFrame();
        const auto r = mReal;
        CPPEG::DrawStatusPattern(*this, {r.wLeft + 1, r.wTop + 1, r.wRight - 1, r.wTop + 22});
        CPPEG::DrawShadowText(*this, {r.wLeft + 7, r.wTop + 3}, u"Task table", &StockFont3);
        CPPEG::DrawMenuPattern(*this, {r.wLeft + 1, r.wTop + 23, r.wRight - 1, r.wTop + 41});
        CPPEG::DrawShadowText(*this, {r.wLeft + 8, r.wTop + 24}, u"ID", &StockFont3);
        CPPEG::DrawShadowText(*this, {r.wLeft + 38, r.wTop + 24}, u"Task name", &StockFont3);
        CPPEG::DrawShadowText(*this, {r.wLeft + 164, r.wTop + 24}, u"Pri", &StockFont3);
        CPPEG::DrawShadowText(*this, {r.wLeft + 198, r.wTop + 24}, u"State", &StockFont3);
        SIGNED y = r.wTop + 43;
        for (unsigned i = scroll_->Value(); i < Slots && y + 22 <= r.wBottom; ++i, y += 23) {
            if (i == selected_) {
                CPPEG::DrawSelectionPattern(*this, {r.wLeft + 2, y, r.wRight - 27, y + 22});
            } else if (i & 1) {
                Rectangle({r.wLeft + 2, y, r.wRight - 27, y + 22},
                          PegColor(0xf7be, 0xf7be, CF_FILL), 0);
            }
            TCHAR num[8];
            Number(num, i + 1);
            CPPEG::DrawShadowText(*this, {r.wLeft + 8, y + 3}, num, &StockFont3);
            CPPEG::DrawShadowText(*this, {r.wLeft + 38, y + 3}, TaskName(i + 1, exists_[i]),
                                  &StockFont3);
            Number(num, priorities_[i]);
            CPPEG::DrawShadowText(*this, {r.wLeft + 164, y + 3}, exists_[i] ? num : u"-",
                                  &StockFont3);
            CPPEG::DrawShadowText(*this, {r.wLeft + 198, y + 3}, State(states_[i], exists_[i]),
                                  &StockFont3);
        }
        DrawChildren();
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == SIGNAL(Scroll, PSF_CLICKED)) {
            Repaint(*this);
            return 0;
        }
        if (m.wType == PM_LBUTTONDOWN && mReal.Contains(m.Point)) {
            static_cast<CPMainFrame *>(Parent())->SelectPane(this);
            if (m.Point.y >= mReal.wTop + 43 && m.Point.x < mReal.wRight - 26) {
                unsigned row = 0;
                SIGNED y = m.Point.y - mReal.wTop - 43;
                while (y >= 23) {
                    y -= 23;
                    ++row;
                }
                selected_ = scroll_->Value() + row;
                Repaint(*this);
            }
            return 0;
        }
        return CPModuleWindow::Message(m);
    }

  private:
    CPScrollBar *scroll_ = nullptr;
    unsigned states_[Slots]{}, priorities_[Slots]{}, exists_[Slots]{};
    unsigned selected_ = Slots;

    unsigned Page() {
        unsigned count = 0;
        while (SIGNED(count + 1) * 23 <= mReal.Height() - 44) {
            ++count;
        }
        return count ? count : 1;
    }
};

class UsagePane : public CPModuleWindow {
  public:
    explicit UsagePane(const PegRect &r) : CPModuleWindow(r) {
        SetColor(PCI_NORMAL, WHITE);
        peg_cpu_snapshot(&busy_, &total_);
    }

    void SampleNow() {
        unsigned busy, total;
        peg_cpu_snapshot(&busy, &total);
        unsigned dt = total - total_, db = busy - busy_;
        if (dt) {
            unsigned pct = 0;
            while (pct < 100 && (pct + 1) * dt <= db * 100) {
                ++pct;
            }
            for (unsigned i = 0; i < 29; ++i) {
                history_[i] = history_[i + 1];
            }
            history_[29] = pct;
            cpu_ = pct;
        }
        busy_ = busy;
        total_ = total;
        heap_ = peg_heap_used();
        Repaint(*this);
    }

    void Draw() override {
        BeginDraw();
        DrawFrame();
        const auto r = mReal;
        CPPEG::DrawStatusPattern(*this, {r.wLeft + 1, r.wTop + 1, r.wRight - 1, r.wTop + 22});
        CPPEG::DrawShadowText(*this, {r.wLeft + 7, r.wTop + 3}, u"CPU and memory", &StockFont3);
        TCHAR num[8];
        Number(num, cpu_);
        CPPEG::DrawShadowText(*this, {r.wLeft + 8, r.wTop + 28}, u"CPU: busy tick %",
                              &StockFont3);
        CPPEG::DrawShadowText(*this, {r.wRight - 40, r.wTop + 28}, num, &StockFont3);
        SIGNED height = (r.Height() - 95) / 2;
        if (height < 25) {
            height = 25;
        }
        PegRect plot = {r.wLeft + 8, r.wTop + 50, r.wRight - 8, r.wTop + 50 + height};
        Rectangle(plot, PegColor(0x8410, 0xf7be, CF_FILL), 1);
        SIGNED lastx = plot.wLeft + 2, lasty = plot.wBottom - 2;
        for (unsigned i = 0; i < 30; ++i) {
            SIGNED x = plot.wLeft + 2 + i * 10;
            if (x >= plot.wRight) {
                break;
            }
            SIGNED y = plot.wBottom - 2 - (height - 3) * history_[i] / 100;
            if (i) {
                Line(lastx, lasty, x, y, PegColor(0x2493, 0, CF_NONE), 2);
            }
            lastx = x;
            lasty = y;
        }
        SIGNED y = plot.wBottom + 8;
        Number(num, heap_ >> 10);
        CPPEG::DrawShadowText(*this, {r.wLeft + 8, y}, u"PEG heap: used KiB / 512",
                              &StockFont3);
        CPPEG::DrawShadowText(*this, {r.wRight - 40, y}, num, &StockFont3);
        PegRect bar = {r.wLeft + 8, y + 24, r.wRight - 8, y + 42};
        Rectangle(bar, PegColor(0x8410, 0xf7be, CF_FILL), 1);
        SIGNED width = (unsigned(bar.Width() - 2) * heap_) >> 19;
        if (width > bar.Width() - 2) {
            width = bar.Width() - 2;
        }
        if (width > 0) {
            Rectangle({bar.wLeft + 1, bar.wTop + 1, bar.wLeft + width, bar.wBottom - 1},
                      PegColor(0x3d96, 0x3d96, CF_FILL), 0);
        }
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_LBUTTONDOWN) {
            static_cast<CPSplitFrame *>(Parent())->SelectPane(this);
            return 0;
        }
        return CPModuleWindow::Message(m);
    }

  private:
    unsigned busy_ = 0, total_ = 0, cpu_ = 0, heap_ = 0;
    unsigned history_[30]{};
};

class TaskManager : public CPSplitFrame {
  public:
    explicit TaskManager(const PegRect &r) : CPSplitFrame(r, menus, u"Task Manager") {
        SetColor(PCI_NORMAL, WHITE);
        auto *bar = new PegToolBar({0, 28, 319, 63});
        bar->AddButton(Refresh, CPPEG::ToolIcon::Common);
        AttachToolBar(bar);
        tasks_ = new TaskList(mClient);
        usage_ = new UsagePane(mClient);
        AttachPanes(tasks_, usage_);
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_SHOW) {
            auto result = CPSplitFrame::Message(m);
            SetTimer(Sample, 4, 4);
            RefreshNow();
            return result;
        }
        if (m.wType == PM_TIMER && m.iData == Sample) {
            RefreshNow();
            return 0;
        }
        if (m.wType == PM_HIDE || m.wType == PM_CLOSE) {
            KillTimer(Sample);
        }
        return CPSplitFrame::Message(m);
    }

  protected:
    bool OnCommand(WORD id) override {
        if (id == Refresh) {
            RefreshNow();
            return true;
        }
        if (id == Close) {
            PegMessage m(this, PM_CLOSE);
            MessageQueue()->Push(m);
            trace("PEG task manager closed\n");
            return true;
        }
        return CPSplitFrame::OnCommand(id);
    }

  private:
    TaskList *tasks_;
    UsagePane *usage_;

    void RefreshNow() {
        tasks_->Update();
        usage_->SampleNow();
    }
};

TaskManager *app = nullptr;
} // namespace

void OpenTaskManager(PegPresentationManager *presentation) {
    if (!app) {
        app = new TaskManager(presentation->mClient);
    }
    if (!app->Parent()) {
        presentation->Add(app);
    }
    trace("PEG task manager opened\n");
}
