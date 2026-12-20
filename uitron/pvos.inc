#ifndef RUSH_HH3
#include "peg.h"
#else
extern void firmware_main(void);
extern void rush_hh3_key(unsigned code,unsigned direction);
extern void rush_hh3_touch(unsigned direction,const uint32_t *adc_words);
#endif

// The sole populated initialization list at 0x806338fc calls 0x8002a22c.
static void rtc_init(void) {
    R16(0xa4080028) = (R16(0xa4080028) & 0xfff) | 0xd000;
    R8(0xa413fede) = (R8(0xa413fede) & 15) | 0x50;
    R8(0xa40800e8) = 2;
}

#define KEY_STATE R32(0x8c0a88d4)
#define KEY_COL R8(0x8c0a88d8)
#define KEY_ROW R8(0x8c0a88d9)
#define FIRST_REPEAT R32(0x8c0a88dc)
#define NEXT_REPEAT R32(0x8c0a88e0)
#define KEY_COUNT R32(0x8c0a88e4)
#define HANDLED R32(0x8c21c1ac)

enum { KEY_PRESS = 0x10000, KEY_SCAN = 0x100000, PEN = 0x100 };

#define TMU1_COUNT R32(0x8c21cb4c)
typedef void (*TimerHandler)(void);
#define TMU1_HANDLER (*(TimerHandler volatile *)0x8c21cb50)

static void init_tmu1(void) {
    TMU1_COUNT = 0;
    TMU1_HANDLER = NULL;
    R32(0xa4490014) = 0xd6e0;
    R32(0xa4490018) = 0xd6e0;
    R16(0xa449001c) = 0x23;
    R16(0xa4080000) = (R16(0xa4080000) & 0xf0ff) | 0x800;
    R8(0xa40800d0) = 0x20;
}

// 0x800999a8: defer callbacks out of interrupt context via mailbox 3.
static void tmu1_irq(void) {
    R16(0xa449001c) &= ~0x100;
    ++TMU1_COUNT;
    void *p;
    if (TMU1_HANDLER && ipget_mpf(3, &p) == 0) {
        Message *m = p;
        m->next = NULL;
        m->priority = 6;
        m->source = 100;
        CHECK(isnd_mbx(3, m) == 0);
    }
}

void device_irq(unsigned event) {
    switch (event) {
    case 0x420:
        tmu1_irq();
        break;
    case 0xbe0:
        R8(0xa4080094) = 0x80;
        R16(0xa44b0014) |= 0x7f;
        iset_flg(1, KEY_PRESS);
        HANDLED = 1;
        break;
    case 0x700:
        R8(0xa408008c) = 0x10;
        iset_flg(1, PEN);
        HANDLED = 1;
        break;
    case 0xaa0:
        R8(0xa413fede) &= 0x7f;
        break;
    default:
        panic();
    }
}

// 0x800450ba -> 0x80045940. Interrupt callers cannot trap or wait.
void cyclic(void) {
    void *block;
    if (ipget_mpf(6, &block) == 0) {
        Message *m = block;
        m->next = NULL;
        m->priority = 5;
        m->reserved = 0;
        m->source = -1;
        m->destination = 2;
        m->type = 5;
        m->pool = 6;
        CHECK(isnd_mbx(2, m) == 0);
    }
    HANDLED = 1;
}

static Message *receive(int id) {
    Message *m;
    CHECK(trcv_mbx(id, &m, TMO_FEVR) == E_OK);
    return m;
}

// Fixed IDs from casio_task_create. Use the first unreserved slot for RESET.
enum { ALERT = 9, MENU = 8, RESET = 10, STARTUP = 0x20003 };

#define MANAGER_STATE R32(0x8c0a5958)
static Message startup;

static void reset_entry(void) {
    trace("RESET startup\n");
    startup.priority = 6;
    startup.type = STARTUP;
    startup.destination = 1;
    startup.source = 4;
    startup.payload[1] = RESET;
    startup.payload[7] = startup.source;
    CHECK(snd_mbx(1, &startup) == 0);
}

static void alert_entry(void) {
    for (;;) {
        Message *m = receive(6);
        if (m->pool) {
            CHECK(rel_mpf(m->pool, m) == 0);
        }
    }
}

static void menu_entry(void);

