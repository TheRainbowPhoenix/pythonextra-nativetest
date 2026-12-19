/* Identical test sequence linked into each unmodified kernel. */
#include "kernel.h"
#include <stdint.h>
#define U8(a) (*(volatile uint8_t *)(a))
#define U16(a) (*(volatile uint16_t *)(a))
#define U32(a) (*(volatile uint32_t *)(a))

static void serial_init(void) {
    U16(0xa4410008) = 0;
    U16(0xa4410018) = 6;
    U16(0xa4410000) = 0;
    U8(0xa4410004) = 12;
    U16(0xa4410018) = 0;
    U16(0xa4410008) = 0x20;
}

void trace(const char *s) {
    while (*s) {
        while ((U16(0xa441001c) >> 8) >= 16) {
        }
        U8(0xa441000c) = *s++;
    }
}

static void emit(const char *name, int value) {
    char buf[10];
    for (int i = 0; i < 8; i++)
        buf[i] = "0123456789abcdef"[((unsigned)value >> (28 - i * 4)) & 15];
    buf[8] = '\n';
    buf[9] = 0;
    trace("K ");
    trace(name);
    trace(" ");
    trace(buf);
}

#define OBS(name, expr) emit(#name, (expr))
static void suite(void);
static volatile int stage, rc;
static volatile unsigned elapsed;
static int child, flag = 1, box = 16, copybox = 1, pool = 1;
static unsigned bits;
#ifdef RUSH
#define TARGET "rush"
#define NOW ticks
#define DELAY (6 * TICK_UNITS)
#define ANY 1
#define ALL 0
#define WAIT(mask, mode, t) twai_flg(flag, mask, mode, &bits, t)
#define SET(mask) set_flg(flag, mask)
#define POST(p) snd_mbx(box, p)
#define TAKE(t) trcv_mbx(box, &received, t)
#define SEND(p, n) psnd_mbf(copybox, p, n)
#define READ() prcv_mbf(copybox, dst)
#define ALLOC(i, n) pget_mpl(pool, n, &ptr[i])
#define RELEASE(i) rel_mpl(pool, ptr[i])
#define START() act_tsk(child)
#define CANCEL() rel_wai(child)
static Message first = {.priority = 1}, second = {.priority = 1}, *received;
static uint32_t stacks[2][512] __attribute__((aligned(8)));
static volatile unsigned cycles, alarm_value, overrun_id, exceptions;

void cyclic(void) {
    if (sns_ctx())
        cycles++;
}

static void alarm_probe(unsigned tag) {
    if (sns_ctx())
        alarm_value = tag;
}

static void budget_probe(int id, unsigned info) {
    if (sns_ctx() && !info)
        overrun_id = id;
}

static void exception_probe(unsigned pattern, unsigned info) {
    if (!sns_ctx() && sns_tex() && !info)
        exceptions |= pattern;
}

