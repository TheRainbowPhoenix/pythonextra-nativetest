#include "kernel.h"
/* Dynamic task stacks must not collide with the fls0 writable overlay. */
#ifdef RUSH_HH3
#define RUSH_STACK_POOL 0x8c900000u
#else
#define RUSH_STACK_POOL 0x8ce80000u
#endif

enum wait { NONE, SLEEP, DELAY, SEM, FLAG, MBX, POOL, DTQS, DTQR, MTX, MPL, MBFS, MBFR, TFL };

typedef struct {
    enum wait why;
    unsigned order, mask, *bits, object_id;
    int any, result;
    Message **mail;
    void **block_out;
    uint32_t data, *data_out;
    const void *msg_in;
    void *msg_out;
} Wait;

TCB tasks[NTASK + 1];
static Wait waits[NTASK + 1];
static int running, disabled;
static volatile uint32_t peg_busy_ticks, peg_total_ticks;
void peg_cpu_snapshot(uint32_t *busy, uint32_t *total) {
    *busy = peg_busy_ticks;
    *total = peg_total_ticks;
}
static unsigned sequence;
static ui_rom_flag flags[33];
static ui_rom_sem sem[33];
static uint8_t semattr[33], flagattr[33];
static const unsigned capacity[] = {0, 0, 1, 3, 1, 1, 0, 1, 1, 1, 1, 1};
static const unsigned attr[] = {0, 6, 4, 4, 6, 0};

typedef struct {
    Link node;
    uint16_t active, attr;
    unsigned left, period;
    void (*handler)(void);
    unsigned exinf, status;
} Cyclic;

typedef struct {
    Link node;
    uint16_t reserved, active;
    unsigned left;
    AlarmHandler handler;
    unsigned exinf, status;
} Alarm;

_Static_assert(sizeof(Cyclic) == 32 && sizeof(Alarm) == 28, "7002 timer objects");
static Cyclic cycles_table[5];
CyclicAux cyclic_aux[5];
uint32_t task_flags[NTASK+1];
uint8_t task_attrs[NTASK+1];
OverrunCB overruns[NTASK+1];
static OverrunHandler overrun_handler;
uint32_t boot_init_words[6], boot_debug_ready, boot_trace_base;
static uint32_t boot_handlers[2], boot_system_handlers[2], boot_prefetch[2];
static void init_boot_tables(void);
static void finish_boot_tables(void);
TaskExceptionCB task_exceptions[NTASK+1];
uint8_t task_exception_attrs[NTASK+1];
static uint32_t *prepare_tex(uint32_t *frame);
static uint32_t *return_tex(uint32_t *frame);
static void advance_overrun(void);
static Alarm alarms[5];
MailboxCB mailboxes[17];
FixedCB fixed_pools[17];
static uint8_t mbxattr[17], mbxstate[17], mpfattr[17];
static uint8_t fixed_area[8192] __attribute__((aligned(8)));
static const unsigned start[] = {0, 0, 16, 18, 34, 34, 50, 66};
DataQueueCB data_queues[33];
MutexCB mutexes[9];
static uint8_t dtqattr[33], dtqstate[33], mtxattr[9];
static Link held_mutexes[NTASK + 1];
static uint32_t dtq_storage[0x500 / 4];
static unsigned dtq_used;
VariableCB variable_pools[17];
MessageBufferCB message_buffers[17];
static uint8_t mplattr[17], mbfattr[17], mbfstate[17];
static uint8_t variable_area[8192] __attribute__((aligned(8)));
static uint8_t message_area[4096] __attribute__((aligned(8)));
static uint8_t *variable_top[17];
static unsigned variable_used, message_used, message_fill[17];
static void init_memory(void);
static void init_sync(void);
static void release_owned(int id);
static void init_pools(void);
static Link *object_queue(enum wait why, unsigned id);
static void remove_object_wait(int id);
volatile unsigned ticks;

static unsigned lock(void) {
    unsigned sr, masked;
    __asm__ volatile("stc sr,%0" : "=r"(sr)::"memory");
    masked = sr | 0xf0;
    __asm__ volatile("ldc %0,sr" ::"r"(masked) : "memory");
    return sr;
}

static void unlock(unsigned sr) {
    __asm__ volatile("ldc %0,sr" ::"r"(sr) : "memory");
}

// The SH INTEVT code is the vector number multiplied by 32.
VectorEntry interrupt_vectors[128], trap_vectors[128];
VectorCB vector_cb;
static void unhandled_irq(unsigned event) { (void)event; panic(); }
static void timer_irq(unsigned event);
static uint32_t *bad_trap(uint32_t *frame) { (void)frame; panic(); }
static volatile unsigned counts[128];
static volatile int non_task;

int sns_ctx(void) {
    return non_task;
}

int get_tid(int *id) {
    if (!id) {
        return E_PAR;
    }
    *id = non_task ? 0 : running;
    return E_OK;
}

static int valid_event(unsigned event) {
    return event >= 0x200 && event <= 0xfe0 && !(event & 31);
}

int def_inh(unsigned event, InterruptHandler handler) {
    if (non_task) {
        return E_CTX;
    }
    if (!valid_event(event) || event == 0x400) {
        return E_PAR;
    }
    unsigned sr = lock();
    VectorEntry *v = &vector_cb.interrupts[event >> 5];
    v->address = (uintptr_t)(handler ? handler : unhandled_irq);
    v->sr = handler ? 0x400010f0 : 0x50001000;
    unlock(sr);
    return E_OK;
}

unsigned interrupt_count(unsigned event) {
    return valid_event(event) ? counts[event >> 5] : 0;
}

static void choose(void);

static void schedule(unsigned sr) {
    if (disabled) {
        choose();
    } else {
        __asm__ volatile("trapa #32" ::: "memory");
    }
    unlock(sr);
}

static int older(int a, int b) {
    return (int)(waits[a].order - waits[b].order) < 0;
}

ui_rom_syscb syscb;
ui_rom_sysmt sysmt;
TCB idle_tcb;
static Link queues[MAX_PRI + 1];
static ui_rom_ready_priority priorities;

static void insert_before(Link *pos, Link *n) {
    n->next = pos;
    n->prev = pos->prev;
    pos->prev->next = n;
    pos->prev = n;
}

static void unlink_node(Link *n) {
    n->prev->next = n->next;
    n->next->prev = n->prev;
    n->next = n->prev = NULL;
}

static void enqueue(TCB *t) {
    t->state |= UI_ROM_READY;
    if (t == &idle_tcb) {
        return;
    }
    Link *q = &queues[t->priority];
    t->ready = (uintptr_t)q;
    t->queue = (uintptr_t)&priorities.bits[0];
    t->bit = 0x80000000u >> t->priority;
    priorities.bits[0] |= t->bit;
    insert_before(q, &t->node);
}

static void dequeue(TCB *t) {
    unlink_node(&t->node);
    t->state &= ~UI_ROM_READY;
    Link *q = &queues[t->priority];
    if (q->next == q) {
        priorities.bits[0] &= ~t->bit;
    }
}

static TCB *timed(Link *node) {
    return (TCB *)((char *)node - offsetof(TCB, timeout));
}

static void arm(TCB *t, unsigned delta) {
    Link *end = &TIMCB.timeouts, *pos = end->next;
    while (pos != end && timed(pos)->left <= delta) {
        delta -= timed(pos)->left;
        pos = pos->next;
    }
    if (pos != end) {
        timed(pos)->left -= delta;
    }
    t->left = delta;
    t->state |= UI_ROM_TIMER;
    insert_before(pos, &t->timeout);
}

static void ready(int id, int result) {
    TCB *t = id ? &tasks[id] : &idle_tcb;
    if (t->state & UI_ROM_TIMER) {
        Link *next = t->timeout.next;
        if (next != &TIMCB.timeouts) {
            timed(next)->left += t->left;
        }
        unlink_node(&t->timeout);
    }
    if (waits[id].why != NONE) {
        remove_object_wait(id);
    }
    t->state &= UI_ROM_WAKE_MASK | UI_ROM_SUSPEND | UI_ROM_SUS_MASK;
    if (!(t->state & UI_ROM_SUSPEND)) {
        enqueue(t);
    }
    t->left = t->object = 0;
    waits[id].why = NONE;
    waits[id].order = ++sequence;
    waits[id].result = result;
}

static void launch(int id) {
    TCB *t = id ? &tasks[id] : &idle_tcb;
    t->priority = t->base = t->initial;
    task_flags[id] = 0;
    overruns[id].status = 0;
    task_exceptions[id].pending = 0;
    task_exceptions[id].status = TTEX_DIS;
    task_exceptions[id].action = 0;
    task_exceptions[id].frame = NULL;
    t->state = 0;
    t->restore = 2;
    uint32_t *top = t->stack_limit + 512;
    if (id == 1) {
        const uint32_t *record = (const uint32_t *)sysmt.init_sp;
        CHECK(record[2] == (uintptr_t)t->stack_limit);
        top = (uint32_t *)record[3];
    }
    t->sp = top - 24;
    for (int i = 0; i < 24; i++) {
        t->sp[i] = 0;
    }
    extern void task_start(void);
    t->sp[19] = (uintptr_t)task_start;
    t->sp[20] = 0x40000000;
    ready(id, 0);
}

