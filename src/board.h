#include <stdint.h>
#define R8(a) (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
#define SCR R16(0xa4410008)
#define FDR R16(0xa441001c)
#define USB_STATUS R16(0xa4d80040)
#define USB_ENABLE R16(0xa4d80030)

static void put(char ch) {
    while ((FDR >> 8) >= 16) {
    }
    R8(0xa441000c) = ch;
}

void trace(const char *s) {
    while (*s) {
        put(*s++);
    }
}

static void key_init(void) {
    R16(0xa44b000c) = 0;
    R16(0xa44b000c) = 0x8000;
    R16(0xa44b0014) = 0xff;
    R16(0xa44b0014) = 0x4800;
    R16(0xa44b000e) = 0x8042;
    R16(0xa44b0018) = 200;
    R16(0xa44b0016) = 0;
    R16(0xa44b001a) = 0xfff;
    R16(0xa44b001c) = 0xff;
    R16(0xa44b0010) = 0x200;
}

#define ICDR R8(0xa4470000)
#define ICCR R8(0xa4470004)
#define ICSR R8(0xa4470008)
#define ICIC R8(0xa447000c)

static int i2c_wait(int mask, int goal) {
    unsigned budget = 100000;
    while ((ICSR & mask) != goal) {
        if ((ICSR & 4) || !--budget) {
            return 0;
        }
    }
    return 1;
}

// Read eight big-endian ADC words from register 0x84. Stall at each
// receive ACK so preemption cannot overwrite a pending byte.
static int touch_sample(uint16_t *adc) {
    ICCR = 0;
    R8(0xa4470010) = 0x20;
    R8(0xa4470014) = 0x20;
    ICIC = 1;
    ICCR = 0x94;
    if (!i2c_wait(1, 1)) {
        return 0;
    }
    ICDR = 0x80;
    if (!i2c_wait(1, 1)) {
        return 0;
    }
    ICIC = 3;
    ICDR = 0x84;
    if (!i2c_wait(2, 2)) {
        return 0;
    }
    ICCR = 0x90;
    ICSR = 0;
    ICIC = 1;
    if (!i2c_wait(16, 0)) {
        return 0;
    }
    ICCR = 0x94;
    if (!i2c_wait(1, 1)) {
        return 0;
    }
    ICIC = 3;
    ICDR = 0x81;
    if (!i2c_wait(2, 2)) {
        return 0;
    }
    ICCR = 0x81;
    ICSR = 0;
    for (unsigned i = 0; i < 16; i++) {
        if (!i2c_wait(2, 2)) {
            return 0;
        }
        if (i == 15) {
            ICCR = 0xc0;
        }
        ICSR = 0;
        if (!i2c_wait(1, 1)) {
            return 0;
        }
        ((uint8_t *)adc)[i] = ICDR;
    }
    return i2c_wait(16, 0);
}

static const uint16_t keymap[12][8] = {
    {0x00fd, 0x0080, 0x00c6, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
    {0x0000, 0x00c5, 0x0094, 0x002b, 0x002d, 0xee10, 0x002f, 0x00a0},
    {0x0000, 0x00c4, 0x001d, 0x0033, 0x0036, 0x0039, 0x005e, 0x0097},
    {0x0000, 0x00c0, 0x0000, 0x0000, 0x00fb, 0xedba, 0x0092, 0x0093},
    {0x0000, 0x00c3, 0x002e, 0x0032, 0x0035, 0x0038, 0x0091, 0x0090},
    {0x0000, 0x00c2, 0x0030, 0x0031, 0x0034, 0x0037, 0xedb9, 0x00b3},
    {0x0000, 0x00c1, 0x001f, 0x002c, 0x0029, 0x0028, 0xedb8, 0x003d},
    {0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
    {0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000},
    {0x0000, 0x0000, 0x0000, 0x00fe, 0x0000, 0x0000, 0x0000, 0x0000},
};
#define LCD (*(volatile uint16_t *)0xb4000000)
#define DCX (*(volatile uint8_t *)0xa405013c)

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
