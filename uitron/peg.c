#include "peg.h"
#include "kernel.h"

#define RGB(r, g, b) ((uint16_t)(((r) & 31u) << 11 | ((g) & 63u) << 5 | ((b) & 31u)))
#define LCD (*(volatile uint16_t *)0xb4000000)
#define DCX (*(volatile uint8_t *)0xa405013c)

enum {
    INK = RGB(3, 10, 9),
    PAPER = RGB(31, 63, 31),
    DESKTOP = RGB(5, 23, 24),
    PANEL = RGB(27, 55, 29),
    BORDER = RGB(4, 13, 16),
    TITLE = RGB(4, 25, 30),
    INACTIVE = RGB(13, 26, 29),
    ACCENT = RGB(3, 45, 28),
    GOLD = RGB(31, 46, 5),
    SHADOW = RGB(3, 14, 16),
    MUTED = RGB(10, 23, 24)
};

static PegRect rect(int l, int t, int r, int b) {
    return (PegRect){l, t, r, b};
}

static PegRect intersection(PegRect a, PegRect b) {
    return rect(a.left > b.left ? a.left : b.left, a.top > b.top ? a.top : b.top,
                a.right < b.right ? a.right : b.right,
                a.bottom < b.bottom ? a.bottom : b.bottom);
}

static PegRect screen_rect(void) {
    return rect(0, 0, PEG_WIDTH, PEG_HEIGHT);
}

static int contains(PegRect r, int x, int y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}

static void command(unsigned value) {
    DCX &= (uint8_t)~0x10u;
    LCD = value;
    DCX |= 0x10;
}

static void address_range(unsigned cmd, unsigned first, unsigned last) {
    command(cmd);
    LCD = first >> 8;
    LCD = first & 255;
    LCD = last >> 8;
    LCD = last & 255;
}

void peg_screen_init(PegScreen *s) {
    /* 7002 GetVideoAddress, 320*528*2 = 0x52800 bytes. */
    s->pixels = (volatile uint16_t *)0x8c000000;
    s->clip = screen_rect();
    command(0x11);
    command(0x3a);
    LCD = 0x55;
    command(0x36);
    LCD = 0;
    command(0x29);
}

void peg_screen_clip(PegScreen *s, PegRect clip) {
    s->clip = intersection(clip, screen_rect());
}

void peg_screen_fill(PegScreen *s, PegRect r, uint16_t color) {
    r = intersection(r, s->clip);
    if (r.left >= r.right || r.top >= r.bottom) {
        return;
    }
    for (int y = r.top; y < r.bottom; ++y) {
        volatile uint16_t *pixel = s->pixels + y * PEG_WIDTH + r.left;
        for (int x = r.left; x < r.right; ++x) {
            *pixel++ = color;
        }
    }
}

void peg_screen_present(PegScreen *s) {
    PegRect r = s->clip;
    if (r.left >= r.right || r.top >= r.bottom) {
        return;
    }
    /* ClassPad visible 320 columns begin at GRAM column 40. */
    address_range(0x2a, r.left + 40, r.right - 1 + 40);
    address_range(0x2b, r.top, r.bottom - 1);
    command(0x2c);
    for (int y = r.top; y < r.bottom; ++y) {
        volatile const uint16_t *pixel = s->pixels + y * PEG_WIDTH + r.left;
        for (int x = r.left; x < r.right; ++x) {
            LCD = *pixel++;
        }
    }
}

/* Original compact 5x7 uppercase diagnostic font. Each byte is one row. */
static const uint8_t glyphs[36][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14},
    {30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16},
    {14, 17, 16, 23, 17, 17, 15}, {17, 17, 17, 31, 17, 17, 17}, {14, 4, 4, 4, 4, 4, 14},
    {7, 2, 2, 2, 18, 18, 12},     {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14},
    {30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17},
    {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},       {17, 17, 17, 17, 17, 17, 14},
    {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 21, 10}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},     {14, 17, 19, 21, 25, 17, 14},
    {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 2, 4, 8, 31},     {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 16, 30, 1, 1, 30},   {14, 16, 16, 30, 17, 17, 14},
    {31, 1, 2, 4, 8, 8, 8},       {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14}};