void task_start(void) {
    TCB *t = running ? &tasks[running] : &idle_tcb;
    t->entry();
    lock();
    disabled = 0;
    release_owned(running);
    overruns[running].status = 0;
    dequeue(t);
    t->state = UI_ROM_DORMANT;
    // Rebuild a queued activation on the interrupt stack after saving this one.
    __asm__ volatile("trapa #32" ::: "memory");
    panic();
}

uint32_t *dispatch(uint32_t *frame, unsigned event);

static uint32_t *trap_schedule(uint32_t *frame) { return dispatch(frame, 0x160); }
static uint32_t *dispatch_switch(uint32_t *frame) {
    unsigned number = (*(volatile uint32_t *)0xff000020) >> 2;
    if (number >= 128) panic();
    uint32_t *(*handler)(uint32_t *) = (void *)vector_cb.traps[number].address;
    return handler(frame);
}

void kernel_init(void) {
    for (int i = 1; i <= MAX_PRI; i++) {
        queues[i].next = queues[i].prev = &queues[i];
    }
    TIMCB.timeouts.next = TIMCB.timeouts.prev = &TIMCB.timeouts;
    TIMCB.cyclics.next = TIMCB.cyclics.prev = &TIMCB.cyclics;
    TIMCB.alarms.next = TIMCB.alarms.prev = &TIMCB.alarms;
    syscb.current_tcb = syscb.next_tcb = UINT32_MAX;
    syscb.max_priority = 256;
    syscb.dispatch = (uintptr_t)dispatch;
    syscb.dispatch_switch = (uintptr_t)dispatch_switch;
    // fw3070 +0x633b74. Maxima describe ID ranges, not created objects.
    sysmt.kernel_mask = 0x400010d0;
    sysmt.max_task = NTASK;
    sysmt.static_task = 1;
    sysmt.max_priority = MAX_PRI;
    sysmt.max_flag = sysmt.max_sem = 32;
    sysmt.max_mbx = sysmt.max_mbf = sysmt.max_mpl = sysmt.max_mpf = 16;
    sysmt.max_cyc = sysmt.max_alm = 4;
    sysmt.max_message_priority = 16;
    sysmt.syscb = (uintptr_t)&syscb;
    sysmt.tcb = (uintptr_t)tasks;
    sysmt.ready_queue = (uintptr_t)queues;
    sysmt.ready_priority = (uintptr_t)&priorities;
    sysmt.timer = (uintptr_t)&TIMCB;
    sysmt.cyclic_table = (uintptr_t)cycles_table;
    sysmt.alarm_table = (uintptr_t)alarms;
    sysmt.tick_numerator = TICK_UNITS;
    sysmt.tick_denominator = 1;
    sysmt.trace_stack = UINT32_MAX;
    sysmt.time_quantum = sysmt.quantum = sysmt.svc_table = UINT32_MAX;
    for (int i = 0; i < 9; i++) {
        sysmt.object_names[i] = UINT32_MAX;
    }
    sysmt.trace_init = UINT32_MAX;
    sysmt.page_pool = sysmt.page_blocks = sysmt.physical_pool = sysmt.pages = UINT32_MAX;
    sysmt.virtual_start = sysmt.virtual_end = sysmt.physical_start = sysmt.physical_end =
        UINT32_MAX;
    sysmt.page_index = sysmt.page_table = sysmt.svc_attr = sysmt.stdio_attr = UINT32_MAX;
    sysmt.trace_mode = sysmt.trace_control = sysmt.debug_memory = UINT32_MAX;
    init_boot_tables();
    sysmt.kernel_stack = 0x8cfcfff0;
    sysmt.interrupt_stack = 0x8cfbfff0;
    vector_cb.interrupts = interrupt_vectors;
    vector_cb.traps = trap_vectors;
    for (unsigned i = 0; i < 128; ++i) {
        interrupt_vectors[i] = (VectorEntry){(uintptr_t)unhandled_irq, 0x50001000};
        trap_vectors[i] = (VectorEntry){(uintptr_t)bad_trap, 0x50001000};
    }
    interrupt_vectors[0x400 >> 5] = (VectorEntry){(uintptr_t)timer_irq, 0x400010f0};
    trap_vectors[32] = (VectorEntry){(uintptr_t)trap_schedule, 0x400010f0};
    trap_vectors[33] = (VectorEntry){(uintptr_t)return_tex, 0x400010f0};
    sysmt.vector_pool = (uintptr_t)interrupt_vectors;
    sysmt.trap_pool = (uintptr_t)trap_vectors;
    sysmt.vector_table = (uintptr_t)&vector_cb;
    sysmt.task_flags = (uintptr_t)task_flags;
    sysmt.task_attr = (uintptr_t)task_attrs;
    sysmt.cyclic_aux = (uintptr_t)cyclic_aux;
    sysmt.exception_table = (uintptr_t)task_exceptions;
    sysmt.exception_attr = (uintptr_t)task_exception_attrs;
    for (unsigned i = 1; i <= NTASK; ++i)
        task_exceptions[i].handler = (TaskExceptionHandler)UINT32_MAX;
    sysmt.overrun = (uintptr_t)overruns;
    sysmt.overrun_handler = (uintptr_t)&overrun_handler;
    overrun_handler = (OverrunHandler)UINT32_MAX;
    sysmt.mailbox = (uintptr_t)mailboxes;
    sysmt.mailbox2 = (uintptr_t)mbxstate;
    sysmt.mailbox_attr = (uintptr_t)mbxattr;
    sysmt.fixed_pool = (uintptr_t)fixed_pools;
    sysmt.fixed_attr = (uintptr_t)mpfattr;
    sysmt.fixed_area = (uintptr_t)fixed_area;
    sysmt.fixed_size = sizeof(fixed_area);
    sysmt.stack_pool = RUSH_STACK_POOL;
    sysmt.stack_size = 0x100000;
    init_pools();
    init_sync();
    init_memory();
    sysmt.flag = (uintptr_t)flags;
    sysmt.sem = (uintptr_t)sem;
    sysmt.flagattr = (uintptr_t)flagattr;
    sysmt.semattr = (uintptr_t)semattr;
    for (int i = 1; i <= 32; i++) {
        semattr[i] = flagattr[i] = 255;
        if (i <= 11 && capacity[i]) {
            semattr[i] = (i == 2 || i == 5);
            sem[i].next = (uintptr_t)&sem[i];
            sem[i].u.count = sem[i].max = capacity[i];
        }
        if (i <= 5) {
            flagattr[i] = attr[i];
            flags[i].next = flags[i].prev = (uintptr_t)&flags[i];
        }
    }
    for (int i = 1; i <= 4; i++) {
        cycles_table[i].handler = (void (*)(void))UINT32_MAX;
        alarms[i].handler = (AlarmHandler)UINT32_MAX;
    }
    cycles_table[1].handler = cyclic;
    cycles_table[1].period = 500 * TICK_UNITS;
    launch(0);
    for (int i = 1; i <= NTASK; i++) {
        if (tasks[i].entry) {
            tasks[i].priority = tasks[i].base = tasks[i].initial;
            tasks[i].state = UI_ROM_DORMANT;
        }
    }
    launch(1);
    finish_boot_tables();
}

static int selected;

static void choose(void) {
    selected = 0;
    for (int p = 1; p <= MAX_PRI; p++) {
        if (priorities.bits[0] & (0x80000000u >> p)) {
            selected = (TCB *)queues[p].next - tasks;
            break;
        }
    }
    syscb.max_priority = selected ? tasks[selected].priority : 256;
    syscb.next_tcb = selected ? (uintptr_t)&tasks[selected] : UINT32_MAX;
    syscb.dispatch_request = selected != running ? 2 : 0;
}

// 0x80022b14 and 0x80022dfe consume a tick across delta nodes.
// A zero at the head is dispatched on the following interrupt.
static void advance_time(void) {
    unsigned step = sysmt.tick_numerator;
    advance_clock(&TIMCB, step);
    Link *end = &TIMCB.alarms;
    while (end->next != end) {
        Alarm *a = (Alarm *)end->next;
        if (a->left) {
            break;
        }
        unlink_node(&a->node);
        a->active = 0;
        a->status |= 1;
        a->handler(a->exinf);
        TIMCB.status |= 2;
    }
    unsigned budget = step;
    for (Link *n = end->next; n != end && budget; n = n->next) {
        Alarm *a = (Alarm *)n;
        unsigned dec = a->left < budget ? a->left : budget;
        a->left -= dec;
        budget -= dec;
    }
    end = &TIMCB.cyclics;
    if (end->next != end) {
        Cyclic *c = (Cyclic *)end->next;
        if (!c->left) {
            unsigned id = c - cycles_table;
            cyclic_aux[id].queued = 1;
            c->left = c->period;
            c->handler();
            cyclic_aux[id].queued = 0;
            TIMCB.status |= 1;
        }
        if (c->active) {
            unsigned id = c - cycles_table;
            cyclic_aux[id].carry = c->left < step ? step - c->left : 0;
            c->left = c->left < step ? 0 : c->left - step;
        }
    }
    end = &TIMCB.timeouts;
    while (end->next != end && !timed(end->next)->left) {
        int i = timed(end->next) - tasks;
        ready(i, waits[i].why == DELAY ? 0 : E_TMOUT);
        TIMCB.status |= 4;
    }
    budget = step;
    for (Link *n = end->next; n != end && budget; n = n->next) {
        TCB *t = timed(n);
        unsigned dec = t->left < budget ? t->left : budget;
        t->left -= dec;
        budget -= dec;
    }
}

