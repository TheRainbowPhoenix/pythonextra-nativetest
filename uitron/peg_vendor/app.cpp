#include <gui/peg/peg.hpp>
#include <stddef.h>
#include <stdint.h>
extern "C" void panic();
extern "C" void trace(const char *);
extern "C" int dly_tsk(unsigned);
extern PegFont StockFont1, StockFont3;
// The PEG bitmap API uses a mutable pointer; the embedded pixels are read only.
extern "C" UCHAR tron_wallpaper_tiles[];
static PegBitmap wallpaper = {BMF_NATIVE, 16, 320, 528, 0, tron_wallpaper_tiles};
static_assert(sizeof(PegFont) == 24 && offsetof(PegFont, pOffsets) == 12 &&
                  offsetof(PegFont, pData) == 20,
              "7002 font ABI");

struct alignas(8) Block {
    size_t bytes;
    Block *next;
    bool free;
};

static Block *heap;

void *operator new(size_t n) {
    n = (n + 7) & ~size_t(7);
    if (!n) {
        n = 8;
    }
    if (!heap) {
        heap = reinterpret_cast<Block *>(0x8cc00000);
        heap->bytes = 0x80000 - sizeof(Block);
        heap->next = nullptr;
        heap->free = true;
    }
    for (auto *b = heap; b; b = b->next) {
        if (b->free && b->bytes >= n) {
            if (b->bytes >= n + sizeof(Block) + 8) {
                auto *c = reinterpret_cast<Block *>(reinterpret_cast<char *>(b + 1) + n);
                c->bytes = b->bytes - n - sizeof(Block);
                c->next = b->next;
                c->free = true;
                b->next = c;
                b->bytes = n;
            }
            b->free = false;
            return b + 1;
        }
    }
    panic();
    __builtin_unreachable();
}

void operator delete(void *p) noexcept {
    if (!p) {
        return;
    }
    auto *b = static_cast<Block *>(p) - 1;
    b->free = true;
    for (auto *q = heap; q && q->next;) {
        if (q->free && q->next->free) {
            q->bytes += sizeof(Block) + q->next->bytes;
            q->next = q->next->next;
        } else {
            q = q->next;
        }
    }
}

void *operator new[](size_t n) {
    return ::operator new(n);
}

void operator delete[](void *p) noexcept {
    ::operator delete(p);
}

void operator delete(void *p, size_t) noexcept {
    ::operator delete(p);
}

void operator delete[](void *p, size_t) noexcept {
    ::operator delete(p);
}

extern "C" void *__cxa_pure_virtual() {
    panic();
    return nullptr;
}

extern "C" void *memset(void *p, int c, size_t n) {
    auto *q = (unsigned char *)p;
    while (n--) {
        *q++ = c;
    }
    return p;
}

extern "C" void *memcpy(void *p, const void *s, size_t n) {
    auto *q = (unsigned char *)p;
    auto *r = (const unsigned char *)s;
    while (n--) {
        *q++ = *r++;
    }
    return p;
}

extern "C" void *memmove(void *p, const void *s, size_t n) {
    auto *q = (unsigned char *)p;
    auto *r = (const unsigned char *)s;
    if (q < r) {
        while (n--) {
            *q++ = *r++;
        }
    } else {
        while (n) {
            --n;
            q[n] = r[n];
        }
    }
    return p;
}

extern "C" size_t strlen(const char *p) {
    size_t n = 0;
    while (p[n]) {
        ++n;
    }
    return n;
}

extern "C" void peg_diag(const char *s) {
    trace(s);
}

void PegIdleFunction() {
    dly_tsk(500);
}

static PegPresentationManager *pm;
static PegMessageQueue *queue;
static PegString *entry;
static PegTextBox *task_left;
static PegTextBox *task_right;
static PegWindow *taskwin;
static TCHAR task_text[2][128];
extern "C" void peg_task_snapshot(uint32_t *, uint32_t *);
extern PegWindow *CreateGraphicsDemo(const PegRect &);
extern PegWindow *CreateTimerDemo(const PegRect &);
extern PegBitmap gbWinIconBitmap;
static PegWindow *fontwin;

static void drain() {
    while (queue->Pending()) {
        PegMessage m;
        queue->Pop(&m);
        pm->DispatchMessage(pm, &m);
    }
}

class TitleWindow : public PegDecoratedWindow {
    const TCHAR *title;

