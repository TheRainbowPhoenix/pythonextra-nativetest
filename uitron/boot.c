#include "kernel.h"
#define R8(a) (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))

void trace(const char *s) {
#ifdef PEG_SCIF
    extern int os_serial_isopen(void);
    if (os_serial_isopen()) {
        return;
    }
#endif
    while (*s) {
        R8(0xa441000c) = *s++;
    }
}

void panic(void) {
    trace("FAIL\n");
    for (;;) {
        __asm__ volatile("sleep");
    }
}

static uint32_t stacks[7][512] __attribute__((aligned(8)));

static void idle(void) {
    for (;;) {
        __asm__ volatile("sleep");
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

static void run_manager(void);

static void ini_tsk_01(void) {
    key_init();
#ifdef SELFTEST
    CHECK(act_tsk(7) == E_NOEXS && act_tsk(NTASK + 1) == E_ID && wup_tsk(2) == E_OBJ);
#endif
    for (int i = 2; i <= 6; i++) {
        CHECK(act_tsk(i) == 0);
    }
    CHECK(sta_cyc(1) == 0);
    run_manager();
}
#ifdef SELFTEST
#include "selftest.inc"
#else
#include "pvos.inc"
#endif
void cpuini(void) {
    trace("cpuini\n");
    trace("[boot] SH4 big endian, BSS cleared, VBR installed\n");

    static const struct {
        int16_t kind, id;
        unsigned attr, exinf;
        void (*entry)(void);
        uint16_t priority, pad;
        unsigned bytes;
        void *stack;
    } config[] __attribute__((section(".rodata.tasks"), used)) = {
        {-29, 1, 2, 0, ini_tsk_01, 3, 0, 0, NULL},
        {-3, 2, 0, 0, ini_tsk_02, 11, 0, 2048, NULL},
        {-3, 3, 0, 0, ini_tsk_03, 12, 0, 2048, NULL},
        {-3, 4, 0, 0, ini_tsk_04, 12, 0, 2048, NULL},
        {-3, 5, 0, 0, ini_tsk_05, 4, 0, 2048, NULL},
        {-3, 6, 0, 0, ini_tsk_06, 15, 0, 2048, NULL}};

    _Static_assert(sizeof(config) == STATIC_TASKS * 28, "7002 static records");
    idle_tcb.entry = idle;
    idle_tcb.initial = 255;
    idle_tcb.stack_limit = stacks[0];
    for (unsigned i = 0; i < STATIC_TASKS; i++) {
        int id = config[i].id;
        tasks[id].initial = config[i].priority;
        tasks[id].entry = config[i].entry;
        tasks[id].exinf = config[i].exinf;
        tasks[id].stack_limit = stacks[id];
    }
    kernel_init();
#ifndef SELFTEST
    CHECK(def_inh(0x420, device_irq) == 0);
    CHECK(def_inh(0x700, device_irq) == 0);
    CHECK(def_inh(0xaa0, device_irq) == 0);
    CHECK(def_inh(0xbe0, device_irq) == 0);
    trace("[irq] TMU1 420 PINT2 700 RTC aa0 KEYSC be0\n");
    rtc_init();
#endif
    trace("[kernel] 6 static tasks, 9 semaphores, 5 flags, 5 pools\n");
    trace("[kernel] TMU0 400, TRAPA 32, first dispatch to task 1\n");
    trace("objects ready\n");
    R8(0xa4490004) = 0;
    R32(0xa4490008) = 244;
    R32(0xa449000c) = 244;
    R16(0xa4490010) = 0x23;
    R16(0xa4080000) = 0xd000;
    R8(0xa40800d0) = 0x10;
    R8(0xa4490004) = 1;
}