static void timer_irq(unsigned event) {
    (void)event;
    *(volatile uint16_t *)0xa4490010 = 0x23;
    ++ticks;
    ++peg_total_ticks;
    if (running) ++peg_busy_ticks;
    timer_tick();
    advance_time();
    advance_overrun();
}

uint32_t *dispatch(uint32_t *frame, unsigned event) {
    static int started;
    TCB *old = running ? &tasks[running] : &idle_tcb;
    if (started && old->state != UI_ROM_DORMANT) {
        old->sp = frame;
        old->restore = 1;
    }
    started = 1;
    if (old->state == UI_ROM_DORMANT && old->activations) {
        old->activations--;
        launch(running);
    }
    if (event != 0x160) {
        non_task = 1;
        syscb.irq_count++;
        CHECK(valid_event(event));
        unsigned index = event >> 5;
        counts[index]++;
        InterruptHandler handler = (InterruptHandler)vector_cb.interrupts[index].address;
        CHECK(handler);
        handler(event);
    }
    if (non_task) {
        syscb.irq_count--;
    }
    non_task = 0;
    choose();
    if (disabled) {
        return frame;
    }
    running = selected;
    syscb.current_tcb = syscb.next_tcb;
    syscb.dispatch_request = 0;
    return running ? prepare_tex(tasks[running].sp) : idle_tcb.sp;
}

static int valid(int id) {
    return id >= 1 && id <= NTASK;
}

// Bounded creation for the application layer, each slot owns a private stack.
int cre_tsk(int id, int priority, void (*entry)(void)) {
    if (non_task) {
        return E_CTX;
    }

    uint32_t (*stacks)[512] = (void *)RUSH_STACK_POOL;
    if (!valid(id)) {
        return E_ID;
    }
    if (!entry || priority < 1 || priority > MAX_PRI) {
        return E_PAR;
    }
    unsigned sr = lock();
    if (id <= STATIC_TASKS || tasks[id].entry) {
        unlock(sr);
        return E_OBJ;
    }
    tasks[id].entry = entry;
    tasks[id].initial = tasks[id].priority = tasks[id].base = priority;
    task_attrs[id] = 0; /* no coprocessor requested in this private API */
    tasks[id].stack_limit = stacks[id - STATIC_TASKS - 1];
    tasks[id].state = UI_ROM_DORMANT;
    unlock(sr);
    return 0;
}

int act_tsk(int id) {
    if (non_task) {
        return E_CTX;
    }
    if (!valid(id)) {
        return E_ID;
    }
    if (!tasks[id].entry) {
        return E_NOEXS;
    }
    unsigned sr = lock();
    int r = 0;
    if (tasks[id].state == UI_ROM_DORMANT) {
        launch(id);
    } else if (tasks[id].activations == 15) {
        r = E_QOVR;
    } else {
        tasks[id].activations++;
    }
    schedule(sr);
    return r;
}

int can_act(int id) {
    if (non_task) {
        return E_CTX;
    }
    if (!id) {
        id = running;
    }
    if (!valid(id)) {
        return E_ID;
    }
    if (!tasks[id].entry) {
        return E_NOEXS;
    }
    unsigned sr = lock();
    int n = tasks[id].activations;
    tasks[id].activations = 0;
    unlock(sr);
    return n;
}

int dis_dsp(void) {
    if (non_task) {
        return E_CTX;
    }
    disabled = 1;
    return 0;
}

int ena_dsp(void) {
    if (non_task) {
        return E_CTX;
    }
    unsigned sr = lock();
    disabled = 0;
    schedule(sr);
    return 0;
}

int rot_rdq(int pri) {
    if (non_task) {
        return E_CTX;
    }
    if (!pri) {
        pri = tasks[running].priority;
    }
    if (pri < 1 || pri > MAX_PRI) {
        return E_PAR;
    }
    unsigned sr = lock();
    Link *q = &queues[pri];
    if (q->next != q) {
        Link *n = q->next;
        unlink_node(n);
        insert_before(q, n);
    }
    schedule(sr);
    return 0;
}

/* One intrusive TCB node is shared by the ready and object wait queues.
 * A semaphore's second word is a count only while no waiters exist. */
static Link *object_queue(enum wait why, unsigned id) {
    switch (why) {
    case SEM: return (Link *)&sem[id];
    case FLAG: return (Link *)&flags[id];
    case MBX: return &mailboxes[id].wait;
    case POOL: return &fixed_pools[id].wait;
    case DTQS: case DTQR: return &data_queues[id].wait;
    case MTX: return &mutexes[id].wait;
    case MPL: return &variable_pools[id].wait;
    case MBFS: case MBFR: return &message_buffers[id].wait;
    default: return NULL;
    }
}

static void add_object_wait(int id, enum wait why, unsigned obj) {
    Link *q = object_queue(why, obj);
    TCB *t = &tasks[id];
    if (!q) return;
    if (why == SEM && sem[obj].next == (uintptr_t)q) {
        q->prev = q;
    }
    if (why == MBX && !mbxstate[obj]) {
        CHECK(mailboxes[obj].first == (Message *)q);
        q->next = q->prev = q;
        mbxstate[obj] = 1;
    }
    Link *pos = q;
    if ((why == SEM && (semattr[obj] & 1)) ||
        (why == MBX && (mbxattr[obj] & 1)) ||
        (why == POOL && (mpfattr[obj] & 1)) ||
        (why == DTQS && (dtqattr[obj] & 1)) ||
        (why == MTX && (mtxattr[obj] & 1)) ||
        (why == MPL && (mplattr[obj] & 1)) ||
        (why == MBFS && (mbfattr[obj] & 1))) {
        for (Link *n = q->next; n != q; n = n->next) {
            if (((TCB *)n)->priority > t->priority) {
                pos = n;
                break;
            }
        }
    }
    insert_before(pos, &t->node);
    if (why == SEM) sem[obj].status = 1;
    if (why == FLAG) flags[obj].status = 1;
    if (why == MBX) mailboxes[obj].status = 0;
    if (why == POOL) fixed_pools[obj].status = 1;
    if (why == DTQS || why == DTQR) {
        data_queues[obj].status = 1;
        dtqstate[obj] |= why == DTQS ? 2 : 4;
    }
    if (why == MTX) mutexes[obj].status = 1;
    if (why == MPL) variable_pools[obj].status = 1;
    if (why == MBFS || why == MBFR) {
        message_buffers[obj].status = 1;
        mbfstate[obj] |= why == MBFS ? 2 : 4;
    }
}

static void remove_object_wait(int id) {
    TCB *t = &tasks[id];
    enum wait why = waits[id].why;
    /* object is a real control-block pointer, with ID kept in sidecar. */
    unsigned obj = waits[id].object_id;
    Link *q = object_queue(why, obj);
    if (!q) return;
    unlink_node(&t->node);
    if (why == MBX) mailboxes[obj].status |= 1;
    if (q->next != q) return;
    if (why == SEM) {
        sem[obj].u.count = 0;
        sem[obj].status = 0;
    }
    if (why == FLAG) flags[obj].status = 0;
    if (why == MBX) {
        mailboxes[obj].first = mailboxes[obj].last = (Message *)q;
        mbxstate[obj] = 0;
        mailboxes[obj].status |= 1;
    }
    if (why == POOL) fixed_pools[obj].status = 0;
    if (why == DTQS || why == DTQR) {
        data_queues[obj].status = 0;
        dtqstate[obj] &= 1;
    }
    if (why == MTX) mutexes[obj].status = 0;
    if (why == MPL) variable_pools[obj].status = 0;
    if (why == MBFS || why == MBFR) {
        message_buffers[obj].status = 0;
        mbfstate[obj] &= 1;
    }
}

static int block(unsigned sr, enum wait why, int obj, int timeout) {
    if (!timeout) {
        unlock(sr);
        return E_TMOUT;
    }
    int i = running;
    waits[i].why = why;
    waits[i].order = ++sequence;
    waits[i].object_id = obj;
    tasks[i].object = (uintptr_t)object_queue(why, obj);
    TCB *t = &tasks[i];
    dequeue(t);
    static const unsigned reasons[] = {0,          UI_ROM_SLEEP, UI_ROM_DELAY, UI_ROM_SEM,
                                       UI_ROM_FLG, UI_ROM_MBX, UI_ROM_MPF,
                                       UI_ROM_SDTQ, UI_ROM_RDTQ, UI_ROM_MTX, UI_ROM_MPL,
                                       UI_ROM_SMBF, UI_ROM_RMBF, UI_ROM_TFL};
    t->state |= UI_ROM_WAIT | reasons[why];
    add_object_wait(i, why, obj);
    if (timeout > 0) {
        arm(t, timeout);
    }
    schedule(sr);
    return waits[i].result;
}

static int waiter(enum wait why, int id, int priority) {
    int w = 0;
    for (int i = 1; i <= NTASK; i++) {
        if (waits[i].why == why && waits[i].object_id == (unsigned)id &&
            (!w || (priority && tasks[i].priority != tasks[w].priority
                        ? tasks[i].priority < tasks[w].priority
                        : older(i, w)))) {
            w = i;
        }
    }
    return w;
}

