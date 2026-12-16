#include <gui/peg/peg.hpp>
#include <stdint.h>
extern "C" int twai_sem(int, int);
extern "C" int sig_sem(int);
extern "C" void panic(void);
static volatile uint16_t &lcd = *reinterpret_cast<volatile uint16_t *>(0xb4000000);
static volatile uint8_t &dcx = *reinterpret_cast<volatile uint8_t *>(0xa405013c);

static void command(unsigned c) {
    dcx &= ~0x10;
    lcd = c;
    dcx |= 0x10;
}

static void range(unsigned c, unsigned a, unsigned b) {
    command(c);
    lcd = a >> 8;
    lcd = a & 255;
    lcd = b >> 8;
    lcd = b & 255;
}

static PegRect full = {0, 0, 319, 527};

L16Screen::L16Screen(const PegRect &r) : PegScreen(r) {
    mdNumColors = 65536;
    mpScanPointers = rows;
    for (int y = 0; y < 528; y++) {
        rows[y] = reinterpret_cast<COLORVAL *>(0x8c000000) + 320 * y;
    }
    command(0x11);
    command(0x3a);
    lcd = 0x55;
    command(0x36);
    lcd = 0;
    command(0x29);
}

PegScreen *CreatePegScreen() {
    return new L16Screen(full);
}

void L16Screen::flush(PegRect r) {
    r &= full;
    if (r.wLeft > r.wRight || r.wTop > r.wBottom) {
        return;
    }
    range(0x2a, r.wLeft + 40, r.wRight + 40);
    range(0x2b, r.wTop, r.wBottom);
    command(0x2c);
    for (int y = r.wTop; y <= r.wBottom; y++) {
        for (int x = r.wLeft; x <= r.wRight; x++) {
            lcd = rows[y][x];
        }
    }
}

void L16Screen::BeginDraw(PegThing *) {
    if (!mwDrawNesting && twai_sem(10, -1)) {
        panic();
    }
    ++mwDrawNesting;
}

void L16Screen::EndDraw() {
    if (mwDrawNesting && !--mwDrawNesting) {
        if (miInvalidCount) {
            flush(mInvalid);
        }
        miInvalidCount = 0;
        if (sig_sem(10)) {
            panic();
        }
    }
}

void L16Screen::BeginDraw(PegThing *, PegBitmap *b) {
    if (mbVirtualDraw || !b || b->uBitsPix != 16 || !b->pStart || !b->wWidth || !b->wHeight) {
        return;
    }
    mpSaveScanPointers = mpScanPointers;
    mpScanPointers = new COLORVAL *[b->wHeight];
    for (unsigned y = 0; y < b->wHeight; y++) {
        mpScanPointers[y] = reinterpret_cast<COLORVAL *>(b->pStart) + y * b->wWidth;
    }
    mVirtualRect.Set(0, 0, b->wWidth - 1, b->wHeight - 1);
    mbVirtualDraw = TRUE;
}

void L16Screen::EndDraw(PegBitmap *) {
    if (mbVirtualDraw) {
        delete[] mpScanPointers;
        mpScanPointers = mpSaveScanPointers;
        mbVirtualDraw = FALSE;
    }
}

void L16Screen::pixel(int x, int y, COLORVAL c) {
    const PegRect &r = mbVirtualDraw ? mVirtualRect : full;
    if (x >= r.wLeft && x <= r.wRight && y >= r.wTop && y <= r.wBottom) {
        mpScanPointers[y][x] = c;
    }
}

PegBitmap *L16Screen::CreateBitmap(SIGNED w, SIGNED h) {
    if (w <= 0 || h <= 0) {
        return nullptr;
    }
    auto *b = new PegBitmap;
    b->wWidth = w;
    b->wHeight = h;
    b->uBitsPix = 16;
    b->uFlags = BMF_NATIVE;
    b->dTransColor = 0;
    b->pStart = new UCHAR[2u * w * h]();
    return b;
}

void L16Screen::Capture(PegCapture *c, PegRect &r) {
    r &= mbVirtualDraw ? mVirtualRect : full;
    if (r.wLeft > r.wRight || r.wTop > r.wBottom) {
        c->SetValid(FALSE);
        return;
    }
    c->SetPos(r);
    c->Realloc(2 * r.Width() * r.Height());
    auto *b = c->Bitmap();
    b->uFlags = BMF_NATIVE;
    b->uBitsPix = 16;
    b->dTransColor = 0;
    auto *p = reinterpret_cast<COLORVAL *>(b->pStart);
    for (int y = r.wTop; y <= r.wBottom; y++) {
        for (int x = r.wLeft; x <= r.wRight; x++) {
            *p++ = mpScanPointers[y][x];
        }
    }
    c->SetValid(TRUE);
}