static void run_manager(void) {
    R16(0x8c0a67fc) = R16(0x8c0a67fe) = 0;
    R32(0x8c0a6e40) = R32(0x8c0a6e38) = R32(0x8c0a6e48) = 0;
    R16(0x8c0a6c24) = R16(0x8c0a6a10) = 0;
    R32(0x8c0a6e3c) = 0x8c0a645c;
    R32(0x8c0a6e44) = 0;
    MANAGER_STATE = 4;
    CHECK(cre_tsk(ALERT, 5, alert_entry) == 0);
    CHECK(cre_tsk(RESET, 7, reset_entry) == 0);
    CHECK(act_tsk(ALERT) == 0 && act_tsk(RESET) == 0);
    trace("1 mailbox 1\n");
    for (;;) {
        Message *m = receive(1);
        if (MANAGER_STATE == 4 && m->type == STARTUP && m->payload[1] == RESET) {
            dis_dsp();
            CHECK(cre_tsk(MENU, 6, menu_entry) == 0);
            CHECK(act_tsk(MENU) == 0);
            MANAGER_STATE = 0;
            ena_dsp();
        }
    }
}

static void ini_tsk_02(void) {
    trace("2 mailbox 2\n");
    for (;;) {
        Message *m = receive(2);
        if ((m->type == 5 || m->type == 0x10) && MANAGER_STATE == 0) {
            m->destination = 5;
            CHECK(snd_mbx(5, m) == 0);
        } else if (m->pool) {
            CHECK(rel_mpf(m->pool, m) == 0);
        }
    }
}

// The recovered PVOS route now feeds the diagnostic presentation manager.
#ifdef RUSH_HH3
/* Task 8 receives the *original* PVOS mailbox input packets. The HH3
 * application runs separately in task 11; all PEG widgets stay dormant. */
static void hh3_application(void) { firmware_main(); }
static void menu_entry(void) {
    CHECK(cre_tsk(11,7,hh3_application)==E_OK);
    CHECK(act_tsk(11)==E_OK);
    trace("RUSH: HH3 task 11 active; native input task 8\n");
    for (;;) {
        Message *m=receive(5);
        CHECK(m->destination==5);
        if(m->type==0x10 && m->source==4)
            rush_hh3_key(m->payload[1]>>16,m->payload[0]&65535u);
        if(m->type==0x10 && m->source==3)
            rush_hh3_touch(m->payload[0],&m->payload[3]);
        if(m->pool)CHECK(rel_mpf(m->pool,m)==E_OK);
    }
}
#else
static void menu_entry(void) {
    peg_desktop_init();
    trace("MMENU mailbox 5\n");
    for (;;) {
        Message *m = receive(5);
        CHECK(m->destination == 5);
        if (m->type == 5 && m->source == -1 && m->pool == 6) {
            peg_desktop_tick();
            trace("8 cyclic\n");
        }
        if (m->type == 0x10 && m->source == 3) {
            peg_desktop_pen(m->payload[3] >> 16, m->payload[3] & 0xffff,
                            m->payload[0] == 0x10001);
            trace(m->payload[0] == 0x10001 ? "8 pen down\n" : "8 pen up\n");
        }
        if (m->type == 0x10 && m->source == 4) {
            peg_desktop_key(m->payload[1] >> 16, m->payload[0] & 0xffff);
            const char *action = m->payload[0] == 0x20001   ? "down"
                                 : m->payload[0] == 0x20002 ? "repeat"
                                                            : "up";
            trace("8 key ");
            trace(action);
            trace(" ");
            for (int i = 28; i >= 16; i -= 4) {
                R8(0xa441000c) = "0123456789abcdef"[(m->payload[1] >> i) & 15];
            }
            trace("\n");
        }
        if (m->pool) {
            CHECK(rel_mpf(m->pool, m) == 0);
        }
    }
}

#endif

#define ICDR R8(0xa4470000)
#define ICCR R8(0xa4470004)
#define ICSR R8(0xa4470008)
#define ICIC R8(0xa447000c)