static int check_wait(int timeout) {
    if (non_task) {
        return E_CTX;
    }
    if (timeout < TMO_FEVR) {
        return E_PAR;
    }
    return disabled && timeout != 0 ? E_CTX : 0;
}

int tslp_tsk(int timeout) {
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    if (tasks[running].state & UI_ROM_WAKE_MASK) {
        tasks[running].state--;
        unlock(sr);
        return 0;
    }
    return block(sr, SLEEP, 0, timeout);
}

int dly_tsk(unsigned delay) {
    if (non_task) {
        return E_CTX;
    }
    if (disabled) {
        return E_CTX;
    }
    if (delay > INT32_MAX) {
        return E_PAR;
    }
    return block(lock(), DELAY, 0, delay ? delay : 1);
}

static int wake(int id) {
    if (!valid(id)) {
        return E_ID;
    }
    if (!tasks[id].entry) {
        return E_NOEXS;
    }
    int r = 0;
    if (tasks[id].state == UI_ROM_DORMANT) {
        r = E_OBJ;
    } else if (waits[id].why == SLEEP) {
        ready(id, 0);
    } else if ((tasks[id].state & UI_ROM_WAKE_MASK) == 15) {
        r = E_QOVR;
    } else {
        tasks[id].state++;
    }
    return r;
}

int iwup_tsk(int id) {
    if (!non_task) {
        return E_CTX;
    }
    return wake(id);
}

int wup_tsk(int id) {
    if (non_task) {
        return E_CTX;
    }
    unsigned sr = lock();
    int r = wake(id ? id : running);
    schedule(sr);
    return r;
}

static int change_cycle(int id, int start) {
    if (non_task) {
        return E_CTX;
    }
    if (id < 1 || id > 4) {
        return E_ID;
    }
    Cyclic *c = &cycles_table[id];
    if ((uintptr_t)c->handler == UINT32_MAX) {
        return E_NOEXS;
    }
    unsigned sr = lock();
    if (start && !c->active) {
        c->left = c->period;
        c->active = 1;
        insert_before(&TIMCB.cyclics, &c->node);
    } else if (!start && c->active) {
        unlink_node(&c->node);
        c->active = 0;
    }
    unlock(sr);
    return 0;
}

int sta_cyc(int id) {
    return change_cycle(id, 1);
}

int stp_cyc(int id) {
    return change_cycle(id, 0);
}

int cre_alm(int id, AlarmHandler handler, unsigned exinf) {
    if (non_task) {
        return E_CTX;
    }
    if (id < 1 || id > 4) {
        return E_ID;
    }
    if (!handler || (uintptr_t)handler == UINT32_MAX) {
        return E_PAR;
    }
    unsigned sr = lock();
    Alarm *a = &alarms[id];
    if ((uintptr_t)a->handler != UINT32_MAX) {
        unlock(sr);
        return E_OBJ;
    }
    a->handler = handler;
    a->exinf = exinf;
    unlock(sr);
    return 0;
}

static int change_alarm(int id, int start, unsigned delay) {
    if (non_task) {
        return E_CTX;
    }
    if (id < 1 || id > 4) {
        return E_ID;
    }
    if (delay > INT32_MAX) {
        return E_PAR;
    }
    unsigned sr = lock();
    Alarm *a = &alarms[id];
    Link *end = &TIMCB.alarms;
    if ((uintptr_t)a->handler == UINT32_MAX) {
        unlock(sr);
        return E_NOEXS;
    }
    if (a->active) {
        if (a->node.next != end) {
            ((Alarm *)a->node.next)->left += a->left;
        }
        unlink_node(&a->node);
        a->active = 0;
    }
    if (start) {
        Link *pos = end->next;
        while (pos != end && ((Alarm *)pos)->left <= delay) {
            delay -= ((Alarm *)pos)->left;
            pos = pos->next;
        }
        if (pos != end) {
            ((Alarm *)pos)->left -= delay;
        }
        a->left = delay;
        a->active = 1;
        a->status = 0;
        insert_before(pos, &a->node);
    }
    unlock(sr);
    return 0;
}

int sta_alm(int id, unsigned delay) {
    return change_alarm(id, 1, delay);
}

int stp_alm(int id) {
    return change_alarm(id, 0, 0);
}

int twai_sem(int id, int timeout) {
    if (id < 1 || id > 32) {
        return E_ID;
    }
    if (semattr[id] == 255) {
        return E_NOEXS;
    }
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    if (sem[id].next == (uintptr_t)&sem[id] && sem[id].u.count) {
        sem[id].u.count--;
        unlock(sr);
        return 0;
    }
    return block(sr, SEM, id, timeout);
}

static int signal_sem(int id) {
    if (id < 1 || id > 32) {
        return E_ID;
    }
    if (semattr[id] == 255) {
        return E_NOEXS;
    }
    int w = sem[id].next == (uintptr_t)&sem[id] ? 0 : (TCB *)sem[id].next - tasks;
    int r = 0;
    if (w) {
        ready(w, 0);
    } else if (sem[id].u.count == sem[id].max) {
        r = E_QOVR;
    } else {
        sem[id].u.count++;
    }
    return r;
}

int isig_sem(int id) {
    if (!non_task) {
        return E_CTX;
    }
    return signal_sem(id);
}

int sig_sem(int id) {
    if (non_task) {
        return E_CTX;
    }
    unsigned sr = lock();
    int r = signal_sem(id);
    schedule(sr);
    return r;
}

static int match(int id, unsigned mask, int any, unsigned *bits) {
    if (any ? !(flags[id].pattern & mask) : (flags[id].pattern & mask) != mask) {
        return 0;
    }
    *bits = flags[id].pattern;
    if (flagattr[id] & 4) {
        flags[id].pattern = 0;
    }
    return 1;
}

int twai_flg(int id, unsigned mask, int any, unsigned *bits, int timeout) {
    if (id < 1 || id > 32) {
        return E_ID;
    }
    if (flagattr[id] == 255) {
        return E_NOEXS;
    }
    if (!mask || !bits || (any != 0 && any != 1)) {
        return E_PAR;
    }
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    if (!(flagattr[id] & 2) && waiter(FLAG, id, 0)) {
        unlock(sr);
        return E_ILUSE;
    }
    if (match(id, mask, any, bits)) {
        unlock(sr);
        return 0;
    }
    Wait *w = &waits[running];
    w->mask = mask;
    w->any = any;
    w->bits = bits;
    return block(sr, FLAG, id, timeout);
}

// All multi-wait flags in this image clear on the first successful wait.
int iset_flg(int id, unsigned bits) {
    if (id < 1 || id > 32) {
        return E_ID;
    }
    if (flagattr[id] == 255) {
        return E_NOEXS;
    }
    flags[id].pattern |= bits;
    int winner = 0;
    for (int i = 1; i <= NTASK; i++) {
        Wait *w = &waits[i];
        if (w->why == FLAG && waits[i].object_id == (unsigned)id &&
            (w->any ? (flags[id].pattern & w->mask) != 0
                    : (flags[id].pattern & w->mask) == w->mask) &&
            (!winner || older(i, winner))) {
            winner = i;
        }
    }
    if (winner) {
        Wait *w = &waits[winner];
        match(id, w->mask, w->any, w->bits);
        ready(winner, 0);
    }
    return 0;
}

int set_flg(int id, unsigned bits) {
    if (non_task) {
        return E_CTX;
    }
    unsigned sr = lock();
    int r = iset_flg(id, bits);
    schedule(sr);
    return r;
}

int clr_flg(int id, unsigned keep) {
    if (non_task) {
        return E_CTX;
    }
    if (id < 1 || id > 32) {
        return E_ID;
    }
    if (flagattr[id] == 255) {
        return E_NOEXS;
    }
    unsigned sr = lock();
    flags[id].pattern &= keep;
    unlock(sr);
    return 0;
}

int trcv_mbx(int id, Message **msg, int timeout) {
    if (id < 1 || id > 16) {
        return E_ID;
    }
    if (mbxattr[id] == 255) {
        return E_NOEXS;
    }
    if (!msg) {
        return E_PAR;
    }
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    Message *end = (Message *)&mailboxes[id];
    if (!mbxstate[id] && mailboxes[id].first != end) {
        *msg = mailboxes[id].first;
        mailboxes[id].first = (*msg)->next;
        if (mailboxes[id].first == end) mailboxes[id].last = end;
        (*msg)->next = NULL;
        mailboxes[id].status |= 1;
        unlock(sr);
        return 0;
    }
    waits[running].mail = msg;
    return block(sr, MBX, id, timeout);
}

int isnd_mbx(int id, Message *msg) {
    if (id < 1 || id > 16) {
        return E_ID;
    }
    if (mbxattr[id] == 255) {
        return E_NOEXS;
    }
    if (!msg || ((mbxattr[id] & 2) &&
                 (msg->priority < 1 || msg->priority > mailboxes[id].max_priority))) {
        return E_PAR;
    }

    int w = mbxstate[id] ? (TCB *)mailboxes[id].wait.next - tasks : 0;
    if (w) {
        msg->next = NULL;
        *waits[w].mail = msg;
        ready(w, 0);
    } else {
        Message *end = (Message *)&mailboxes[id];
        for (Message *m = mailboxes[id].first; m != end; m = m->next)
            if (m == msg) return E_OBJ;
        Message **p = &mailboxes[id].first;
        while (*p != end && (!(mbxattr[id] & 2) || (*p)->priority <= msg->priority))
            p = &(*p)->next;
        msg->next = *p;
        *p = msg;
        if (msg->next == end) mailboxes[id].last = msg;
        mailboxes[id].status |= 1;
    }

    return 0;
}

