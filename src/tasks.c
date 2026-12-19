#include "kernel.h"
#include <stdint.h>

/* M6809.ASM DISP/SCH. Four FIFO queues, priority dispatch on TMU0 and TRAPA.
 */
enum { N = 4, DORMANT = 0, READY, RUNNING, WAIT };

typedef struct task {
    uintptr_t *sp;
    void (*entry)(void);
    int name, state, rank, next;
    unsigned slice;
    uintptr_t stack[512] __attribute__((aligned(8)));
} Task;

static Task tasks[N + 1];
static int head[4], tail[4], current;
static uintptr_t *dispatcher;
#include "lock.h"
#define R8(a) (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
extern char vectors[];
extern void timer_tick(void);
unsigned irq_stack[512] __attribute__((aligned(8)));

static inline void trap(void) {
    __asm__ volatile("trapa #32" ::: "memory");
}

void unlock_cpu(unsigned *sr) {
    if (current && !(*sr & 0x100000f0u)) {
        for (int i = 0; i < tasks[current].rank; i++)
            if (head[i]) {
                trap();
                break;
            }
    }
    restore_cpu(*sr);
}

static void enqueue(int id) {
    Task *t = &tasks[id];
    int q = t->rank;
    t->next = 0;
    t->state = READY;
    if (head[q])
        tasks[tail[q]].next = id;
    else
        head[q] = id;
    tail[q] = id;
}

static void run(void) {
    tasks[current].entry();
    lock_cpu();
    tasks[current].state = DORMANT;
    trap();
}

int GET_TID(int name, int *id) {
    LOCK;
    if (!id)
        return BAD_PTR;
    for (int i = 1; i <= N; i++)
        if (name && tasks[i].name == name) {
            *id = i;
            return 0;
        }
    return 30;
}

int CRE_TSK(int name, void (*entry)(void), unsigned level, unsigned priority, int *id) {
    LOCK;
    int old;
    if (!entry || !id)
        return BAD_PTR;
    if (name <= 0 || level > 1 || priority > 1)
        return 63;
    if (!GET_TID(name, &old))
        return DUPLICATE;
    for (int i = 1; i <= N; i++)
        if (!tasks[i].name) {
            tasks[i].name = name;
            tasks[i].entry = entry;
            tasks[i].rank = level * 2 + priority;
            *id = i;
            return 0;
        }
    return FULL;
}

int STA_TSK(int id) {
    LOCK;
    if (id < 1 || id > N || !tasks[id].name)
        return 30;
    Task *t = &tasks[id];
    if (t->state != DORMANT)
        return 31;
    t->slice = 0;
    t->sp = t->stack + 488;
    for (int i = 0; i < 24; i++)
        t->sp[i] = 0;
    t->sp[19] = (uintptr_t)run;
    t->sp[20] = 0x40000000;
    enqueue(id);
    return 0;
}

int SLP_TSK(void) {
    LOCK;
    tasks[current].state = WAIT;
    trap();
    return 0;
}

int WUP_TSK(int id) {
    LOCK;
    if (id < 1 || id > N)
        return 30;
    if (tasks[id].state != WAIT)
        return 31;
    enqueue(id);
    return 0;
}

void yield_task(void) {
    LOCK;
    enqueue(current);
    trap();
}

static void expire(void);
static int pending_timer(void);

uintptr_t *schedule(uintptr_t *frame, unsigned event) {
    if (event == 0x400) {
        R16(0xa4490010) = 0x23;
        timer_tick();
    } else if (event != 0x160) {
        R8(0xa441000c) = '!';
        for (;;) {
        }
    }
    if (!current)
        dispatcher = frame;
    else {
        Task *t = &tasks[current];
        t->sp = frame;
        // Level 1 shares CPU among peers. Level 0 keeps FIFO precedence.
        if (t->state == RUNNING && event == 0x400 && t->rank >= 2 && ++t->slice == 4) {
            t->slice = 0;
            enqueue(current);
        } else if (t->state == RUNNING) {
            // Preserve the interrupted task's position among peers.
            int q = t->rank;
            t->state = READY;
            t->next = head[q];
            if (!head[q])
                tail[q] = current;
            head[q] = current;
        }
    }
    expire();
    for (int q = 0; q < 4; q++)
        if (head[q]) {
            current = head[q];
            Task *t = &tasks[current];
            head[q] = t->next;
            t->state = RUNNING;
            return t->sp;
        }
    current = 0;
    return dispatcher;
}

void dispatch(void) {
    unsigned old, v = (uintptr_t)vectors;
    __asm__ volatile("stc vbr,%0" : "=r"(old));
    __asm__ volatile("ldc %0,vbr" ::"r"(v) : "memory");
    unsigned ipr = R16(0xa4080000), mask = R8(0xa4080090);
    R8(0xa4490004) &= ~1;
    R32(0xa4490008) = R32(0xa449000c) = 244;
    R16(0xa4490010) = 0x23;
    R16(0xa4080000) = (ipr & 0xfff) | 0xd000;
    R8(0xa40800d0) = 0x10;
    R8(0xa4490004) |= 1;
    trap();
    while (pending_timer()) {
        restore_cpu(0x40000000);
        __asm__ volatile("sleep");
        lock_cpu();
    }
    R8(0xa4490004) &= ~1;
    if (mask & 0x10)
        R8(0xa4080090) = 0x10;
    R16(0xa4080000) = ipr;
    __asm__ volatile("ldc %0,vbr" ::"r"(old) : "memory");
}

#include "wait.h"
static int *waiting[N + 1], result[N + 1];
static unsigned start[N + 1], duration[N + 1];

int block(int *slot, int limit) {
    if (!limit)
        return TIMEOUT;
    if (limit < NOLIMIT)
        return BAD_TIME;
    if (*slot)
        return 18;
    *slot = current;
    waiting[current] = slot;
    start[current] = monotonic_ms();
    duration[current] = limit < 0 ? 0 : (unsigned)limit;
    result[current] = 50;
    SLP_TSK();
    *slot = 0;
    waiting[current] = 0;
    return result[current];
}

void signal_slot(int *slot, int reason) {
    int id = *slot;
    if (id && tasks[id].state == WAIT) {
        result[id] = reason;
        WUP_TSK(id);
    }
}

static void expire(void) {
    unsigned now = monotonic_ms();
    for (int i = 1; i <= N; i++)
        if (waiting[i] && duration[i] && now - start[i] >= duration[i])
            signal_slot(waiting[i], TIMEOUT);
}

int WAI_TSK(int ms) {
    LOCK;
    if (ms <= 0)
        return BAD_TIME;
    int slot = 0;
    int rc = block(&slot, ms);
    return rc == TIMEOUT ? 0 : rc;
}

int DEL_TSK(int id) {
    LOCK;
    if (id < 1 || id > N || !tasks[id].name)
        return 30;
    if (tasks[id].state != DORMANT)
        return 31;
    tasks[id].name = 0;
    return 0;
}

static int pending_timer(void) {
    for (int i = 1; i <= N; i++)
        if (waiting[i] && duration[i])
            return 1;
    return 0;
}
