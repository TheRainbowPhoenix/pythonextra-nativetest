#include <gui/peg/peg.hpp>
#include <stddef.h>
#include <stdint.h>
extern "C" void panic();
extern "C" void trace(const char *);
extern "C" int dly_tsk(unsigned);
extern PegFont StockFont1, StockFont3;
// The PEG bitmap API uses a mutable pointer; the embedded pixels are read only.
extern "C" UCHAR tron_wallpaper_rgb565[];
static PegBitmap wallpaper = {BMF_NATIVE, 16, 320, 528, 0, tron_wallpaper_rgb565};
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
static PegTextBox *logbox;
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

static TCHAR help[] =
    u"PEG 1.0 / ClassPad\nOriginal PEG C++ widgets\nStock OS 7002 fonts\n\nTouch a window to "
    u"focus.\nDrag its title to move.";
static TCHAR samples[] = u"ABCDEFGHIJKLMNOPQRSTUVWXYZ\nabcdefghijklmnopqrstuvwxyz\n0123456789 "
                         u"!?+-*/=\nThe quick brown fox jumps.";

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
    auto *w = new TitleWindow({10, 58, 309, 246}, u"ClassPad - PEG 1.0");
    w->Add(new PegTextBox({18, 88, 301, 191}, 1, FF_RECESSED | EF_WRAP | TJ_LEFT, help, 512),
           FALSE);
    entry = new PegString({18, 204, 301, 234}, u"Edit me", 2,
                          FF_RECESSED | AF_ENABLED | EF_EDIT, 80);
    w->Add(entry, FALSE);
    pm->Add(w, FALSE);
    fontwin = new TitleWindow({24, 263, 309, 514}, u"System fonts");
    auto *a = new PegTextBox({32, 294, 301, 393}, 3, FF_RECESSED | TJ_LEFT, samples, 256);
    a->SetFont(&StockFont1);
    fontwin->Add(a, FALSE);
    auto *b = new PegTextBox({32, 402, 301, 496}, 4, FF_RECESSED | TJ_LEFT, samples, 256);
    b->SetFont(&StockFont3);
    fontwin->Add(b, FALSE);
    pm->Add(fontwin, FALSE);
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
    drain();
}

extern "C" int abs(int x) {
    return x < 0 ? -x : x;
}
