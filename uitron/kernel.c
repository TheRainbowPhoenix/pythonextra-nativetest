#include "kernel.h"

enum wait { NONE, SLEEP, DELAY, SEM, FLAG, MBX, POOL };

typedef struct {
    enum wait why;
    unsigned order, mask, *bits;
    int any, result;
    Message **mail;
    void **block_out;
} Wait;

TCB tasks[NTASK + 1];
static Wait waits[NTASK + 1];
static int running, disabled;
static unsigned sequence, flags[6], sem[12];
static const unsigned capacity[] = {0, 0, 1, 3, 1, 1, 0, 1, 1, 1, 1, 1};
static const unsigned attr[] = {0, 6, 4, 4, 6, 0};
static unsigned period;
static Message *head[7];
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
static InterruptHandler handlers[128];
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
    handlers[event >> 5] = handler;
    unlock(sr);
    return E_OK;
}

unsigned interrupt_count(unsigned event) {
    return valid_event(event) ? counts[event >> 5] : 0;
}

static void schedule(unsigned sr) {
    if (!disabled) {
        __asm__ volatile("trapa #32" ::: "memory");
    }
    unlock(sr);
}

static int older(int a, int b) {
    return (int)(waits[a].order - waits[b].order) < 0;
}

ui_rom_syscb syscb;
ui_rom_sysmt sysmt;
ui_rom_timer timer;
static Link queues[16];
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
    if (t == tasks) {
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
    Link *end = &timer.timeouts, *pos = end->next;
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
    TCB *t = &tasks[id];
    if (t->state & UI_ROM_TIMER) {
        Link *next = t->timeout.next;
        if (next != &timer.timeouts) {
            timed(next)->left += t->left;
        }
        unlink_node(&t->timeout);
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
    TCB *t = &tasks[id];
    t->priority = t->base = t->initial;
    t->state = 0;
    t->restore = 2;
    t->sp = t->stack_limit + 512 - 24;
    for (int i = 0; i < 24; i++) {
        t->sp[i] = 0;
    }
    extern void task_start(void);
    t->sp[19] = (uintptr_t)task_start;
    t->sp[20] = 0x40000000;
    ready(id, 0);
}

void task_start(void) {
    TCB *t = &tasks[running];
    t->entry();
    lock();
    disabled = 0;
    dequeue(t);
    t->state = UI_ROM_DORMANT;
    // Rebuild a queued activation on the interrupt stack after saving this one.
    __asm__ volatile("trapa #32" ::: "memory");
    panic();
}

void kernel_init(void) {
    for (int i = 0; i < 16; i++) {
        queues[i].next = queues[i].prev = &queues[i];
    }
    timer.timeouts.next = timer.timeouts.prev = &timer.timeouts;
    syscb.max_priority = 15;
    sysmt.max_task = NTASK;
    sysmt.static_task = STATIC_TASKS;
    sysmt.max_priority = 15;
    sysmt.max_flag = 5;
    sysmt.max_sem = 11;
    sysmt.max_mbx = 6;
    sysmt.max_mpf = 5;
    sysmt.max_cyc = 1;
    sysmt.max_message_priority = 8;
    sysmt.syscb = (uintptr_t)&syscb;
    sysmt.tcb = (uintptr_t)tasks;
    sysmt.ready_queue = (uintptr_t)queues;
    sysmt.ready_priority = (uintptr_t)&priorities;
    sysmt.timer = (uintptr_t)&timer;
    sysmt.tick_numerator = sysmt.tick_denominator = 1;

    for (int i = 1; i <= 11; i++) {
        sem[i] = capacity[i];
    }
    launch(0);
    for (int i = 1; i <= NTASK; i++) {
        tasks[i].state = UI_ROM_DORMANT;
    }
    launch(1);
}

uint32_t *dispatch(uint32_t *frame, unsigned event) {
    TCB *old = &tasks[running];
    if (syscb.current_tcb && old->state != UI_ROM_DORMANT) {
        old->sp = frame;
        old->restore = 1;
    }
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
        if (event != 0x400) {
            InterruptHandler handler = handlers[index];
            CHECK(handler);
            handler(event);
        }
    }
    if (event == 0x400) {
        *(volatile uint16_t *)0xa4490010 = 0x23;
        ++ticks;
        timer_tick();
        timer.clock_low = ticks;
        if (!ticks) {
            timer.clock_high++;
        }
        Link *end = &timer.timeouts;
        if (end->next != end) {
            timed(end->next)->left--;
            while (end->next != end && !timed(end->next)->left) {
                int i = timed(end->next) - tasks;
                ready(i, waits[i].why == DELAY ? 0 : E_TMOUT);
            }
        }
        if (period && --period == 0) {
            period = 500;
            cyclic();
        }
    }
    non_task = 0;
    int best = 0;
    for (int p = 1; p <= 15; p++) {
        if (priorities.bits[0] & (0x80000000u >> p)) {
            best = (TCB *)queues[p].next - tasks;
            break;
        }
    }
    syscb.next_tcb = (uintptr_t)&tasks[best];
    syscb.dispatch_request = best != running ? 2 : 0;
    if (disabled) {
        return frame;
    }
    running = best;
    syscb.current_tcb = syscb.next_tcb;
    syscb.dispatch_request = 0;
    return tasks[best].sp;
}