void L16Screen::DrawTextView(PegPoint p, const TCHAR *text, PegColor &c, PegFont *root,
                             SIGNED n, PegRect &v) {
    for (; *text && n--; ++text) {
        PegFont *f = root;
        while (f && (*text < f->wFirstChar || *text > f->wLastChar)) {
            f = f->pNext;
        }
        if (!f) {
            continue;
        }
        unsigned i = *text - f->wFirstChar, a = f->pOffsets[i], w = f->pOffsets[i + 1] - a;
        for (unsigned y = 0; y < f->uHeight; y++) {
            for (unsigned x = 0; x < w; x++) {
                int xx = p.x + x, yy = p.y + y;
                if (xx < v.wLeft || xx > v.wRight || yy < v.wTop || yy > v.wBottom) {
                    continue;
                }
                unsigned bit = a + x;
                bool on = f->pData[y * f->wBytesPerLine + (bit >> 3)] & (0x80 >> (bit & 7));
                if (on || (c.uFlags & CF_FILL)) {
                    pixel(xx, yy, on ? c.uForeground : c.uBackground);
                }
            }
        }
        p.x += w;
    }
}

void L16Screen::HorizontalLine(SIGNED a, SIGNED b, SIGNED y, COLORVAL c, SIGNED w) {
    for (int j = 0; j < w; j++) {
        for (int x = a; x <= b; x++) {
            pixel(x, y + j, c);
        }
    }
}

void L16Screen::VerticalLine(SIGNED a, SIGNED b, SIGNED x, COLORVAL c, SIGNED w) {
    for (int j = 0; j < w; j++) {
        for (int y = a; y <= b; y++) {
            pixel(x + j, y, c);
        }
    }
}

void L16Screen::HorizontalLineXOR(SIGNED a, SIGNED b, SIGNED y) {
    for (int x = a; x <= b; x += 2) {
        if (x >= 0 && x < 320 && y >= 0 && y < 528) {
            rows[y][x] ^= 0xffff;
        }
    }
}

void L16Screen::VerticalLineXOR(SIGNED a, SIGNED b, SIGNED x) {
    for (int y = a; y <= b; y += 2) {
        if (x >= 0 && x < 320 && y >= 0 && y < 528) {
            rows[y][x] ^= 0xffff;
        }
    }
}

void L16Screen::LineView(SIGNED x, SIGNED y, SIGNED a, SIGNED b, PegRect &v, PegColor c,
                         SIGNED w) {
    int dx = a > x ? a - x : x - a, dy = b > y ? y - b : b - y, sx = x < a ? 1 : -1,
        sy = y < b ? 1 : -1, e = dx + dy;
    for (;;) {
        for (int j = 0; j < w; j++) {
            for (int i = 0; i < w; i++) {
                int xx = x + i - w / 2, yy = y + j - w / 2;
                if (xx >= v.wLeft && xx <= v.wRight && yy >= v.wTop && yy <= v.wBottom) {
                    pixel(xx, yy, c.uForeground);
                }
            }
        }
        if (x == a && y == b) {
            break;
        }
        int z = 2 * e;
        if (z >= dy) {
            e += dy;
            x += sx;
        }
        if (z <= dx) {
            e += dx;
            y += sy;
        }
    }
}

static COLORVAL palette(unsigned i) {
    static const COLORVAL p[] = {
        BLACK,    RED,      GREEN,      BROWN,  BLUE,      MAGENTA,      CYAN,      LIGHTGRAY,
        DARKGRAY, LIGHTRED, LIGHTGREEN, YELLOW, LIGHTBLUE, LIGHTMAGENTA, LIGHTCYAN, WHITE};
    return p[i & 15];
}

extern "C" UCHAR tron_wallpaper_tiles[];