static void rush_extensions(void) {
    void *a = 0, *b = 0, *c = 0;
    OBS(fixed_create, cre_mpf(16, 0, 2, 32));
    OBS(fixed_distinct, tget_mpf(16, &a, 0) == 0 && tget_mpf(16, &b, 0) == 0 && a != b);
    OBS(fixed_full, tget_mpf(16, &c, 0));
    OBS(fixed_reuse, rel_mpf(16, a) == 0 && tget_mpf(16, &c, 0) == 0 && c == a);
    OBS(fixed_delete, del_mpf(16));
    OBS(fixed_absent, tget_mpf(16, &a, 0));
    OBS(tex_register, def_tex(0, 0, exception_probe));
    OBS(tex_deferred, ras_tex(0, 1) == 0 && ras_tex(0, 2) == 0 && !exceptions);
    unsigned status = 0, pending = 0;
    OBS(tex_pattern, ref_tex(0, &status, &pending) == 0 && status == TTEX_DIS && pending == 3);
    OBS(tex_deliver, ena_tex() == 0 && exceptions == 3 && !sns_tex());
    OBS(tex_disable, dis_tex() == 0 && sns_tex());
    OBS(tex_remove, def_tex(0, 0, 0));
    OBS(alarm_create, cre_alm(1, alarm_probe, 42));
    OBS(alarm_duplicate, cre_alm(1, alarm_probe, 42));
    OBS(alarm_cancel, sta_alm(1, 20 * TICK_UNITS) == 0 && stp_alm(1) == 0 &&
                          dly_tsk(25 * TICK_UNITS) == 0 && !alarm_value);
    OBS(alarm_fire,
        sta_alm(1, 2 * TICK_UNITS) == 0 && dly_tsk(5 * TICK_UNITS) == 0 && alarm_value == 42);
    OBS(budget_define, def_ovr(budget_probe));
    OBS(budget_begin, sta_ovr(0, 3 * TICK_UNITS));
    unsigned begin = ticks;
    while (!overrun_id && ticks - begin < 30)
        __asm__ volatile("nop");
    OBS(budget_handler, overrun_id);
    OverrunCB state;
    OBS(budget_expire, ref_ovr(0, &state) == 0 && !state.status && !state.remaining);
    OBS(cycle_start, sta_cyc(1));
    OBS(cycle_fire, dly_tsk(510 * TICK_UNITS) == 0 && cycles > 0);
    OBS(cycle_stop, stp_cyc(1));
    unsigned stopped = cycles;
    OBS(cycle_quiet, dly_tsk(510 * TICK_UNITS) == 0 && cycles == stopped);
    OBS(irq_reserved, def_inh(0x400, 0));
    OBS(irq_invalid, def_inh(0x401, 0));
}

void timer_tick(void) {}

void panic(void) {
    trace("PANIC\n");
    for (;;) {
    }
}

static void idle(void) {
    for (;;)
        __asm__ volatile("sleep");
}

void cpuini(void) {
    serial_init();
    idle_tcb.entry = idle;
    idle_tcb.initial = 255;
    idle_tcb.stack_limit = stacks[0];
    tasks[1].entry = suite;
    tasks[1].initial = 3;
    tasks[1].stack_limit = stacks[1];
    kernel_init();
    U8(0xa4490004) = 0;
    U32(0xa4490008) = 244;
    U32(0xa449000c) = 244;
    U16(0xa4490010) = 0x23;
    U16(0xa4080000) = 0xd000;
    U8(0xa40800d0) = 0x10;
    U8(0xa4490004) = 1;
}
#else
#define TARGET "citron"
#define NOW GET_TIM()
#define DELAY 6
#define ANY 0
#define ALL ALL_BITS
#define WAIT(mask, mode, t) WAI_EVF(flag, mode, mask, t, &bits)
#define SET(mask) SET_EVF(flag, OR_SET, mask, &previous)
#define POST(p) SND_MSG(box, 4, p)
#define TAKE(t) REL_MSG(box, t, &size, &received)
#define SEND(p, n) SND_MSG(copybox, n, p)
#define READ() REM_MSG(copybox, 8, dst, 0, &size)
#define ALLOC(i, n) ALC_MEM(n, pool, 0, &block[i], &ptr[i])
#define RELEASE(i) FRE_MEM(block[i], ptr[i])
#define START() STA_TSK(child)
#define CANCEL() WUP_TSK(child)
static unsigned previous;
static int first, second, size, block[3];
static void *received;

int terminal(void) {
    int id;
    serial_init();
    timer_init();
    if (CRE_TSK(1, suite, 1, 0, &id) || STA_TSK(id))
        return 1;
    dispatch();
    return 0;
}
#endif
static void waiter(void) {
    stage = 1;
    rc = TAKE(-1);
    stage = 2;
    unsigned begin = NOW;
    rc = TAKE(DELAY);
    elapsed = NOW - begin;
    stage = 3;
    rc = TAKE(-1);
    stage = 4;
#ifdef RUSH
    rc = tslp_tsk(-1);
#else
    rc = SLP_TSK();
#endif
    stage = 5;
}