static int valid(int id) {
    return id >= 1 && id <= NTASK;
}

// Bounded creation for the application layer, each slot owns a private stack.
int cre_tsk(int id, int priority, void (*entry)(void)) {
    if (non_task) {
        return E_CTX;
    }
    static uint32_t stacks[NTASK - STATIC_TASKS][512] __attribute__((aligned(8)));
    if (!valid(id)) {
        return E_ID;
    }
    if (!entry || priority < 1 || priority > 15) {
        return E_PAR;
    }
    unsigned sr = lock();
    if (id <= STATIC_TASKS || tasks[id].entry) {
        unlock(sr);
        return E_OBJ;
    }
    tasks[id].entry = entry;
    tasks[id].initial = priority;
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
    if (pri < 1 || pri > 15) {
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

static int block(unsigned sr, enum wait why, int obj, int timeout) {
    if (!timeout) {
        unlock(sr);
        return E_TMOUT;
    }
    int i = running;
    waits[i].why = why;
    waits[i].order = ++sequence;
    tasks[i].object = obj;
    TCB *t = &tasks[i];
    dequeue(t);
    static const unsigned reasons[] = {0,          UI_ROM_SLEEP, UI_ROM_DELAY, UI_ROM_SEM,
                                       UI_ROM_FLG, 0x10000,      0x80000};
    t->state |= UI_ROM_WAIT | reasons[why];
    if (timeout > 0) {
        arm(t, timeout);
    }
    schedule(sr);
    return waits[i].result;
}

static int waiter(enum wait why, int id, int priority) {
    int w = 0;
    for (int i = 1; i <= NTASK; i++) {
        if (waits[i].why == why && tasks[i].object == (unsigned)id &&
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

int sta_cyc(int id) {
    if (non_task) {
        return E_CTX;
    }
    if (id != 1) {
        return E_ID;
    }
    unsigned sr = lock();
    if (!period) {
        period = 500;
    }
    unlock(sr);
    return 0;
}

int stp_cyc(int id) {
    if (non_task) {
        return E_CTX;
    }
    if (id != 1) {
        return E_ID;
    }
    unsigned sr = lock();
    period = 0;
    unlock(sr);
    return 0;
}

int twai_sem(int id, int timeout) {
    if (id < 1 || id > 11) {
        return E_ID;
    }
    if (!capacity[id]) {
        return E_NOEXS;
    }
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    if (sem[id]) {
        sem[id]--;
        unlock(sr);
        return 0;
    }
    return block(sr, SEM, id, timeout);
}

static int signal_sem(int id) {
    if (id < 1 || id > 11) {
        return E_ID;
    }
    if (!capacity[id]) {
        return E_NOEXS;
    }
    int w = waiter(SEM, id, id == 2 || id == 5), r = 0;
    if (w) {
        ready(w, 0);
    } else if (sem[id] == capacity[id]) {
        r = E_QOVR;
    } else {
        sem[id]++;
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
    if (any ? !(flags[id] & mask) : (flags[id] & mask) != mask) {
        return 0;
    }
    *bits = flags[id];
    if (attr[id] & 4) {
        flags[id] = 0;
    }
    return 1;
}

int twai_flg(int id, unsigned mask, int any, unsigned *bits, int timeout) {
    if (id < 1 || id > 5) {
        return E_ID;
    }
    if (!mask || !bits || (any != 0 && any != 1)) {
        return E_PAR;
    }
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    if (!(attr[id] & 2) && waiter(FLAG, id, 0)) {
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
    if (id < 1 || id > 5) {
        return E_ID;
    }
    flags[id] |= bits;
    int winner = 0;
    for (int i = 1; i <= NTASK; i++) {
        Wait *w = &waits[i];
        if (w->why == FLAG && tasks[i].object == (unsigned)id &&
            (w->any ? (flags[id] & w->mask) != 0 : (flags[id] & w->mask) == w->mask) &&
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
    if (id < 1 || id > 5) {
        return E_ID;
    }
    unsigned sr = lock();
    flags[id] &= keep;
    unlock(sr);
    return 0;
}

int trcv_mbx(int id, Message **msg, int timeout) {
    if (id < 1 || id > 6) {
        return E_ID;
    }
    if (!msg) {
        return E_PAR;
    }
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
    unsigned sr = lock();
    if (head[id]) {
        *msg = head[id];
        head[id] = (*msg)->next;
        unlock(sr);
        return 0;
    }
    waits[running].mail = msg;
    return block(sr, MBX, id, timeout);
}

int isnd_mbx(int id, Message *msg) {
    if (id < 1 || id > 6) {
        return E_ID;
    }
    if (!msg || msg->priority < 1 || msg->priority > 8) {
        return E_PAR;
    }

    int w = waiter(MBX, id, 0);
    if (w) {
        *waits[w].mail = msg;
        ready(w, 0);
    } else {
        Message **p = &head[id];
        while (*p && (*p)->priority <= msg->priority) {
            p = &(*p)->next;
        }
        msg->next = *p;
        *p = msg;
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

// Static 96-byte fixed pools, in ROM descriptor order.
static unsigned char blocks[66][96] __attribute__((aligned(8)));
static const unsigned start[] = {0, 0, 16, 18, 34, 34, 50, 66};
static unsigned char used[66];

int ipget_mpf(int id, void **out) {
    if (id < 1 || id > 6) {
        return E_ID;
    }
    if (id == 4) {
        return E_NOEXS;
    }
    if (!out) {
        return E_PAR;
    }

    for (unsigned i = start[id]; i < start[id + 1]; i++) {
        if (!used[i]) {
            used[i] = 1;
            *out = blocks[i];

            return 0;
        }
    }
    return E_TMOUT;
}

int tget_mpf(int id, void **out, int timeout) {
    if (check_wait(timeout)) {
        return check_wait(timeout);
    }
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
    if (non_task) {
        return E_CTX;
    }
    if (id < 1 || id > 6) {
        return E_ID;
    }
    if (id == 4) {
        return E_NOEXS;
    }
    unsigned sr = lock();
    for (unsigned i = start[id]; i < start[id + 1]; i++) {
        if (ptr == blocks[i] && used[i]) {
            int w = waiter(POOL, id, 0);
            if (w) {
                *waits[w].block_out = ptr;
                ready(w, 0);
            } else {
                used[i] = 0;
            }
            schedule(sr);
            return 0;
        }
    }
    unlock(sr);
    return E_PAR;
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
    TCB *t = &tasks[id];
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
