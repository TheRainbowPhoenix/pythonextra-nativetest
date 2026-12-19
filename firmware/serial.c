/* ROM-free HH3 serial ABI. Software rings and real SCIF MMIO; no host
 * syscall shortcut. Use the firmware VBR's SCIF ISR when it is installed.
 * Applications that install their own VBR get foreground polling instead
 * (they must not simultaneously own the SCIF peripheral). */
#include "serial.h"
#include <stddef.h>
#define R8(a) (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
#define SMR R16(0xa4410000u)
#define BRR R8(0xa4410004u)
#define SCR R16(0xa4410008u)
#define TDR R8(0xa441000cu)
#define FSR R16(0xa4410010u)
#define RDR R8(0xa4410014u)
#define FCR R16(0xa4410018u)
#define FDR R16(0xa441001cu)
#define LSR R16(0xa4410024u)
#define IPR R16(0xa4080018u)
#define IMR R8(0xa4080094u)
#define IMCR R8(0xa40800d4u)
/* OS 02.01.7002 uses 10-bit RX and 8-bit TX indices, with one
 * reserved slot to distinguish full from empty. */
#define RX_SIZE 1024u
#define TX_SIZE 256u
#define RX_CAP (RX_SIZE - 1)
#define TX_CAP (TX_SIZE - 1)

/* Serial_Open on the actual ClassPad OS: 3 duplicate/open-not-ready,
 * 4 invalid mode (the current SDK Comm_Status names disagree). */
enum {
    OK = 0,
    NO_DATA = 1,
    BUSY = 2,
    NOT_READY = 3,
    ALREADY = 3,
    NOT_OPEN = 3,
    ERROR = 9,
    BAD_ARG = 0x12,
    BAD_MODE = 4
};

static uint8_t rx[RX_SIZE], tx[TX_SIZE];
static volatile unsigned rh, rn, th, tn, opened, use_irq, seven;
static unsigned old_mask;
static uint16_t old_ipr;
extern char vectors[];

static uint32_t lock(void) {
    uint32_t sr, masked;
    __asm__ volatile("stc sr,%0\n\tmov %0,%1\n\tor %2,%1\n\tldc %1,sr"
                     : "=&r"(sr), "=&r"(masked)
                     : "r"(0xf0u)
                     : "memory");
    return sr;
}

static void unlock(uint32_t sr) {
    __asm__ volatile("ldc %0,sr" ::"r"(sr) : "memory");
}

static uint32_t div32(uint32_t n, uint32_t d) {
    uint32_t q = 0, r = 0;
    for (int i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) {
            r -= d;
            q |= 1u << i;
        }
    }
    return q;
}

static uint32_t peripheral_hz(void) {
    uint32_t frq = R32(0xa4150000u), pll = R32(0xa4150024u), fll = R32(0xa4150050u);
    if (!(frq | pll | fll))
        return 29491200u;
    uint32_t hz = 32768;
    if (pll & 0x1000) {
        uint32_t f = (fll & 2047u) >> (((fll >> 14) & 3) == 1);
        hz *= f ? f : 1;
    }
    if (pll & 0x4000)
        hz *= ((frq >> 24) & 63) + 1;
    return hz >> ((frq & 15) + 1);
}

static void pump(void) {
    if (!opened)
        return;
    unsigned nr = FDR & 31u;
    unsigned got = 0, sent = 0;
    while (nr-- && rn < RX_CAP) {
        uint8_t b = RDR;
        rx[(rh + rn) & (RX_SIZE - 1)] = seven ? b & 127 : b;
        rn++;
        got++;
    }
    unsigned nt = (FDR >> 8) & 31u;
    while (tn && nt < 16) {
        TDR = tx[th];
        th = (th + 1) & (TX_SIZE - 1);
        tn--;
        nt++;
        sent++;
    }
    if (got || sent) {
        uint16_t status = FSR;
        if (got)
            status &= ~3u;
        if (sent)
            status &= ~0x20u;
        FSR = status;
    }
    uint16_t scr = 0x30;
    if (use_irq) {
        if (rn < RX_CAP)
            scr |= 0x40;
        if (tn)
            scr |= 0x80;
    }
    SCR = scr;
}

void os_serial_irq(void) {
    pump();
}

int os_serial_open(const uint8_t m[6]) {
    uint32_t sr = lock();
    if (opened) {
        unlock(sr);
        return ALREADY;
    }
    static const uint32_t rates[] = {300,  1200,  2400,  4800,  0,
                                     9600, 19200, 38400, 57600, 115200};
    if (!m || m[0] || m[5] || m[1] >= 10 || !rates[m[1]] || m[2] > 2 || m[3] > 1 || m[4] > 1) {
        unlock(sr);
        return BAD_MODE;
    }
    if (SCR & 0x30) {
        unlock(sr);
        return NOT_READY;
    }
    uint32_t hz = peripheral_hz(), rate = rates[m[1]], best = ~0u, brr = 0, cks = 0;
    for (unsigned i = 0; i < 4; i++) {
        uint32_t den = (32u << (2 * i)) * rate;
        uint32_t n = div32(hz + (den >> 1), den);
        if (n < 1 || n > 256)
            continue;
        uint32_t actual = div32(hz, (32u << (2 * i)) * n);
        uint32_t err = actual > rate ? actual - rate : rate - actual;
        if (err < best) {
            best = err;
            brr = n - 1;
            cks = i;
        }
    }
    if (best == ~0u) {
        unlock(sr);
        return NOT_READY;
    }
    uint32_t vbr;
    __asm__ volatile("stc vbr,%0" : "=r"(vbr));
#ifdef PEG_SCIF
    use_irq = 0;
#else
    use_irq = vbr == (uintptr_t)vectors;
#endif
    rh = rn = th = tn = 0;
    seven = m[3];
    SCR = 0;
    FCR = 6;
    SMR = cks | (m[2] ? 0x20 : 0) | (m[2] == 1 ? 0x10 : 0) | (m[3] ? 0x40 : 0) | (m[4] ? 8 : 0);
    BRR = brr;
    FSR = 0;
    LSR = 0;
    FCR = 0;
    opened = 1;
    if (use_irq) {
        old_ipr = IPR;
        old_mask = IMR & 1u;
        IPR = (old_ipr & 0x0fffu) | 0x6000u;
        IMCR = 1;
    }
    pump();
    unlock(sr);
    return OK;
}