static PegScreen display;

static void fill(PegRect r, uint16_t c) {
    peg_screen_fill(&display, r, c);
}

static void text(int x, int y, const char *str, uint16_t color, int scale) {
    for (; *str; ++str, x += 6 * scale) {
        int n = *str >= 'A' && *str <= 'Z'   ? *str - 'A'
                : *str >= '0' && *str <= '9' ? *str - '0' + 26
                                             : -1;
        if (n >= 0) {
            for (int j = 0; j < 7; ++j) {
                for (int i = 0; i < 5; ++i) {
                    if (glyphs[n][j] & (16 >> i)) {
                        fill(rect(x + i * scale, y + j * scale, x + (i + 1) * scale,
                                  y + (j + 1) * scale),
                             color);
                    }
                }
            }
        } else if (*str == '-' || *str == ':') {
            if (*str == '-') {
                fill(rect(x, y + 3 * scale, x + 5 * scale, y + 4 * scale), color);
            } else {
                fill(rect(x + 2 * scale, y + 2 * scale, x + 3 * scale, y + 3 * scale), color);
                fill(rect(x + 2 * scale, y + 5 * scale, x + 3 * scale, y + 6 * scale), color);
            }
        }
    }
}

static void hex(int x, int y, unsigned v, unsigned digits, uint16_t color) {
    char buf[9];
    for (unsigned i = 0; i < digits; ++i) {
        buf[digits - i - 1] = "0123456789ABCDEF"[v & 15];
        v >>= 4;
    }
    buf[digits] = 0;
    text(x, y, buf, color, 1);
}

static void decimal(int x, int y, unsigned v, uint16_t color) {
    /* Decimal conversion without freestanding division helpers. */
    char buf[7];
    static const unsigned place[] = {100000, 10000, 1000, 100, 10, 1};
    for (unsigned i = 0; i < 6; ++i) {
        char digit = '0';
        while (v >= place[i] && digit < '9') {
            v -= place[i];
            ++digit;
        }
        buf[i] = digit;
    }
    buf[6] = 0;
    unsigned first = 0;
    while (first < 5 && buf[first] == '0') {
        ++first;
    }
    text(x, y, buf + first, color, 1);
}

enum { TASKS, EVENTS, ABOUT, WINDOW_COUNT };

typedef struct {
    PegRect bounds;
    const char *title;
    uint8_t visible;
} PegWindow;

static PegWindow windows[WINDOW_COUNT];
static uint8_t order[WINDOW_COUNT];
static int focus, capture = -1, drag_x, drag_y;
static unsigned last_key, key_events, pen_events, cycles, pen_x, pen_y, pressed;

static void raise_window(int id) {
    unsigned i = 0;
    while (i < WINDOW_COUNT && order[i] != id) {
        ++i;
    }
    CHECK(i < WINDOW_COUNT);
    for (; i + 1 < WINDOW_COUNT; ++i) {
        order[i] = order[i + 1];
    }
    order[WINDOW_COUNT - 1] = id;
    windows[id].visible = 1;
    focus = id;
}

static void close_window(int id) {
    windows[id].visible = 0;
    focus = -1;
    for (int i = WINDOW_COUNT - 1; i >= 0; --i) {
        if (windows[order[i]].visible) {
            focus = order[i];
            break;
        }
    }
}

static void button(PegRect r, const char *label, int selected) {
    fill(r, BORDER);
    fill(rect(r.left + 1, r.top + 1, r.right - 1, r.bottom - 1), selected ? ACCENT : PANEL);
    text(r.left + 8, r.top + 8, label, selected ? PAPER : INK, 1);
}

static const char *task_state(unsigned state) {
    if (state & UI_ROM_READY) {
        return "READY";
    }
    if (state & UI_ROM_WAIT) {
        return "WAIT";
    }
    if (state & UI_ROM_SUSPEND) {
        return "SUSP";
    }
    if (state & UI_ROM_DORMANT) {
        return "DORM";
    }
    return "NONE";
}