static void suite(void) {
    trace("BEGIN " TARGET "\n");
#ifndef RUSH
    OBS(flag_create, CRE_EVF(10, &flag));
#endif
    OBS(flag_bad_time, WAIT(1, ANY, -2));
    OBS(flag_empty, WAIT(1, ANY, 0));
    OBS(flag_zero, WAIT(0, ANY, 0));
    OBS(flag_set, SET(5));
    OBS(flag_any, WAIT(1, ANY, 0));
    OBS(flag_pattern, bits);
    OBS(flag_clear, WAIT(4, ANY, 0));
    SET(1);
    OBS(flag_partial, WAIT(3, ALL, 0));
    OBS(flag_after_miss, WAIT(1, ANY, 0));
    SET(3);
    OBS(flag_all, WAIT(3, ALL, 0));
    OBS(flag_timeout, WAIT(8, ANY, DELAY));
#ifdef RUSH
    OBS(box_create, cre_mbx(box, 0, 0));
    OBS(copy_create, cre_mbf(copybox, 0, 8, 16));
#else
    OBS(box_create, CRE_MBX(11, 4, 2, LOCATE, &box));
    OBS(copy_create, CRE_MBX(12, 8, 2, MOVE, &copybox));
#endif
    OBS(box_bad_time, TAKE(-2));
    OBS(box_empty, TAKE(0));
    OBS(box_send, POST(&first));
    OBS(box_next, POST(&second));
    OBS(box_fifo, TAKE(0) == 0 && received == &first);
    OBS(box_identity, TAKE(0) == 0 && received == &second);
    OBS(box_drained, TAKE(0));
    OBS(box_timeout, TAKE(DELAY));
    char data[9] = "abc", dst[8] = {0};
    OBS(copy_empty, READ());
    OBS(copy_oversize, SEND(data, 9));
    OBS(copy_send, SEND(data, 3));
    data[0] = 'X';
    OBS(copy_next, SEND("defg", 4));
    OBS(copy_full, SEND("z", 1));
    OBS(copy_read, READ());
    OBS(copy_isolation, dst[0] == 'a' && dst[1] == 'b' && dst[2] == 'c');
    OBS(copy_wrap, SEND("z", 1));
    OBS(copy_read2, READ());
    OBS(copy_fifo, dst[0] == 'd' && dst[3] == 'g');
    OBS(copy_read3, READ());
    OBS(copy_tail, dst[0] == 'z');
    OBS(copy_drained, READ());
    void *ptr[3] = {0};
#ifdef RUSH
    OBS(pool_create, cre_mpl(pool, 0, 512));
#else
    OBS(pool_create, CRE_MPL(13, 512, 0, 256, &pool));
#endif
    OBS(pool_first, ALLOC(0, 200));
    OBS(pool_next, ALLOC(1, 200));
    OBS(pool_distinct, ptr[0] && ptr[1] && ptr[0] != ptr[1]);
    OBS(pool_full, ALLOC(2, 200));
    OBS(pool_free, RELEASE(0));
    OBS(pool_free2, RELEASE(1));
    OBS(pool_merge, ALLOC(2, 450));
    OBS(pool_release, RELEASE(2));
#ifdef RUSH
    rush_extensions();
    OBS(ctx_lock, dis_dsp());
    OBS(ctx_wait, tslp_tsk(1));
    OBS(ctx_unlock, ena_dsp());
    OBS(wake_queue, wup_tsk(1));
    OBS(wake_take, tslp_tsk(0));
    OBS(wake_empty, tslp_tsk(0));
    OBS(sem_acquire, twai_sem(2, 0));
    OBS(sem_empty, twai_sem(2, 0));
    OBS(sem_signal, sig_sem(2));
    OBS(sem_overflow, sig_sem(2));
    uint32_t word = 0;
    OBS(queue_create, cre_dtq(1, 0, 2));
    OBS(queue_write, psnd_dtq(1, 11) == 0 && psnd_dtq(1, 22) == 0);
    OBS(queue_full, psnd_dtq(1, 33));
    OBS(queue_fifo,
        prcv_dtq(1, &word) == 0 && word == 11 && prcv_dtq(1, &word) == 0 && word == 22);
    OBS(queue_empty, prcv_dtq(1, &word));
    OBS(mutex_create, cre_mtx(1, 0));
    OBS(mutex_lock, ploc_mtx(1));
    OBS(mutex_recursive, ploc_mtx(1));
    OBS(mutex_release, unl_mtx(1));
    OBS(mutex_unowned, unl_mtx(1));
    child = 9;
    OBS(task_create, cre_tsk(child, 1, waiter));
#else
    int id, count, mode, largest, total;
    OBS(flag_lookup, GET_EID(10, &id) == 0 && id == flag);
    OBS(pool_lookup, GET_MID(13, &id) == 0 && id == pool);
    OBS(pool_size, ALC_MEM(1, pool, 0, &block[0], &ptr[0]) == 0 &&
                       GET_MBS(block[0], ptr[0], &size) == 0 && size == 256);
    OBS(pool_return, RELEASE(0));
    OBS(pool_status, REF_MRA(pool, &largest, &total) == 0 && largest == 512 && total == 512);
    OBS(pool_delete, DEL_MPL(pool));
    OBS(pool_absent, GET_MID(13, &id));
    OBS(name_lookup, GET_BID(11, &id) == 0 && id == box);
    OBS(name_duplicate, CRE_MBX(11, 4, 2, LOCATE, &id));
    OBS(box_status, REF_MBX(box, &count, &mode) == 0 && !count && mode == LOCATE);
    OBS(box_wrong_mode, REM_MSG(box, 8, dst, 0, &size));
    OBS(flag_replace, SET_EVF(flag, REPLACE, 7, &previous));
    OBS(flag_xor, SET_EVF(flag, XOR_SET, 2, &previous) == 0 && previous == 7);
    OBS(flag_keep, WAI_EVF(flag, KEEP, 1, 0, &bits) == 0 && bits == 5);
    OBS(flag_reuse, WAIT(4, ANY, 0) == 0 && bits == 5);
    OBS(flag_delete, DEL_EVF(flag));
    OBS(flag_absent, GET_EID(10, &id));
    OBS(task_create, CRE_TSK(2, waiter, 0, 0, &child));
#endif
#ifndef RUSH
    OBS(task_lookup, GET_TID(2, &id) == 0 && id == child);
#endif
    OBS(task_start, START());
    OBS(task_priority, stage);
    unsigned start = NOW;
    int cancel = CANCEL();
    int after = stage, result = rc;
    while (stage == 2 && (unsigned)(NOW - start) < 100)
        __asm__ volatile("nop");
    OBS(task_cancel, cancel);
    OBS(task_resume, after);
    OBS(task_reason, result);
    OBS(task_preempt, stage);
    OBS(task_timeout, rc);
    OBS(task_clock, elapsed >= 6);
    OBS(task_deliver, POST(&first));
    OBS(task_sleep, stage);
    OBS(task_payload, rc == 0 && received == &first);
#ifndef RUSH
    OBS(task_wake, WUP_TSK(child));
#else
    OBS(task_wake, wup_tsk(child));
#endif
    OBS(task_awake, stage == 5 && rc == 0);
#ifndef RUSH
    OBS(task_delete, DEL_TSK(child));
    unsigned tick = GET_TIM();
    OBS(task_delay, WAI_TSK(3));
    OBS(task_elapsed, (unsigned)(GET_TIM() - tick) >= 3);
    SET_TIM(1234);
    OBS(clock_set, (unsigned)(GET_TIM() - 1234) < 20);
#endif
    OBS(box_pending, POST(&second));
#ifdef RUSH
    OBS(box_delete, del_mbx(box));
#else
    OBS(box_delete, DEL_MBX(box));
    OBS(box_drain, TAKE(0) == 0 && received == &second && DEL_MBX(box) == 0);
#endif
    trace("END " TARGET "\n");
    for (;;)
        __asm__ volatile("sleep");
}