int os_serial_isopen(void) {
    return opened != 0;
}

static int drain(void) {
    for (unsigned i = 0; i < 100000000u; i++) {
        uint32_t sr = lock();
        pump();
        int done = !tn && (FSR & 0x40);
        unlock(sr);
        if (done)
            return OK;
    }
    return ERROR;
}

int os_serial_close(int abort_pending) {
    if (!opened)
        return OK;
    int rc = abort_pending ? OK : drain();
    uint32_t sr = lock();
    SCR = 0;
    FCR = 6;
    FCR = 0;
    if (use_irq) {
        IPR = old_ipr;
        if (old_mask)
            IMR = 1;
        else
            IMCR = 1;
    }
    opened = use_irq = rh = rn = th = tn = 0;
    unlock(sr);
    return rc;
}

uint16_t os_serial_pollrx(void) {
    uint32_t sr = lock();
    pump();
    uint16_t n = opened ? rn : 0;
    unlock(sr);
    return n;
}

int os_serial_read(void *out, uint16_t size, uint16_t *count) {
    if (!count || (size && !out))
        return BAD_ARG;
    *count = 0;
    if (!opened)
        return NOT_OPEN;
    uint32_t sr = lock();
    pump();
    unsigned n = size < rn ? size : rn;
    uint8_t *p = out;
    for (unsigned i = 0; i < n; i++) {
        p[i] = rx[rh];
        rh = (rh + 1) & (RX_SIZE - 1);
    }
    rn -= n;
    *count = n;
    pump();
    unlock(sr);
    return size && !n ? NO_DATA : OK;
}

int os_serial_readsingle(void *out) {
    uint16_t n;
    return os_serial_read(out, 1, &n);
}

int os_serial_peek(uint16_t index, void *out) {
    if (!out)
        return BAD_ARG;
    *(uint8_t *)out = 0;
    if (!opened)
        return NOT_OPEN;
    uint32_t sr = lock();
    pump();
    int rc = index < rn ? OK : NO_DATA;
    if (!rc)
        *(uint8_t *)out = rx[(rh + index) & (RX_SIZE - 1)];
    unlock(sr);
    return rc;
}

int os_serial_clearrx(void) {
    if (!opened)
        return NOT_OPEN;
    uint32_t sr = lock();
    SCR = 0x20;
    rn = rh = 0;
    FCR = 2;
    FCR = 0;
    FSR = FSR & ~3u;
    LSR = 0;
    pump();
    unlock(sr);
    return OK;
}

uint16_t os_serial_polltx(void) {
    uint32_t sr = lock();
    pump();
    uint16_t n = opened ? TX_CAP - tn : 0;
    unlock(sr);
    return n;
}

int os_serial_write(const void *buf, uint16_t size) {
    if (size && !buf)
        return BAD_ARG;
    if (!opened)
        return NOT_OPEN;
    uint32_t sr = lock();
    pump();
    if (size > TX_CAP - tn) {
        unlock(sr);
        return BUSY;
    }
    const uint8_t *p = buf;
    for (unsigned i = 0; i < size; i++)
        tx[(th + tn + i) & (TX_SIZE - 1)] = seven ? p[i] & 127 : p[i];
    tn += size;
    pump();
    unlock(sr);
    return OK;
}

int os_serial_writesingle(uint8_t x) {
    if (!opened)
        return NOT_OPEN;
    if (os_serial_polltx() <= 1)
        return BUSY;
    return os_serial_write(&x, 1);
}

int os_serial_writeunbuffered(uint8_t x) {
    if (!opened)
        return NOT_OPEN;
    int rc = drain();
    if (rc)
        return rc;
    uint32_t sr = lock();
    TDR = seven ? x & 127 : x;
    FSR = FSR & ~0x20u;
    unlock(sr);
    return drain();
}

int os_serial_cleartx(void) {
    /* The real OS clears the software queue; already queued SCIF FIFO
     * bytes may still transmit. Close(true) resets the hardware FIFO. */
    uint32_t sr = lock();
    th = tn = 0;
    pump();
    unlock(sr);
    return OK;
}

int os_serial_txidle(void) {
    uint32_t sr = lock();
    pump();
    int idle = opened && !tn && (FSR & 0x40);
    unlock(sr);
    return idle;
}