static void task_contents(PegRect r) {
    int x = r.left + 10, y = r.top + 37;
    text(x, y, "ID PRI STATE", MUTED, 1);
    y += 18;
    static const int ids[] = {1, 2, 3, 4, 5, 6, 8, 9, 10};
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i, y += 16) {
        int id = ids[i];
        if (!(i & 1)) {
            fill(rect(x - 3, y - 3, r.right - 8, y + 12), PANEL);
        }
        decimal(x, y, id, INK);
        decimal(x + 27, y, tasks[id].priority, INK);
        text(x + 55, y, task_state(tasks[id].state), INK, 1);
    }
    text(x, r.bottom - 20, "LIVE HIOS TCB", MUTED, 1);
}

static void event_contents(PegRect r) {
    int x = r.left + 12, y = r.top + 39;
    text(x, y, "KEY CODE", MUTED, 1);
    hex(x + 92, y, last_key, 4, INK);
    text(x, y + 22, "KEY EVENTS", MUTED, 1);
    decimal(x + 92, y + 22, key_events, INK);
    text(x, y + 44, "PEN EVENTS", MUTED, 1);
    decimal(x + 92, y + 44, pen_events, INK);
    text(x, y + 66, "PEN X Y", MUTED, 1);
    decimal(x + 92, y + 66, pen_x, INK);
    decimal(x + 128, y + 66, pen_y, INK);
    text(x, y + 88, "CYCLIC", MUTED, 1);
    decimal(x + 92, y + 88, cycles, INK);
    fill(rect(x, y + 110, x + 10, y + 120), pressed ? GOLD : ACCENT);
    text(x + 16, y + 111, pressed ? "PEN DOWN" : "PEN UP", INK, 1);
    button(rect(x, r.bottom - 34, r.right - 12, r.bottom - 10), "CLEAR EVENTS", 0);
}

static void about_contents(PegRect r) {
    int x = r.left + 12, y = r.top + 42;
    text(x, y, "RUSH 7002", INK, 2);
    text(x, y + 26, "SH4A RGB565", MUTED, 1);
    text(x, y + 43, "HIOS - PVOS", MUTED, 1);
    text(x, y + 60, "51 OF 51 SYSMT", MUTED, 1);
    text(x, y + 77, "PEG STYLE DEMO", MUTED, 1);
    button(rect(x, r.bottom - 35, r.right - 12, r.bottom - 10), "CLOSE", 0);
}

static void draw_window(int id) {
    PegWindow *w = &windows[id];
    if (!w->visible) {
        return;
    }
    PegRect r = w->bounds;
    fill(rect(r.left + 4, r.top + 4, r.right + 4, r.bottom + 4), SHADOW);
    fill(r, BORDER);
    fill(rect(r.left + 2, r.top + 2, r.right - 2, r.bottom - 2), PAPER);
    fill(rect(r.left + 2, r.top + 2, r.right - 2, r.top + 26), focus == id ? TITLE : INACTIVE);
    text(r.left + 9, r.top + 9, w->title, PAPER, 1);
    fill(rect(r.right - 23, r.top + 5, r.right - 6, r.top + 22), PANEL);
    text(r.right - 18, r.top + 10, "X", INK, 1);
    if (id == TASKS) {
        task_contents(r);
    } else if (id == EVENTS) {
        event_contents(r);
    } else {
        about_contents(r);
    }
}

static void redraw(PegRect dirty) {
    CHECK(twai_sem(10, TMO_FEVR) == E_OK);
    peg_screen_clip(&display, dirty);
    fill(screen_rect(), DESKTOP);
    fill(rect(0, 0, 320, 63), BORDER);
    text(14, 12, "RUSH 7002", PAPER, 2);
    text(14, 38, "CLASS PAD - PEG STYLE", PANEL, 1);
    fill(rect(0, 63, 320, 65), ACCENT);
    text(14, 77, "TASKS AND INPUT", PAPER, 1);
    for (unsigned i = 0; i < WINDOW_COUNT; ++i) {
        draw_window(order[i]);
    }
    fill(rect(0, 474, 320, 528), BORDER);
    button(rect(8, 482, 103, 515), "1 TASKS", focus == TASKS);
    button(rect(112, 482, 207, 515), "2 INPUT", focus == EVENTS);
    button(rect(216, 482, 312, 515), "3 ABOUT", focus == ABOUT);
    peg_screen_present(&display);
    CHECK(sig_sem(10) == E_OK);
}