  public:
    TitleWindow(PegRect r, const TCHAR *s) : PegDecoratedWindow(r, FF_THICK), title(s) {
        InitClient();
    }

    void InitClient() override {
        PegDecoratedWindow::InitClient();
        mClient.wTop += 23;
    }

    void Draw() override {
        BeginDraw();
        DrawFrame();
        PegRect r = mReal;
        r.wLeft += 4;
        r.wRight -= 4;
        r.wTop += 4;
        r.wBottom = r.wTop + 21;
        PegColor c(StatusIs(PSF_CURRENT) ? BLUE : DARKGRAY,
                   StatusIs(PSF_CURRENT) ? BLUE : DARKGRAY, CF_FILL);
        Rectangle(r, c, 0);
        PegColor white(WHITE, 0, CF_NONE);
        DrawText(PegPoint{SIGNED(r.wLeft + 5), SIGNED(r.wTop + 3)}, title, white, &StockFont1);
        DrawText(PegPoint{SIGNED(r.wRight - 16), SIGNED(r.wTop + 3)}, u"X", white, &StockFont1);
        DrawChildren();
        EndDraw();
    }

    SIGNED Message(const PegMessage &m) override {
        if (m.wType == PM_LBUTTONDOWN && m.Point.y >= mReal.wTop + 4 &&
            m.Point.y < mReal.wTop + 26) {
            if (m.Point.x > mReal.wRight - 24) {
                Parent()->Remove(this);
                return 0;
            }
            PegMessage move(this, PM_BEGIN_MOVE);
            move.Point = m.Point;
            move.iData = PMM_MOVEALL;
            return PegDecoratedWindow::Message(move);
        }
        return PegDecoratedWindow::Message(m);
    }
};

static const TCHAR *task_state(uint32_t state) {
    if (state & 0x100) {
        return u"READY";
    }
    if (state & 0x200) {
        return u"WAIT";
    }
    if (state & 0x400) {
        return u"SUSP";
    }
    if (state & 0x800) {
        return u"DORM";
    }
    return u"---";
}

static void refresh_tasks(bool force) {
    static const unsigned ids[] = {1, 2, 3, 4, 5, 6, 8, 9, 10};
    static uint32_t old_states[9], old_priorities[9];
    uint32_t states[9], priorities[9];
    peg_task_snapshot(states, priorities);
    bool changed = force;
    for (unsigned i = 0; i < 9; ++i) {
        changed |= states[i] != old_states[i] || priorities[i] != old_priorities[i];
        old_states[i] = states[i];
        old_priorities[i] = priorities[i];
    }
    if (!changed) {
        return;
    }
    for (unsigned col = 0; col < 2; ++col) {
        TCHAR *out = task_text[col];
        const TCHAR *head = u"ID PRI STATE\n";
        while (*head) {
            *out++ = *head++;
        }
        for (unsigned i = col * 5; i < 9 && i < col * 5 + 5; ++i) {
            *out++ = ids[i] == 10 ? u'1' : u'0';
            *out++ = ids[i] == 10 ? u'0' : u'0' + ids[i];
            *out++ = u' ';
            *out++ = priorities[i] >= 10 ? u'1' : u'0';
            *out++ = u'0' + (priorities[i] >= 10 ? priorities[i] - 10 : priorities[i]);
            *out++ = u' ';
            const TCHAR *state = task_state(states[i]);
            while (*state) {
                *out++ = *state++;
            }
            if (i + 1 < 9 && i + 1 < col * 5 + 5) {
                *out++ = u'\n';
            }
        }
        *out = 0;
    }
    if (task_left) {
        trace("PEG tasks changed\n");
        task_left->DataSet(task_text[0]);
        task_right->DataSet(task_text[1]);
        if (taskwin->StatusIs(PSF_VISIBLE)) {
            task_left->Draw();
            task_right->Draw();
        }
    }
}

static TCHAR samples[] = u"Hello world!\nABCDEFGHIJKLMNOPQRSTUVWXYZ\n0123456789 +-*/=";
static TCHAR graphics_label[] = u"Graphics";
static TCHAR timer_label[] = u"Timer";