int snd_mbx(int id, Message *msg) {
    if (non_task) {
        return E_CTX;
    }
    unsigned sr = lock();
    int r = isnd_mbx(id, msg);
    schedule(sr);
    return r;
}

/* Free-list links live inside unallocated blocks, never in an independent bitmap. */
static void init_pools(void) {
    for (unsigned id = 1; id <= 16; ++id) {
        mbxattr[id] = mpfattr[id] = 255;
        mailboxes[id].first = mailboxes[id].last = (Message *)&mailboxes[id];
        if (id <= 6) {
            mbxattr[id] = 2;
            mailboxes[id].max_priority = 8; /* boot descriptors */
        }
        FixedCB *p = &fixed_pools[id];
        p->wait.next = p->wait.prev = &p->wait;
        if (id > 6 || id == 4) continue;
        mpfattr[id] = 0;
        p->block_size = 96;
        p->top = p->free_head = fixed_area + start[id] * 96;
        p->end = fixed_area + start[id + 1] * 96;
        p->free_count = start[id + 1] - start[id];
        p->free_tail = p->end - 96;
        for (uint8_t *b = p->top; b < p->end; b += 96)
            *(uint8_t **)b = b + 96 < p->end ? b + 96 : NULL;
    }
}

int ipget_mpf(int id, void **out) {
    if (id < 1 || id > 16) return E_ID;
    if (mpfattr[id] == 255) return E_NOEXS;
    if (!out) return E_PAR;
    FixedCB *p = &fixed_pools[id];
    if (!p->free_count) return E_TMOUT;
    *out = p->free_head;
    p->free_head = *(uint8_t **)p->free_head;
    if (!--p->free_count) p->free_tail = NULL;
    return E_OK;
}

int tget_mpf(int id, void **out, int timeout) {
    int check = check_wait(timeout);
    if (check) return check;
    unsigned sr = lock();
    int result = ipget_mpf(id, out);
    if (result != E_TMOUT) {
        unlock(sr);
        return result;
    }
    waits[running].block_out = out;
    return block(sr, POOL, id, timeout);
}

int rel_mpf(int id, void *ptr) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    if (mpfattr[id] == 255) return E_NOEXS;
    FixedCB *p = &fixed_pools[id];
    unsigned sr = lock();
    uintptr_t a = (uintptr_t)ptr;
    /* No compiler runtime division helper in the freestanding SH link. */
    uintptr_t block = (uintptr_t)p->top;
    while (block < a && block < (uintptr_t)p->end) block += p->block_size;
    if (block != a || a >= (uintptr_t)p->end) {
        unlock(sr);
        return E_PAR;
    }
    for (uint8_t *b = p->free_head; b; b = *(uint8_t **)b) {
        if (b == ptr) {
            unlock(sr);
            return E_PAR;
        }
    }
    if (p->wait.next != &p->wait) {
        int w = (TCB *)p->wait.next - tasks;
        *waits[w].block_out = ptr;
        ready(w, 0);
    } else {
        /* Reuse the most recently released block, preserving existing behavior. */
        *(uint8_t **)ptr = p->free_head;
        p->free_head = ptr;
        if (!p->free_count++) p->free_tail = ptr;
    }
    schedule(sr);
    return E_OK;
}

static int release_wait(int id) {
    if (!valid(id)) {
        return E_ID;
    }
    if (!tasks[id].entry) {
        return E_NOEXS;
    }
    if (!(tasks[id].state & UI_ROM_WAIT)) {
        return E_OBJ;
    }
    ready(id, E_RLWAI);
    return E_OK;
}

int irel_wai(int id) {
    if (!non_task) {
        return E_CTX;
    }
    return release_wait(id);
}

int rel_wai(int id) {
    if (non_task) {
        return E_CTX;
    }
    unsigned sr = lock();
    int result = release_wait(id);
    schedule(sr);
    return result;
}

static int suspend_change(int id, int resume) {
    if (non_task) {
        return E_CTX;
    }
    if (!id && !resume) {
        id = running;
    }
    if (!valid(id)) {
        return E_ID;
    }
    unsigned sr = lock();
    TCB *t = id ? &tasks[id] : &idle_tcb;
    int error = 0;
    if (!t->entry) {
        error = E_NOEXS;
    } else if (t->state & UI_ROM_DORMANT) {
        error = E_OBJ;
    } else if (!resume) {
        if (id == running && disabled) {
            error = E_CTX;
        } else if ((t->state & UI_ROM_SUS_MASK) == UI_ROM_SUS_MASK) {
            error = E_QOVR;
        } else {
            if (t->state & UI_ROM_READY) {
                dequeue(t);
            }
            t->state = (t->state | UI_ROM_SUSPEND) + 16;
        }
    } else if (!(t->state & UI_ROM_SUSPEND)) {
        error = E_OBJ;
    } else {
        if (resume == 2) {
            t->state &= ~UI_ROM_SUS_MASK;
        } else {
            t->state -= 16;
        }
        if (!(t->state & UI_ROM_SUS_MASK)) {
            t->state &= ~UI_ROM_SUSPEND;
            if (!(t->state & UI_ROM_WAIT)) {
                enqueue(t);
            }
        }
    }
    if (error) {
        unlock(sr);
    } else {
        schedule(sr);
    }
    return error;
}

int sus_tsk(int id) {
    return suspend_change(id, 0);
}

int rsm_tsk(int id) {
    return suspend_change(id, 1);
}

int frsm_tsk(int id) {
    return suspend_change(id, 2);
}

/* DTQ and mutex storage: all advertised table pointers refer to live state.
 * Creation is bounded; there is no deletion or inheritance/ceiling policy yet. */
static void init_sync(void) {
    sysmt.max_dtq = 32;
    sysmt.max_mutex = 8;
    sysmt.dtq = (uintptr_t)data_queues;
    sysmt.dtq2 = (uintptr_t)dtqstate;
    sysmt.dtq_attr = (uintptr_t)dtqattr;
    sysmt.dtq_pool = (uintptr_t)dtq_storage;
    sysmt.dtq_size = sizeof(dtq_storage);
    sysmt.mutex = (uintptr_t)mutexes;
    sysmt.mutex_attr = (uintptr_t)mtxattr;
    sysmt.task_mutex = (uintptr_t)held_mutexes;
    for (unsigned i = 1; i <= 32; ++i) {
        dtqattr[i] = 255;
        data_queues[i].wait.next = data_queues[i].wait.prev = &data_queues[i].wait;
    }
    for (unsigned i = 1; i <= 8; ++i) {
        mtxattr[i] = 255;
        mutexes[i].wait.next = mutexes[i].wait.prev = &mutexes[i].wait;
    }
    for (unsigned i = 0; i <= NTASK; ++i)
        held_mutexes[i].next = held_mutexes[i].prev = &held_mutexes[i];
}

int cre_dtq(int id, unsigned attr, unsigned capacity) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 32) return E_ID;
    if (attr > 1 || capacity > sizeof(dtq_storage)/sizeof(*dtq_storage)) return E_PAR;
    unsigned sr = lock();
    if (dtqattr[id] != 255) { unlock(sr); return E_OBJ; }
    if (capacity > sizeof(dtq_storage)/sizeof(*dtq_storage) - dtq_used) {
        unlock(sr); return E_NOMEM; /* E_NOMEM */
    }
    DataQueueCB *q = &data_queues[id];
    q->top = q->write = q->read = dtq_storage + dtq_used;
    q->end = q->top + capacity;
    q->capacity = capacity;
    dtq_used += capacity;
    dtqattr[id] = attr;
    unlock(sr);
    return E_OK;
}

static int dtq_valid(int id) {
    if (id < 1 || id > 32) return E_ID;
    return dtqattr[id] == 255 ? E_NOEXS : E_OK;
}

static void dtq_push(int id, uint32_t data) {
    DataQueueCB *q = &data_queues[id];
    *q->write++ = data;
    if (q->write == q->end) q->write = q->top;
    ++q->count;
    dtqstate[id] |= 1;
}

static uint32_t dtq_pop(int id) {
    DataQueueCB *q = &data_queues[id];
    uint32_t value = *q->read++;
    if (q->read == q->end) q->read = q->top;
    if (!--q->count) dtqstate[id] &= ~1;
    return value;
}

static int dtq_send(int id, uint32_t data) {
    DataQueueCB *q = &data_queues[id];
    if (dtqstate[id] & 4) {
        int w = (TCB *)q->wait.next - tasks;
        *waits[w].data_out = data;
        ready(w, E_OK);
        return E_OK;
    }
    if (q->count == q->capacity) return E_TMOUT;
    dtq_push(id, data);
    return E_OK;
}

int tsnd_dtq(int id, uint32_t data, int timeout) {
    int e = dtq_valid(id);
    if (e) return e;
    if ((e = check_wait(timeout))) return e;
    unsigned sr = lock();
    if (!dtq_send(id, data)) { schedule(sr); return E_OK; }
    waits[running].data = data;
    return block(sr, DTQS, id, timeout);
}

int ipsnd_dtq(int id, uint32_t data) {
    if (!non_task) return E_CTX;
    int e = dtq_valid(id);
    return e ? e : dtq_send(id, data);
}