static int i2c_wait(int mask, int goal) {
    unsigned since = ticks;
    while ((ICSR & mask) != goal) {
        if ((ICSR & 4) || ticks - since >= 20) {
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

static Message *input_packet(int source, unsigned direction) {
    void *p;
    CHECK(tget_mpf(2, &p, TMO_FEVR) == 0);
    Message *m = p;
    m->priority = 6;
    m->reserved = 0;
    m->source = source;
    m->destination = 2;
    m->type = 0x10;
    m->pool = 2;
    m->payload[0] = direction;
    for (int i = 1; i < 13; i++) {
        m->payload[i] = 0;
    }
    return m;
}

static void ini_tsk_03(void) {
    trace("3 pen wait\n");
    R16(0xa4080004) = (R16(0xa4080004) & 0xff0f) | 0xc0;
    for (;;) {
        unsigned bits;
        R8(0xa40800cc) = 0x10;
        CHECK(twai_flg(1, PEN, 1, &bits, TMO_FEVR) == 0);
        uint16_t adc[8];
        int ok = touch_sample(adc);
        ICCR = 0;
        if (!ok) {
            trace("3 I2C error\n");
            continue;
        }
        Message *m = input_packet(3, adc[2] ? 0x10001 : 0x10003);
        for (int i = 0; i < 4; i++) {
            m->payload[i + 3] = ((unsigned)adc[2 * i] << 16) | adc[2 * i + 1];
        }
        CHECK(snd_mbx(2, m) == 0);
    }
}

// Matrix translation at 0x8066cc3c. The following words are unrelated data.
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

// 0x800709ea scans adjacent low/high rows in parallel.
static unsigned scan(void) {
    uint16_t rows[6];
    CHECK(twai_sem(4, -1) == 0);
    for (int i = 0; i < 6; i++) {
        rows[i] = R16(0xa44b0000u + 2 * i);
    }
    CHECK(sig_sem(4) == 0);
    unsigned count = 0;
    for (int i = 0; i < 6; i++) {
        for (int c = 0; c < 8; c++) {
            for (int j = 0; j < 2; j++) {
                if (rows[i] & (1u << (c + j * 8))) {
                    if (!count && !KEY_STATE) {
                        KEY_COL = c;
                        KEY_ROW = 2 * i + j;
                    }
                    count++;
                }
            }
        }
    }
    if (KEY_STATE) {
#ifdef RUSH_HH3
        trace("RUSH: key scan active\n");
#endif
        return (rows[KEY_ROW / 2] >> (KEY_COL + 8 * (KEY_ROW & 1))) & 1;
    }
    return count;
}

static void send_key(unsigned direction) {
#ifdef RUSH_HH3
    trace(direction==1 ? "RUSH: KEY DOWN\n" : direction==2 ? "RUSH: KEY HOLD\n" : "RUSH: KEY UP\n");
#endif
    Message *m = input_packet(4, 0x20000 | direction);
    m->payload[1] = (unsigned)keymap[KEY_ROW][KEY_COL] << 16;
    CHECK(snd_mbx(2, m) == 0);
}

static void ini_tsk_04(void) {
    KEY_STATE = 0;
    FIRST_REPEAT = 20;
    NEXT_REPEAT = 8;
    R16(0xa4080014) = (R16(0xa4080014) & 0xfff) | 0xc000;
    trace("4 key wait\n");
    for (;;) {
        unsigned bits;
        R16(0xa44b0014) |= 0x7f;
        R8(0xa40800d4) = 0x80;
        CHECK(twai_flg(1, KEY_PRESS, 1, &bits, -1) == 0);
        if (scan() != 1) {
            continue;
        }
        KEY_STATE = 1;
        KEY_COUNT = FIRST_REPEAT;
        send_key(1);
        for (;;) {
            CHECK(twai_flg(1, KEY_SCAN | 0x20000000, 1, &bits, -1) == 0);
            if (!scan()) {
                break;
            }
            if (--KEY_COUNT == 0) {
                KEY_STATE = 2;
                send_key(2);
                KEY_COUNT = NEXT_REPEAT;
            }
        }
        send_key(3);
        KEY_STATE = 0;
    }
}

typedef struct {
    int state, mbx, first, repeat;
    Message *notice;
    int remaining, interval;
} TimerSlot;

_Static_assert(sizeof(TimerSlot) == 28, "PVOS slot");
static TimerSlot *const slots = (TimerSlot *)0x8c0a8070;
static Message *const notices = (Message *)0x8c0a8150;

static void reset_slot(int i) {
    TimerSlot *s = &slots[i];
    s->state = 2;
    s->mbx = s->first = s->repeat = s->remaining = s->interval = 0;
    s->notice = &notices[i];
}

// Task 5 commands at 0x80099b0c. The caller owns the result at +12.
static int timer_command(int cmd, int arg, int first, int repeat) {
    if (cmd == 1 || cmd == 6 || cmd == 8) {
        int begin = cmd == 1 ? 4 : cmd == 6 ? 0 : 3;
        int end = cmd == 1 ? 8 : cmd == 6 ? 3 : 4;
        for (int i = begin; i < end; i++) {
            TimerSlot *s = &slots[i];
            if (cmd != 8 && s->state != 2) {
                continue;
            }
            s->mbx = arg;
            s->first = first;
            s->repeat = repeat;
            s->state = 1;
            Message *m = s->notice;
            m->next = NULL;
            m->priority = 6;
            m->reserved = 0;
            m->source = 5;
            m->destination = arg;
            m->type = 9;
            m->pool = 0;
            m->payload[0] = i + 1;
            m->payload[1] = m->payload[2] = m->payload[3] = 0;
            return i + 1;
        }
        return -1;
    }
    if (arg < 1 || arg > 8) {
        return -1;
    }
    TimerSlot *s = &slots[arg - 1];
    switch (cmd) {
    case 2:
        if (s->notice->payload[2]) {
            return -1;
        }
        reset_slot(arg - 1);
        break;
    case 3:
        s->remaining = s->first;
        s->interval = s->repeat;
        s->state = 3;
        R8(0xa4490004) |= 2;
        s->notice->payload[1] = s->notice->payload[3] = 0;
        break;
    case 4:
        s->state = 4;
        s->remaining = s->interval = 0;
        break;
    default:
        return -1;
    }
    return 0;
}

static void ini_tsk_05(void) {
    init_tmu1();
    for (int i = 0; i < 8; i++) {
        reset_slot(i);
    }
    trace("5 mailbox 3\n");
    for (;;) {
        Message *m = receive(3);
        if (m->source == 100) {
            TimerHandler handler = TMU1_HANDLER;
            if (handler) {
                handler();
            }
        } else {
            m->destination = timer_command(m->source, m->type, m->pool, m->payload[0]);
        }
        CHECK(rel_mpf(3, m) == 0);
    }
}

#ifdef SERVICE_TEST
// Task 6 is below task 5, so a send completes the command before we resume.
static void command(int op, int arg, int slot, int state) {
    void *p;
    CHECK(tget_mpf(3, &p, 0) == 0);
    Message *m = p;
    m->priority = 6;
    m->source = op;
    m->type = arg;
    m->pool = 7;
    m->payload[0] = 11;
    CHECK(snd_mbx(3, m) == 0);
    CHECK(slots[slot - 1].state == state);
}

static void callback(void) {
    TMU1_HANDLER = NULL;
    CHECK(syscb.current_tcb == (uintptr_t)&tasks[5] && TMU1_COUNT > 0);
    CHECK(set_flg(5, 1) == 0);
}

static void check_timers(void) {
    TMU1_HANDLER = callback;
    command(6, 2, 1, 1);
    command(1, 2, 5, 1);
    command(8, 2, 4, 1);
    command(3, 5, 5, 3);
    CHECK(slots[4].remaining == 7 && slots[4].interval == 11);
    CHECK(notices[4].source == 5 && notices[4].type == 9 && notices[4].payload[0] == 5);
    unsigned flags;
    CHECK(twai_flg(5, 1, 1, &flags, 800 * TICK_UNITS) == 0);
    command(4, 5, 5, 4);
    command(2, 5, 5, 2);
    for (int i = 0; i < 20; i++) {
        command(1, 2, 5, 1);
        command(2, 5, 5, 2);
    }
    trace("5 commands passed\n");
}
#endif

static void ini_tsk_06(void) {
#ifdef SERVICE_TEST
    check_timers();
#endif
    trace("6 standby\n");
    for (;;) {
        dis_dsp();
        if (!R16(0xa44b0010)) {
            R16(0xa44b0010) = 0x200;
        }
        ena_dsp();
        __asm__ volatile("sleep");
    }
}

// Use TMU ticks until the RTC reservation service is available.
void timer_tick(void) {
    static unsigned divider;
    if (++divider == 16) {
        divider = 0;
        if (KEY_STATE) {
#ifdef RUSH_HH3
            /* The ClassPad PVOS release scan is timer-backed. */
            trace("RUSH: timer key rescan\n");
#endif
            iset_flg(1, KEY_SCAN);
        }
    }
}