extern "C" void peg_desktop_init() {
    trace("PEG C++ init\n");
    auto *s = CreatePegScreen();
    PegThing::SetScreenPtr(s);
    queue = new PegMessageQueue;
    PegThing::SetMessageQueuePtr(queue);
    PegRect full = {0, 0, 319, 527};
    pm = new PegPresentationManager(full);
    PegThing::SetPresentationManagerPtr(pm);
    pm->SetColor(PCI_NORMAL, 0xc618);
    pm->SetWallpaper(&wallpaper);
    taskwin = new TitleWindow({10, 58, 309, 246}, u"Tasks");
    refresh_tasks(true);
    task_left = new PegTextBox({18, 88, 158, 194}, 1, FF_RECESSED | TJ_LEFT, task_text[0], 128);
    task_right =
        new PegTextBox({164, 88, 301, 194}, 2, FF_RECESSED | TJ_LEFT, task_text[1], 128);
    taskwin->Add(task_left, FALSE);
    taskwin->Add(task_right, FALSE);
    taskwin->Add(new PegString({18, 206, 301, 234}, u"Live HIOS task state", 3, FF_NONE),
                 FALSE);
    pm->Add(taskwin, FALSE);
    trace("PEG task snapshot ready\n");

    fontwin = new TitleWindow({24, 263, 309, 468}, u"Editor");
    auto *a = new PegTextBox({32, 294, 301, 354}, 4, FF_RECESSED | TJ_LEFT, samples, 256);
    a->SetFont(&StockFont1);
    fontwin->Add(a, FALSE);
    auto *b = new PegTextBox({32, 360, 301, 420}, 5, FF_RECESSED | TJ_LEFT, samples, 256);
    b->SetFont(&StockFont3);
    fontwin->Add(b, FALSE);
    entry = new PegString({32, 426, 301, 456}, u"Edit me", 6,
                          FF_RECESSED | AF_ENABLED | EF_EDIT, 80);
    fontwin->Add(entry, FALSE);
    pm->Add(fontwin, FALSE);

    auto *demo = CreateGraphicsDemo({24, 158, 285, 394});
    auto *icon = new PegIcon(demo, &gbWinIconBitmap, 7);
    icon->Resize({40, 478, 71, 506});
    pm->Add(icon, FALSE);
    auto *label = new PegString({80, 478, 178, 506}, graphics_label, 8, FF_RAISED);
    label->RemoveStatus(PSF_ACCEPTS_FOCUS);
    label->RemoveStatus(PSF_SELECTABLE);
    pm->Add(label, FALSE);
    auto *timer = new PegIcon(CreateTimerDemo({70, 190, 250, 350}), &gbWinIconBitmap, 9);
    timer->Resize({194, 478, 225, 506});
    pm->Add(timer, FALSE);
    auto *timer_text = new PegString({234, 478, 307, 506}, timer_label, 10, FF_RAISED);
    timer_text->RemoveStatus(PSF_ACCEPTS_FOCUS | PSF_SELECTABLE);
    pm->Add(timer_text, FALSE);
    pm->Invalidate(full);
    pm->Draw();
    drain();
    trace("PEG C++ ready\n");
}

static unsigned cal(unsigned raw, unsigned off, unsigned slope, unsigned max) {
    raw >>= 4;
    if (raw <= off) {
        return 0;
    }
    unsigned lo = 0, hi = max;
    while (lo < hi) {
        unsigned mid = (lo + hi + 1) >> 1;
        if (off + ((mid * slope) >> 8) <= raw) {
            lo = mid;
        } else {
            hi = mid - 1;
        }
    }
    return lo;
}

extern "C" void peg_desktop_pen(unsigned x, unsigned y, int down) {
    static bool was;
    PegMessage m(down ? (was ? PM_POINTER_MOVE : PM_LBUTTONDOWN) : PM_LBUTTONUP);
    m.Point.x = cal(x, 0x1b8, 0x9e5, 319);
    m.Point.y = cal(y, 0x104, 0x660, 527);
    m.iData = down ? 1 : 0;
    was = down;
    queue->Push(m);
    drain();
}

extern "C" void peg_desktop_key(unsigned key, unsigned direction) {
    PegMessage m(direction == 1 ? PM_KEY : direction == 2 ? PM_KEY_HOLD : PM_KEY_RELEASE);
    m.iData = key;
    m.lData = 0;
    queue->Push(m);
    drain();
}

extern "C" void peg_desktop_tick() {
    queue->TimerTick();
    refresh_tasks(false);
    drain();
}

extern "C" int abs(int x) {
    return x < 0 ? -x : x;
}