int trcv_dtq(int id, uint32_t *data, int timeout) {
    int e = dtq_valid(id);
    if (e) return e;
    if (!data) return E_PAR;
    if ((e = check_wait(timeout))) return e;
    unsigned sr = lock();
    DataQueueCB *q = &data_queues[id];
    if (q->count) {
        *data = dtq_pop(id);
        if (dtqstate[id] & 2) {
            int w = (TCB *)q->wait.next - tasks;
            dtq_push(id, waits[w].data);
            ready(w, E_OK);
        }
        schedule(sr);
        return E_OK;
    }
    if (dtqstate[id] & 2) {
        int w = (TCB *)q->wait.next - tasks;
        *data = waits[w].data;
        ready(w, E_OK);
        schedule(sr);
        return E_OK;
    }
    waits[running].data_out = data;
    return block(sr, DTQR, id, timeout);
}

int psnd_dtq(int id, uint32_t data) { return tsnd_dtq(id, data, 0); }
int prcv_dtq(int id, uint32_t *data) { return trcv_dtq(id, data, 0); }

int cre_mtx(int id, unsigned attr) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 8) return E_ID;
    if (attr > 1) return E_PAR;
    unsigned sr = lock();
    if (mtxattr[id] != 255) { unlock(sr); return E_OBJ; }
    mtxattr[id] = attr;
    unlock(sr);
    return E_OK;
}

static void take_mutex(MutexCB *m, int id) {
    m->owner = id;
    insert_before(&held_mutexes[id], &m->held);
}

static void give_mutex(MutexCB *m) {
    unlink_node(&m->held);
    m->owner = 0;
    if (m->wait.next != &m->wait) {
        int w = (TCB *)m->wait.next - tasks;
        take_mutex(m, w);
        ready(w, E_OK);
    }
}

static void release_owned(int id) {
    Link *q = &held_mutexes[id];
    while (q->next != q) {
        MutexCB *m = (MutexCB *)((char *)q->next - offsetof(MutexCB, held));
        give_mutex(m);
    }
}

int tloc_mtx(int id, int timeout) {
    if (id < 1 || id > 8) return E_ID;
    if (mtxattr[id] == 255) return E_NOEXS;
    int e = check_wait(timeout);
    if (e) return e;
    unsigned sr = lock();
    MutexCB *m = &mutexes[id];
    if (m->owner == running) { unlock(sr); return E_OBJ; }
    if (!m->owner) {
        take_mutex(m, running);
        unlock(sr);
        return E_OK;
    }
    return block(sr, MTX, id, timeout);
}

int loc_mtx(int id) { return tloc_mtx(id, TMO_FEVR); }
int ploc_mtx(int id) { return tloc_mtx(id, TMO_POL); }

int unl_mtx(int id) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 8) return E_ID;
    if (mtxattr[id] == 255) return E_NOEXS;
    unsigned sr = lock();
    MutexCB *m = &mutexes[id];
    if (m->owner != running) { unlock(sr); return E_OBJ; }
    give_mutex(m);
    schedule(sr);
    return E_OK;
}

/* Bounded variable pool arena; in-band MBLKCB records have the vendor's
 * next/prev/used/free word order. Span includes the 16-byte header. */
typedef struct Block {
    struct Block *next, *prev;
    uint32_t used, free;
} Block;
_Static_assert(sizeof(Block) == 16, "MBLKCB");
static void init_memory(void) {
    sysmt.variable_pool = (uintptr_t)variable_pools;
    sysmt.variable_attr = (uintptr_t)mplattr;
    sysmt.variable_area = (uintptr_t)variable_area;
    sysmt.variable_size = sizeof(variable_area);
    sysmt.message_buffer = (uintptr_t)message_buffers;
    sysmt.message_buffer2 = (uintptr_t)mbfstate;
    sysmt.message_attr = (uintptr_t)mbfattr;
    sysmt.message_pool = (uintptr_t)message_area;
    sysmt.message_size = sizeof(message_area);
    for (unsigned i = 1; i <= 16; ++i) {
        mplattr[i] = mbfattr[i] = 255;
        variable_pools[i].wait.next = variable_pools[i].wait.prev = &variable_pools[i].wait;
        message_buffers[i].wait.next = message_buffers[i].wait.prev = &message_buffers[i].wait;
    }
}

static void rebuild_free(int id) {
    VariableCB *p = &variable_pools[id];
    uint8_t *end = variable_top[id] + p->size;
    Block *tail = NULL;
    p->free_head = p->free_tail = NULL;
    for (uint8_t *n = variable_top[id]; n < end;) {
        Block *b = (Block *)n;
        CHECK(b->used || b->free);
        if (!b->used) {
            /* Coalesce physically adjacent free spans. */
            while (n + b->free < end) {
                Block *next = (Block *)(n + b->free);
                if (next->used) break;
                CHECK(next->free);
                b->free += next->free;
            }
            b->prev = tail;
            b->next = NULL;
            if (tail) tail->next = b;
            else p->free_head = n;
            tail = b;
        }
        n += b->used ? b->used : b->free;
    }
    p->free_tail = (uint8_t *)tail;
}

int cre_mpl(int id, unsigned attr, unsigned bytes) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    if (attr > 1 || bytes < 24 || bytes > sizeof(variable_area)) return E_PAR;
    bytes = (bytes + 7) & ~7u;
    unsigned sr = lock();
    if (mplattr[id] != 255) { unlock(sr); return E_OBJ; }
    if (bytes > sizeof(variable_area) - variable_used) { unlock(sr); return E_NOMEM; }
    VariableCB *p = &variable_pools[id];
    variable_top[id] = variable_area + variable_used;
    variable_used += bytes;
    p->size = bytes;
    Block *b = (Block *)variable_top[id];
    b->used = 0;
    b->free = bytes;
    mplattr[id] = attr;
    rebuild_free(id);
    unlock(sr);
    return E_OK;
}

static void *alloc_mpl(int id, unsigned bytes) {
    VariableCB *p = &variable_pools[id];
    unsigned span = ((bytes + 7) & ~7u) + sizeof(Block);
    for (Block *b = (Block *)p->free_head; b; b = b->next) {
        if (b->free < span) continue;
        unsigned rest = b->free - span;
        if (rest >= 24) {
            Block *next = (Block *)((uint8_t *)b + span);
            next->used = 0;
            next->free = rest;
        } else span = b->free;
        b->used = span;
        b->free = 0;
        b->next = b->prev = NULL;
        rebuild_free(id);
        return b + 1;
    }
    return NULL;
}

int tget_mpl(int id, unsigned bytes, void **out, int timeout) {
    if (id < 1 || id > 16) return E_ID;
    if (mplattr[id] == 255) return E_NOEXS;
    if (!out || !bytes || bytes > variable_pools[id].size - sizeof(Block)) return E_PAR;
    int e = check_wait(timeout);
    if (e) return e;
    unsigned sr = lock();
    void *p = alloc_mpl(id, bytes);
    if (p) { *out = p; unlock(sr); return E_OK; }
    waits[running].data = bytes;
    waits[running].block_out = out;
    return block(sr, MPL, id, timeout);
}
int pget_mpl(int id, unsigned bytes, void **out) { return tget_mpl(id, bytes, out, 0); }

int rel_mpl(int id, void *ptr) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    if (mplattr[id] == 255) return E_NOEXS;
    unsigned sr = lock();
    VariableCB *p = &variable_pools[id];
    uint8_t *end = variable_top[id] + p->size;
    Block *found = NULL;
    for (uint8_t *n = variable_top[id]; n < end;) {
        Block *b = (Block *)n;
        if (b->used && b + 1 == ptr) { found = b; break; }
        n += b->used ? b->used : b->free;
    }
    if (!found) { unlock(sr); return E_PAR; }
    found->free = found->used;
    found->used = 0;
    rebuild_free(id);
    while (p->wait.next != &p->wait) {
        int w = (TCB *)p->wait.next - tasks;
        void *block = alloc_mpl(id, waits[w].data);
        if (!block) break;
        *waits[w].block_out = block;
        ready(w, E_OK);
    }
    schedule(sr);
    return E_OK;
}

/* Message buffers store a big-endian size followed by bytes, rounded to four.
 * A zero-byte arena implements synchronous sender/receiver rendezvous. */
