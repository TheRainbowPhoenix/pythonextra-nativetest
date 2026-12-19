/* Two static tasks, one system call, one timer. No C library. */
#define REG8(a)  (*(volatile unsigned char *)(a))
#define REG16(a) (*(volatile unsigned short *)(a))
#define REG32(a) (*(volatile unsigned *)(a))

typedef struct {
    unsigned r[15], macl, mach, pr, pc, sr;
} Frame;

static Frame *saved[2];
static unsigned current, delay;
static struct {
    unsigned stack[108];
    Frame initial;
} task_b_stack __attribute__((aligned(8)));

extern void dly_tsk(unsigned ticks);

static void print(const char *s) {
    while (*s) {
        while ((REG16(0xa441001c) >> 8) >= 16) {}
        REG8(0xa441000c) = *s++;
    }
}

static void halt(const char *message) {
    print(message);
    for (;;) __asm__ volatile("sleep");
}

/* Called on the interrupted task's stack. A outranks B whenever ready. */
Frame *schedule(Frame *frame, unsigned event) {
    saved[current] = frame;
    if (event == 0x160 && current == 0) {
        delay = frame->r[4];             /* A called dly_tsk */
    } else if (event == 0x400) {
        REG16(0xa4490010) = 0x23;        /* acknowledge TMU0 */
        if (delay) --delay;
    } else {
        halt("FAULT\n");
    }
    current = delay ? 1 : 0;
    return saved[current];
}

/* B never yields. Its local counter must survive every preemption. */
static volatile unsigned request, reply;

static void task_b(void) {
    unsigned count = 0;
    for (;;) {
        if (request != count) {
            print("B");
            reply = ++count;
        }
    }
}

static void task_a(void) {
    for (unsigned round = 1; round <= 3; ++round) {
        print("A");
        request = round;
        dly_tsk(3);
        if (reply != round) halt("FAIL\n");
    }
    halt("A\nPASS\n");
}

void boot(void) {
    REG16(0xa4410008) = 0x20;           /* SCIF transmit */
    print("cITRON\n");

    /* A uses the boot stack. Give B a fake interrupt return frame. */
    saved[1] = &task_b_stack.initial;
    saved[1]->pc = (unsigned)task_b;
    saved[1]->sr = 0x40000000;

    REG8(0xa4490004) = 0;
    REG32(0xa4490008) = 244;            /* reload */
    REG32(0xa449000c) = 244;            /* counter */
    REG16(0xa4490010) = 0x23;           /* interrupt enabled, P/256 */
    REG16(0xa4080000) = 0xd000;         /* priority 13 */
    REG8(0xa40800d0) = 0x10;            /* unmask TMU0 */
    REG8(0xa4490004) = 1;
    __asm__ volatile("ldc %0,sr" : : "r"(0x40000000u) : "memory");
    task_a();
}
