// One application task above the kernel. No PVOS drivers or application manager.
#include "kernel.h"

#define R8(a) (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
#define SCR R16(0xa4410008)
#define FDR R16(0xa441001c)
#define USB_STATUS R16(0xa4d80040)
#define USB_ENABLE R16(0xa4d80030)

enum { TMU2 = 0x440, USB0 = 0xa20, SCIF = 0xc00, CMT = 0xf00 };

static uint32_t stacks[2][512] __attribute__((aligned(8)));

static struct {
    unsigned event, status, data;
} queue[32];

static volatile unsigned producer, consumer;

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

static void hex(unsigned v) {
    for (int i = 12; i >= 0; i -= 4) {
        put("0123456789abcdef"[(v >> i) & 15]);
    }
}

void panic(void) {
    trace("FAIL\n");
    for (;;) {
        __asm__ volatile("sleep");
    }
}

static void idle(void) {
    for (;;) {
        __asm__ volatile("sleep");
    }
}

void cyclic(void) {
}

void timer_tick(void) {
}

// Only the masked interrupt side produces. Serial formatting runs in task context.
static void post(unsigned event, unsigned status, unsigned data) {
    CHECK(producer - consumer < 32);
    unsigned i = producer & 31;
    queue[i].event = event;
    queue[i].status = status;
    queue[i].data = data;
    __asm__ volatile("" ::: "memory");
    producer++;
    CHECK(iset_flg(4, 1) == E_OK);
}

static void handler(unsigned event) {
    int id;
    CHECK(sns_ctx() && get_tid(&id) == 0 && !id);
    CHECK(tslp_tsk(1) == E_CTX && def_inh(event, NULL) == E_CTX);
    switch (event) {
    case SCIF: {
        unsigned status = R16(0xa4410010);
        if (SCR & 0x80) {
            SCR &= ~0x80;
            post(event, status, 0x100);
        }
        while (FDR & 31) {
            post(event, status, R8(0xa4410014));
        }
        R16(0xa4410010) = 0;
        break;
    }
    case USB0: {
        unsigned status = USB_STATUS;
        unsigned req = R16(0xa4d80054);
        USB_STATUS = (uint16_t)~(status & 0x9808);
        if (status & 0x800) {
            // EP0 device GET_STATUS. Stall requests outside this diagnostic subset.
            if (req == 0x80 && !R16(0xa4d80056) && !R16(0xa4d80058) && R16(0xa4d8005a) == 2) {
                R16(0xa4d80020) = 0x20;
                R8(0xa4d80014) = 0;
                R8(0xa4d80014) = 0;
                R16(0xa4d80022) = 0x8000;
                R16(0xa4d80060) = 5;
            } else {
                R16(0xa4d80060) = 6;
            }
        }
        post(event, status, req);
        break;
    }
    case TMU2: {
        unsigned status = R16(0xa4490028);
        R8(0xa4490004) &= ~4;
        R16(0xa4490028) = 3;
        post(event, status, 0);
        break;
    }
    case CMT: {
        unsigned status = R16(0xa44a0060);
        R16(0xa44a0000) = 0;
        R16(0xa44a0060) = 0;
        post(event, status, 0);
        break;
    }
    default:
        panic();
    }
}

static void monitor(void) {
    int id;
    CHECK(!sns_ctx() && get_tid(&id) == 0 && id == 1);
    trace("[task 1] dispatch OK, enabling IRQ sources\n");
    R16(0xa4080018) = 0xc000;
    R8(0xa40800d4) = 1;
    SCR = 0xf0; // RX, TX and one initial TX-empty interrupt
    R16(0xa4080014) = 0x98;
    R8(0xa40800e4) = 0x12;
    R16(0xa4d8005e) = 64;
    R16(0xa4d80000) = 0x11;
    USB_ENABLE = 0x9800;
    R32(0xa4490020) = 1000;
    R32(0xa4490024) = 1000;
    R16(0xa4490028) = 0x23;
    R8(0xa4490004) |= 4;
    R16(0xa44a0060) = 0x20;
    R32(0xa44a0068) = 0xffffffff;
    R32(0xa44a0064) = 0;
    R16(0xa44a0000) = 0x20;
    trace("[ready] waiting on flag 4 for interrupt messages\n");
    for (;;) {
        unsigned bits;
        int r = twai_flg(4, 1, 1, &bits, 500 * TICK_UNITS);
        if (r == E_TMOUT) {
            trace("[alive] TMU0 ticks=");
            hex(ticks);
            trace("\n");
            continue;
        }
        CHECK(r == 0);
        while (consumer != producer) {
            unsigned i = consumer & 31;
            unsigned event = queue[i].event, status = queue[i].status, data = queue[i].data;
            __asm__ volatile("" ::: "memory");
            consumer++;
            trace("[irq] event=");
            hex(event);
            trace(" status=");
            hex(status);
            if (event == USB0) {
                if (status & 0x8000) {
                    trace(status & 0x80 ? " USB attach" : " USB detach");
                }
                if (status & 0x1000) {
                    trace(" USB state");
                }
                if (status & 0x800) {
                    trace(" USB setup=");
                    hex(data);
                }
            } else if (event == SCIF) {
                if (data == 0x100) {
                    trace(" SCIF TX empty");
                } else {
                    trace(" SCIF RX=");
                    hex(data);
                }
            } else if (event == CMT) {
                CHECK(status & 0x8000);
                trace(" CMT compare");
            } else {
                CHECK(status & 0x100);
                trace(" TMU2 underflow");
            }
            trace(" count=");
            hex(interrupt_count(event));
            trace("\n");
        }
    }
}

void cpuini(void) {
    SCR = 0;
    R16(0xa4410018) = 6;
    R16(0xa4410000) = 0;
    R8(0xa4410004) = 12;
    R16(0xa4410018) = 0;
    SCR = 0x20;
    trace("[boot] SH4 VBR installed, SCIF FIFO online\n");
    idle_tcb.entry = idle;
    idle_tcb.initial = 255;
    tasks[1].entry = monitor;
    tasks[1].initial = 3;
    for (int i = 0; i < 2; i++) {
        (i ? &tasks[i] : &idle_tcb)->stack_limit = stacks[i];
    }
    kernel_init();
    trace("[kernel] idle + monitor, 2048 bytes per stack\n");
    CHECK(def_inh(0x401, handler) == E_PAR && def_inh(0x400, handler) == E_PAR);
    CHECK(def_inh(SCIF, handler) == 0 && def_inh(USB0, handler) == 0);
    CHECK(def_inh(CMT, handler) == 0 && def_inh(TMU2, handler) == 0);
    trace("[vectors] 0400 TMU0 0440 TMU2 0a20 USB0 0c00 SCIF 0f00 CMT\n");
    R8(0xa4490004) = 0;
    R32(0xa4490008) = 244;
    R32(0xa449000c) = 244;
    R16(0xa4490010) = 0x23;
    R16(0xa4080000) = 0xd0a0;
    R8(0xa40800d0) = 0x50;
    R8(0xa4490004) = 1;
}