void peg_desktop_init(void) {
    peg_screen_init(&display);
    windows[TASKS] = (PegWindow){rect(12, 101, 239, 319), "HIOS TASKS", 1};
    windows[EVENTS] = (PegWindow){rect(90, 245, 305, 457), "INPUT EVENTS", 1};
    windows[ABOUT] = (PegWindow){rect(46, 156, 274, 350), "ABOUT", 0};
    order[0] = ABOUT;
    order[1] = TASKS;
    order[2] = EVENTS;
    focus = EVENTS;
    redraw(screen_rect());
}

void peg_desktop_key(unsigned key, unsigned direction) {
    last_key = key;
    ++key_events;
    if (direction == 1) {
        if (key >= '1' && key <= '3') {
            raise_window(key - '1');
        } else if (key == 0x1b && focus >= 0) {
            close_window(focus);
        }
    }
    redraw(screen_rect());
}

/* Invert ExQlem's ADC calibration without a divide helper. The physical
 * panel requires its own calibrated transform before hardware deployment. */
static unsigned calibrate(unsigned raw, unsigned offset, unsigned slope, unsigned max) {
    raw >>= 4;
    if (raw <= offset) {
        return 0;
    }
    unsigned low = 0, high = max;
    while (low < high) {
        unsigned mid = (low + high + 1) >> 1;
        if (offset + ((mid * slope) >> 8) <= raw) {
            low = mid;
        } else {
            high = mid - 1;
        }
    }
    return low;
}

void peg_desktop_pen(unsigned raw_x, unsigned raw_y, int down) {
    int x = calibrate(raw_x, 0x1b8, 0x9e5, PEG_WIDTH - 1);
    int y = calibrate(raw_y, 0x104, 0x660, PEG_HEIGHT - 1);
    pen_x = x;
    pen_y = y;
    ++pen_events;
    if (down && !pressed) {
        if (y >= 482 && y < 515) {
            if (x >= 8 && x < 103) {
                raise_window(TASKS);
            }
            if (x >= 112 && x < 207) {
                raise_window(EVENTS);
            }
            if (x >= 216 && x < 312) {
                raise_window(ABOUT);
            }
        } else {
            for (int z = WINDOW_COUNT - 1; z >= 0; --z) {
                int id = order[z];
                PegRect r = windows[id].bounds;
                if (!windows[id].visible || !contains(r, x, y)) {
                    continue;
                }
                raise_window(id);
                if (contains(rect(r.right - 23, r.top + 5, r.right - 6, r.top + 22), x, y)) {
                    close_window(id);
                } else if (y < r.top + 26) {
                    capture = id;
                    drag_x = x - r.left;
                    drag_y = y - r.top;
                } else if (id == EVENTS && contains(rect(r.left + 12, r.bottom - 34,
                                                         r.right - 12, r.bottom - 10),
                                                    x, y)) {
                    key_events = pen_events = cycles = last_key = 0;
                } else if (id == ABOUT && contains(rect(r.left + 12, r.bottom - 35,
                                                        r.right - 12, r.bottom - 10),
                                                   x, y)) {
                    close_window(id);
                }
                break;
            }
        }
    } else if (down && capture >= 0) {
        PegRect r = windows[capture].bounds;
        int w = r.right - r.left, h = r.bottom - r.top;
        int left = x - drag_x, top = y - drag_y;
        if (left < 0) {
            left = 0;
        }
        if (left + w > PEG_WIDTH) {
            left = PEG_WIDTH - w;
        }
        if (top < 89) {
            top = 89;
        }
        if (top + h > 470) {
            top = 470 - h;
        }
        windows[capture].bounds = rect(left, top, left + w, top + h);
    }
    if (!down) {
        capture = -1;
    }
    pressed = down != 0;
    redraw(screen_rect());
}

void peg_desktop_tick(void) {
    ++cycles;
    if (windows[EVENTS].visible) {
        redraw(windows[EVENTS].bounds);
    }
}