static void copy_bytes(void *to, const void *from, unsigned n) {
    uint8_t *d = to;
    const uint8_t *s = from;
    while (n--) *d++ = *s++;
}
int cre_mbf(int id, unsigned attr, unsigned max_message, unsigned bytes) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    if (attr > 1 || !max_message || max_message > 4092 ||
        bytes > sizeof(message_area) || (bytes & 3)) return E_PAR;
    unsigned sr = lock();
    if (mbfattr[id] != 255) { unlock(sr); return E_OBJ; }
    if (bytes > sizeof(message_area) - message_used) { unlock(sr); return E_NOMEM; }
    MessageBufferCB *b = &message_buffers[id];
    b->top = b->read = b->write = message_area + message_used;
    b->end = b->top + bytes;
    b->size = bytes;
    b->max_message = max_message;
    message_used += bytes;
    mbfattr[id] = attr;
    unlock(sr);
    return E_OK;
}
static void put_byte(MessageBufferCB *b, uint8_t x) {
    *b->write++ = x;
    if (b->write == b->end) b->write = b->top;
}
static uint8_t get_byte(MessageBufferCB *b) {
    uint8_t x = *b->read++;
    if (b->read == b->end) b->read = b->top;
    return x;
}
static unsigned message_span(unsigned size) { return 4 + ((size + 3) & ~3u); }
static void push_message(int id, const void *msg, unsigned size) {
    MessageBufferCB *b = &message_buffers[id];
    for (int shift = 24; shift >= 0; shift -= 8) put_byte(b, size >> shift);
    const uint8_t *p = msg;
    for (unsigned i = 0; i < size; ++i) put_byte(b, p[i]);
    for (unsigned i = size; i & 3; ++i) put_byte(b, 0);
    message_fill[id] += message_span(size);
    ++b->count;
    mbfstate[id] |= 1;
}
static unsigned pop_message(int id, void *msg) {
    MessageBufferCB *b = &message_buffers[id];
    unsigned size = 0;
    for (unsigned i = 0; i < 4; ++i) size = (size << 8) | get_byte(b);
    uint8_t *p = msg;
    for (unsigned i = 0; i < size; ++i) p[i] = get_byte(b);
    for (unsigned i = size; i & 3; ++i) (void)get_byte(b);
    message_fill[id] -= message_span(size);
    if (!--b->count) mbfstate[id] &= ~1;
    return size;
}
static void fill_waiting_messages(int id) {
    MessageBufferCB *b = &message_buffers[id];
    while (mbfstate[id] & 2) {
        int w = (TCB *)b->wait.next - tasks;
        if (message_span(waits[w].data) > b->size - message_fill[id]) break;
        push_message(id, waits[w].msg_in, waits[w].data);
        ready(w, E_OK);
    }
}
int tsnd_mbf(int id, const void *message, unsigned bytes, int timeout) {
    if (id < 1 || id > 16) return E_ID;
    if (mbfattr[id] == 255) return E_NOEXS;
    MessageBufferCB *b = &message_buffers[id];
    if (!message || !bytes || bytes > b->max_message) return E_PAR;
    int e = check_wait(timeout);
    if (e) return e;
    unsigned sr = lock();
    if (mbfstate[id] & 4) {
        int w = (TCB *)b->wait.next - tasks;
        copy_bytes(waits[w].msg_out, message, bytes);
        ready(w, bytes);
    } else if (!(mbfstate[id] & 2) && message_span(bytes) <= b->size - message_fill[id]) {
        push_message(id, message, bytes);
    } else {
        waits[running].msg_in = message;
        waits[running].data = bytes;
        return block(sr, MBFS, id, timeout);
    }
    schedule(sr);
    return E_OK;
}
int trcv_mbf(int id, void *message, int timeout) {
    if (id < 1 || id > 16) return E_ID;
    if (mbfattr[id] == 255) return E_NOEXS;
    if (!message) return E_PAR;
    int e = check_wait(timeout);
    if (e) return e;
    unsigned sr = lock();
    MessageBufferCB *b = &message_buffers[id];
    unsigned size;
    if (b->count) {
        size = pop_message(id, message);
        fill_waiting_messages(id);
    } else if (mbfstate[id] & 2) {
        int w = (TCB *)b->wait.next - tasks;
        size = waits[w].data;
        copy_bytes(message, waits[w].msg_in, size);
        ready(w, E_OK);
        fill_waiting_messages(id);
    } else {
        waits[running].msg_out = message;
        return block(sr, MBFR, id, timeout);
    }
    schedule(sr);
    return size;
}
int psnd_mbf(int id, const void *message, unsigned bytes) { return tsnd_mbf(id, message, bytes, 0); }
int prcv_mbf(int id, void *message) { return trcv_mbf(id, message, 0); }

/* Mailbox empty and message-chain terminal pointers are the CB itself,
 * as observed in the original trcv_msg path at 0x80027fxx. */
int cre_mbx(int id, unsigned attr, unsigned max_priority) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    if (attr > 3 || ((attr & 2) && (!max_priority || max_priority > 16))) return E_PAR;
    unsigned sr = lock();
    if (mbxattr[id] != 255) { unlock(sr); return E_OBJ; }
    MailboxCB *m = &mailboxes[id];
    m->first = m->last = (Message *)m;
    m->max_priority = max_priority;
    m->status = mbxstate[id] = 0;
    mbxattr[id] = attr;
    unlock(sr);
    return E_OK;
}
int del_mbx(int id) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    unsigned sr = lock();
    if (mbxattr[id] == 255) { unlock(sr); return E_NOEXS; }
    MailboxCB *m = &mailboxes[id];
    while (mbxstate[id]) ready((TCB *)m->wait.next - tasks, E_DLT);
    for (Message *p = m->first; p != (Message *)m;) {
        Message *next = p->next;
        p->next = NULL;
        p = next;
    }
    m->first = m->last = (Message *)m;
    m->status = m->max_priority = 0;
    mbxattr[id] = 255;
    schedule(sr);
    return E_OK;
}

/* First-fit arena allocation among existing fixed pools. Deletion returns
 * the arena range for reuse; callers must stop using deleted pool blocks. */
int cre_mpf(int id, unsigned attr, unsigned count, unsigned bytes) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    if (attr > 1 || !count || !bytes || bytes > sizeof(fixed_area)) return E_PAR;
    bytes = (bytes + 7) & ~7u;
    if (count > sizeof(fixed_area) / 8) return E_NOMEM;
    unsigned need = count * bytes;
    if (need > sizeof(fixed_area)) return E_NOMEM;
    unsigned sr = lock();
    if (mpfattr[id] != 255) { unlock(sr); return E_OBJ; }
    uint8_t *top = fixed_area;
    while ((unsigned)(top - fixed_area) <= sizeof(fixed_area) - need) {
        uint8_t *skip = top;
        for (int i = 1; i <= 16; ++i) {
            FixedCB *p = &fixed_pools[i];
            if (mpfattr[i] != 255 && top < p->end && top + need > p->top && p->end > skip)
                skip = p->end;
        }
        if (skip == top) break;
        top = skip;
    }
    if ((unsigned)(top - fixed_area) > sizeof(fixed_area) - need) {
        unlock(sr);
        return E_NOMEM;
    }
    FixedCB *p = &fixed_pools[id];
    p->top = p->free_head = top;
    p->end = top + need;
    p->free_tail = p->end - bytes;
    p->free_count = count;
    p->block_size = bytes;
    p->status = p->exinf = 0;
    for (uint8_t *b = top; b < p->end; b += bytes)
        *(uint8_t **)b = b + bytes < p->end ? b + bytes : NULL;
    mpfattr[id] = attr;
    unlock(sr);
    return E_OK;
}
int del_mpf(int id) {
    if (non_task) return E_CTX;
    if (id < 1 || id > 16) return E_ID;
    unsigned sr = lock();
    if (mpfattr[id] == 255) { unlock(sr); return E_NOEXS; }
    FixedCB *p = &fixed_pools[id];
    while (p->wait.next != &p->wait) ready((TCB *)p->wait.next - tasks, E_DLT);
    p->top = p->end = p->free_head = p->free_tail = NULL;
    p->free_count = p->block_size = p->exinf = p->status = 0;
    mpfattr[id] = 255;
    schedule(sr);
    return E_OK;
}

/* HIOS task-local event flags: OR wait, then return the full pattern and
 * clear it. Unlike an FLGCB wait, this uses no object wait list. */
static int task_flag_id(int id) {
    if (!valid(id)) return E_ID;
    if (!tasks[id].entry) return E_NOEXS;
    return tasks[id].state & UI_ROM_DORMANT ? E_OBJ : E_OK;
}
static int set_task_flag(int id, unsigned bits) {
    int e = task_flag_id(id);
    if (e) return e;
    task_flags[id] |= bits;
    if (waits[id].why == TFL && (task_flags[id] & waits[id].mask)) {
        *waits[id].bits = task_flags[id];
        task_flags[id] = 0;
        ready(id, E_OK);
    }
    return E_OK;
}
int vset_tfl(int id, unsigned bits) {
    if (non_task) return E_CTX;
    unsigned sr = lock();
    int e = set_task_flag(id ? id : running, bits);
    if (!e) schedule(sr); else unlock(sr);
    return e;
}
int ivset_tfl(int id, unsigned bits) {
    if (!non_task) return E_CTX;
    return set_task_flag(id, bits);
}
int vclr_tfl(int id, unsigned keep) {
    if (non_task) return E_CTX;
    if (!id) id = running;
    unsigned sr = lock();
    int e = task_flag_id(id);
    if (!e) task_flags[id] &= keep;
    unlock(sr);
    return e;
}
int vtwai_tfl(unsigned mask, unsigned *out, int timeout) {
    if (!mask || !out) return E_PAR;
    int e = check_wait(timeout);
    if (e) return e;
    unsigned sr = lock();
    if (task_flags[running] & mask) {
        *out = task_flags[running];
        task_flags[running] = 0;
        unlock(sr);
        return E_OK;
    }
    waits[running].mask = mask;
    waits[running].bits = out;
    return block(sr, TFL, 0, timeout);
}
int vwai_tfl(unsigned mask, unsigned *out) { return vtwai_tfl(mask, out, TMO_FEVR); }
int vpol_tfl(unsigned mask, unsigned *out) { return vtwai_tfl(mask, out, TMO_POL); }