void L16Screen::BitmapView(const PegPoint p, const PegBitmap *b, const PegRect &v) {
    if (b->pStart == tron_wallpaper_tiles) {
        PegRect area = v & (mbVirtualDraw ? mVirtualRect : full);
        PegRect bounds = {p.x, p.y, SIGNED(p.x + 319), SIGNED(p.y + 527)};
        area &= bounds;
        if (area.wLeft > area.wRight || area.wTop > area.wBottom) {
            return;
        }
        const auto *indices = reinterpret_cast<const uint16_t *>(tron_wallpaper_tiles);
        const auto *tiles = indices + 80 * 264;
        for (int y = area.wTop; y <= area.wBottom; ++y) {
            const int by = y - p.y;
            const auto *row = indices + (by >> 1) * 80;
            const int half = (by & 1) * 4;
            int x = area.wLeft;
            while (x <= area.wRight) {
                const int bx = x - p.x;
                const auto *tile = tiles + row[bx >> 2] * 8 + half;
                const int start = bx & 3;
                if (!start && x + 3 <= area.wRight) {
                    auto *dst = mpScanPointers[y] + x;
                    dst[0] = tile[0];
                    dst[1] = tile[1];
                    dst[2] = tile[2];
                    dst[3] = tile[3];
                    x += 4;
                } else {
                    mpScanPointers[y][x++] = tile[start];
                }
            }
        }
        return;
    }
    if (IS_RLE(b)) {
        // Original PEG 8-bit scanline packets: bit 7 selects literals,
        // low seven bits encode length minus one (l4scrn.cpp).
        if (b->uBitsPix != 8) {
            return;
        }
        const UCHAR *src = b->pStart;
        for (int by = 0; by < b->wHeight; ++by) {
            const int y = p.y + by;
            if (y > v.wBottom) {
                break;
            }
            for (int bx = 0; bx < b->wWidth;) {
                const unsigned packet = *src++;
                const int count = (packet & 127) + 1;
                const bool literal = packet & 128;
                if (bx + count > b->wWidth) {
                    return;
                }
                for (int k = 0; k < count; ++k) {
                    const unsigned color = src[literal ? k : 0];
                    const int x = p.x + bx + k;
                    if (y >= v.wTop && x >= v.wLeft && x <= v.wRight &&
                        (!HAS_TRANS(b) || color != b->dTransColor)) {
                        pixel(x, y, palette(color));
                    }
                }
                src += literal ? count : 1;
                bx += count;
            }
        }
        return;
    }
    if (b->uBitsPix == 16 && !HAS_TRANS(b)) {
        // Native opaque RGB565: intersect once, then copy contiguous scanline spans.
        PegRect area = v & (mbVirtualDraw ? mVirtualRect : full);
        PegRect source = {p.x, p.y, SIGNED(p.x + b->wWidth - 1), SIGNED(p.y + b->wHeight - 1)};
        area &= source;
        if (area.wLeft > area.wRight || area.wTop > area.wBottom) {
            return;
        }
        auto *pixels = reinterpret_cast<const COLORVAL *>(b->pStart);
        const int width = area.Width();
        for (int y = area.wTop; y <= area.wBottom; y++) {
            const COLORVAL *src = pixels + (y - p.y) * b->wWidth + area.wLeft - p.x;
            COLORVAL *dst = mpScanPointers[y] + area.wLeft;
            for (int x = 0; x < width; x++) {
                dst[x] = src[x];
            }
        }
        return;
    }
    for (int y = v.wTop; y <= v.wBottom; y++) {
        for (int x = v.wLeft; x <= v.wRight; x++) {
            int bx = x - p.x, by = y - p.y;
            if (bx < 0 || by < 0 || bx >= b->wWidth || by >= b->wHeight) {
                continue;
            }
            unsigned val;
            if (b->uBitsPix == 16) {
                val = reinterpret_cast<const COLORVAL *>(b->pStart)[by * b->wWidth + bx];
            } else if (b->uBitsPix == 8) {
                val = b->pStart[by * b->wWidth + bx];
            } else if (b->uBitsPix == 4) {
                val = (b->pStart[by * ((b->wWidth + 1) / 2) + bx / 2] >> (bx & 1 ? 0 : 4)) & 15;
            } else if (b->uBitsPix == 1) {
                val = (b->pStart[by * ((b->wWidth + 7) / 8) + bx / 8] >> (7 - (bx & 7))) & 1;
            } else {
                continue;
            }
            if (!HAS_TRANS(b) || val != b->dTransColor) {
                pixel(x, y, b->uBitsPix == 16 ? val : palette(val));
            }
        }
    }
}

void L16Screen::RectMoveView(PegThing *, const PegRect &r, SIGNED dx, SIGNED dy) {
    PegCapture c;
    PegRect a = r;
    Capture(&c, a);
    if (!c.IsValid()) {
        return;
    }
    PegPoint p = c.Point();
    p.x += dx;
    p.y += dy;
    a.Shift(dx, dy);
    BitmapView(p, c.Bitmap(), a);
}
