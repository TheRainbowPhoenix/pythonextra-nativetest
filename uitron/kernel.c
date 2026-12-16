#include "kernel.h"

enum wait { NONE, SLEEP, DELAY, SEM, FLAG, MBX, POOL };

typedef struct {
    enum wait why;
    unsigned order, mask, *bits;
    int any, result, wakeup;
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

static void ready(int id, int result) {
    TCB *t = &tasks[id];
    t->state = TTS_RDY;
    t->left = t->object = 0;
    waits[id].why = NONE;
    waits[id].order = ++sequence;
    waits[id].result = result;
}

static void launch(int id) {
    TCB *t = &tasks[id];
    t->priority = t->base = t->initial;
    waits[id].wakeup = 0;
    t->sp = t->top - 24;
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
    t->state = TTS_DMT;
    // Rebuild a queued activation on the interrupt stack after saving this one.
    __asm__ volatile("trapa #32" ::: "memory");
    panic();
}

void kernel_init(void) {
    for (int i = 1; i <= 11; i++) {
        sem[i] = capacity[i];
    }
    launch(0);
    for (int i = 1; i <= NTASK; i++) {
        tasks[i].state = TTS_DMT;
    }
    launch(1);
}

uint32_t *dispatch(uint32_t *frame, unsigned event) {
    TCB *old = &tasks[running];
    if (old->state == TTS_RUN || old->state == TTS_WAI) {
        old->sp = frame;
    }
    if (old->state == TTS_DMT && old->activations) {
        old->activations--;
        launch(running);
    }
    if (event != 0x160) {
        non_task = 1;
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
        for (int i = 1; i <= NTASK; i++) {
            TCB *t = &tasks[i];
            if (t->state == TTS_WAI && t->left != UINT32_MAX && --t->left == 0) {
                ready(i, waits[i].why == DELAY ? 0 : E_TMOUT);
            }
        }
        if (period && --period == 0) {
            period = 500;
            cyclic();
        }
    }
    non_task = 0;
    if (disabled) {
        return frame;
    }
    if (old->state == TTS_RUN) {
        old->state = TTS_RDY;
    }
    int best = 0;
    for (int i = 1; i <= NTASK; i++) {
        TCB *t = &tasks[i];
        if (t->state != TTS_RDY) {
            continue;
        }
        if (t->priority < tasks[best].priority ||
            (t->priority == tasks[best].priority && older(i, best))) {
            best = i;
        }
    }
    running = best;
    tasks[best].state = TTS_RUN;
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
    tasks[id].top = stacks[id - STATIC_TASKS - 1] + 512;
    tasks[id].state = TTS_DMT;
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
    if (tasks[id].state == TTS_DMT) {
        launch(id);
    } else if (tasks[id].activations == 255) {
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
    int first = 0;
    for (int i = 1; i <= NTASK; i++) {
        if (tasks[i].priority == pri && (tasks[i].state & (TTS_RDY | TTS_RUN)) &&
            (!first || older(i, first))) {
            first = i;
        }
    }
    if (first) {
        waits[first].order = ++sequence;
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
    tasks[i].state = TTS_WAI;
    tasks[i].left = timeout;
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
    if (waits[running].wakeup) {
        waits[running].wakeup--;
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
    if (tasks[id].state == TTS_DMT) {
        r = E_OBJ;
    } else if (waits[id].why == SLEEP) {
        ready(id, 0);
    } else if (waits[id].wakeup == 255) {
        r = E_QOVR;
    } else {
        waits[id].wakeup++;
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
    if (tasks[id].state != TTS_WAI) {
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