/* Budget charged to the interrupted running task at the configured TMU0
 * granularity. This is not sub-tick cycle accounting. */
static void advance_overrun(void) {
    if (!running || !overruns[running].status) return;
    OverrunCB *o = &overruns[running];
    if (o->remaining > TICK_UNITS) { o->remaining -= TICK_UNITS; return; }
    o->remaining = o->status = 0;
    if ((uintptr_t)overrun_handler != UINT32_MAX)
        overrun_handler(running, tasks[running].exinf);
}
int def_ovr(OverrunHandler handler) {
    if (non_task) return E_CTX;
    unsigned sr = lock();
    overrun_handler = handler ? handler : (OverrunHandler)UINT32_MAX;
    if (!handler)
        for (unsigned i=1; i<=NTASK; ++i) overruns[i] = (OverrunCB){0,0,0};
    unlock(sr);
    return E_OK;
}
static int overrun_id(int id) {
    if (!valid(id)) return E_ID;
    if (!tasks[id].entry) return E_NOEXS;
    return (uintptr_t)overrun_handler == UINT32_MAX ? E_OBJ : E_OK;
}
int sta_ovr(int id, unsigned budget) {
    if (non_task) return E_CTX;
    if (!id) id = running;
    unsigned sr = lock();
    int e = overrun_id(id);
    if (!e) overruns[id] = (OverrunCB){budget,budget,1};
    unlock(sr);
    return e;
}
int stp_ovr(int id) {
    if (non_task) return E_CTX;
    if (!id) id = running;
    unsigned sr = lock();
    int e = overrun_id(id);
    if (!e) overruns[id].budget = overruns[id].status = 0;
    unlock(sr);
    return e;
}
int ref_ovr(int id, OverrunCB *out) {
    if (non_task) return E_CTX;
    if (!out) return E_PAR;
    if (!id) id = running;
    unsigned sr = lock();
    int e = overrun_id(id);
    if (!e) *out = overruns[id];
    unlock(sr);
    return e;
}

/* A task exception executes on the target task stack. Preserve the interrupted
 * 96-byte frame above the handler's stack; TRAPA 33 returns to that frame.
 * This private trap is not the stock HIOS supervisor-call ABI. */
static void tex_entry(unsigned pattern) __attribute__((noreturn));
static void tex_entry(unsigned pattern) {
    TaskExceptionCB *x = &task_exceptions[running];
    x->handler(pattern, tasks[running].exinf);
    lock();
    __asm__ volatile("trapa #33" ::: "memory");
    panic();
}
static uint32_t *prepare_tex(uint32_t *frame) {
    TaskExceptionCB *x = &task_exceptions[running];
    if (x->status != TTEX_ENA || !x->pending || x->action ||
        (uintptr_t)x->handler == UINT32_MAX) return frame;
    CHECK(frame >= tasks[running].stack_limit + 24);
    uint32_t *newframe = frame - 24;
    for (unsigned i = 0; i < 24; ++i) newframe[i] = frame[i];
    newframe[14] = x->pending; /* R4 */
    newframe[19] = (uintptr_t)tex_entry;
    newframe[20] &= ~0xf0u; /* task exception may be preempted */
    x->pending = 0;
    x->status = TTEX_DIS;
    x->action = 1;
    x->frame = frame;
    tasks[running].sp = newframe;
    return newframe;
}
static uint32_t *return_tex(uint32_t *frame) {
    (void)frame;
    CHECK(running);
    TaskExceptionCB *x = &task_exceptions[running];
    CHECK(x->action && x->frame);
    uint32_t *original = x->frame;
    x->frame = NULL;
    x->action = 0;
    x->status = TTEX_ENA;
    return dispatch(original, 0x160);
}
static int tex_id(int id) {
    if (!valid(id)) return E_ID;
    return tasks[id].entry ? E_OK : E_NOEXS;
}
int def_tex(int id, unsigned attr, TaskExceptionHandler handler) {
    if (non_task) return E_CTX;
    if (!id) id = running;
    if (attr) return E_PAR; /* no DSP/FPU support */
    int e = tex_id(id);
    if (e) return e;
    unsigned sr = lock();
    TaskExceptionCB *x = &task_exceptions[id];
    if (x->action) { unlock(sr); return E_OBJ; }
    if (!handler || (uintptr_t)x->handler == UINT32_MAX) {
        x->pending = 0;
        x->status = TTEX_DIS;
    }
    x->handler = handler ? handler : (TaskExceptionHandler)UINT32_MAX;
    task_exception_attrs[id] = attr;
    unlock(sr);
    return E_OK;
}
static int raise_tex(int id, unsigned pattern) {
    int e = tex_id(id);
    if (e) return e;
    if (!pattern) return E_PAR;
    TaskExceptionCB *x = &task_exceptions[id];
    if ((tasks[id].state & UI_ROM_DORMANT) || (uintptr_t)x->handler == UINT32_MAX)
        return E_OBJ;
    x->pending |= pattern;
    return E_OK;
}
int ras_tex(int id, unsigned pattern) {
    if (non_task) return E_CTX;
    unsigned sr = lock();
    int e = raise_tex(id ? id : running, pattern);
    if (!e) schedule(sr); else unlock(sr);
    return e;
}
int iras_tex(int id, unsigned pattern) {
    if (!non_task) return E_CTX;
    return raise_tex(id, pattern);
}
int dis_tex(void) {
    if (non_task) return E_CTX;
    unsigned sr = lock();
    TaskExceptionCB *x = &task_exceptions[running];
    if ((uintptr_t)x->handler == UINT32_MAX) { unlock(sr); return E_OBJ; }
    x->status = TTEX_DIS;
    unlock(sr);
    return E_OK;
}
int ena_tex(void) {
    if (non_task) return E_CTX;
    unsigned sr = lock();
    TaskExceptionCB *x = &task_exceptions[running];
    if ((uintptr_t)x->handler == UINT32_MAX) { unlock(sr); return E_OBJ; }
    x->status = TTEX_ENA;
    schedule(sr);
    return E_OK;
}
int sns_tex(void) {
    if (!running) return 1;
    TaskExceptionCB *x = &task_exceptions[running];
    return (uintptr_t)x->handler == UINT32_MAX || x->status != TTEX_ENA;
}
int ref_tex(int id, unsigned *status, unsigned *pending) {
    if (non_task) return E_CTX;
    if (!status || !pending) return E_PAR;
    if (!id) id = running;
    int e = tex_id(id);
    if (e) return e;
    unsigned sr = lock();
    TaskExceptionCB *x = &task_exceptions[id];
    if ((uintptr_t)x->handler == UINT32_MAX) { unlock(sr); return E_OBJ; }
    *status = x->status;
    *pending = x->pending;
    unlock(sr);
    return E_OK;
}

/* 7002's SYSMT +24 and +28 alias the same INI stream. The object part
 * of this stream is empty in stock; the two stack bounds follow it.
 * The reconstructed object configuration is initialized separately,
 * as before. These are relocated copies, not a copied ROM image. */
static void init_boot_tables(void) {
    boot_debug_ready = KERNEL_NOT_READY;
    sysmt.debug_ready = (uintptr_t)&boot_debug_ready;
    boot_init_words[0] = BOOT_INI;
    boot_init_words[1] = BOOT_ENI;
    boot_init_words[2] = (uintptr_t)tasks[1].stack_limit;
    boot_init_words[3] = (uintptr_t)(tasks[1].stack_limit + 512);
    boot_init_words[4] = 0;
    boot_init_words[5] = BOOT_ENI;
    sysmt.init_sp = sysmt.init_blocks = (uintptr_t)boot_init_words;
    boot_handlers[0] = boot_system_handlers[0] = 0;
    boot_handlers[1] = boot_system_handlers[1] = BOOT_ENI;
    sysmt.init_handlers = (uintptr_t)boot_handlers;
    sysmt.system_init = (uintptr_t)boot_system_handlers;
    boot_prefetch[0] = BOOT_ENI;
    boot_prefetch[1] = 0;
    sysmt.prefetch = (uintptr_t)boot_prefetch;
    /* Stock 7002 has no trace arena: TBACB is present but its base is zero. */
    boot_trace_base = 0;
    sysmt.trace_base = (uintptr_t)&boot_trace_base;
    CHECK(sysmt.trace_init == UINT32_MAX);
}
static void run_init_list(uint32_t *list) {
    while (list[1] != BOOT_ENI) {
        void (*handler)(unsigned) = (void *)list[1];
        handler(list[0]);
        list += 2;
    }
}
static void finish_boot_tables(void) {
    const uint32_t *records = (const uint32_t *)sysmt.init_blocks;
    CHECK(records[0] == BOOT_INI && records[1] == BOOT_ENI && records[5] == BOOT_ENI);
    const uint32_t *range = (const uint32_t *)sysmt.prefetch;
    /* Original ROM terminates this table immediately. Honor future
       nonempty lists, but the normal 7002 path issues no PREFs. */
    while (range[0] != BOOT_ENI) {
        for (uintptr_t addr = range[0], end = addr + range[1]; addr < end; addr += 32)
            __asm__ volatile("pref @%0" :: "r"(addr) : "memory");
        range += 2;
    }
    run_init_list((uint32_t *)sysmt.system_init);
    run_init_list((uint32_t *)sysmt.init_handlers);
    boot_debug_ready = KERNEL_READY;
}
