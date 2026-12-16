#pragma once
#include <stddef.h>
#include <stdint.h>

enum {
    E_OK = 0,

    E_ID = -18,
    E_PAR = -17,
    E_CTX = -25,
    E_ILUSE = -28,
    E_NOEXS = -42,
    E_NOMEM = -33,
    E_DLT = -51,
    E_OBJ = -41,
    E_QOVR = -43,
    E_RLWAI = -49,
    E_TMOUT = -50,
    TMO_FEVR = -1,
    TMO_POL = 0,
    TTS_RUN = 1,
    TTS_RDY = 2,
    TTS_WAI = 4,
    TTS_DMT = 16
};

enum { STATIC_TASKS = 6, NTASK = 48, TICK_UNITS = 500, MAX_PRI = 16 };

typedef struct message {
    struct message *next;
    int16_t priority;
    uint16_t reserved;
    int source, destination, type, pool;
    uint32_t payload[13];
} Message;

_Static_assert(sizeof(Message) == 0x4c && offsetof(Message, type) == 16, "PVOS envelope");
int isnd_mbx(int, Message *);
int ipget_mpf(int, void **);
void timer_tick(void);
typedef void (*InterruptHandler)(unsigned);
int def_inh(unsigned event, InterruptHandler handler);
int sns_ctx(void);
int get_tid(int *id);
unsigned interrupt_count(unsigned event);
void device_irq(unsigned event);

typedef struct Link {
    struct Link *next, *prev;
} Link;

typedef struct {
    uint32_t bits[8];
} ui_rom_ready_priority;

typedef struct {
    uint32_t next, prev, pattern, status;
} ui_rom_flag;

typedef struct {
    uint32_t next;

    union {
        uint32_t prev, count;
    } u;

    uint32_t max, status;
} ui_rom_sem;

/* Layouts independently recovered from HI7700 offsets and 7002 tables. */
typedef struct {
    union { Link wait; struct { Message *first, *last; }; };
    uint16_t max_priority, reserved;
    uint32_t status;
} MailboxCB;
typedef struct {
    Link wait;
    uint8_t *top, *end, *free_head, *free_tail;
    uint32_t free_count, block_size, exinf, status;
} FixedCB;
_Static_assert(sizeof(MailboxCB) == 16 && offsetof(MailboxCB, status) == 12, "MBXCB1");
_Static_assert(sizeof(FixedCB) == 40 && offsetof(FixedCB, free_count) == 24, "MPFCB");
extern MailboxCB mailboxes[17];
extern FixedCB fixed_pools[17];
int cre_mbx(int id, unsigned attr, unsigned max_priority);
int del_mbx(int id);
int cre_mpf(int id, unsigned attr, unsigned count, unsigned bytes);
int del_mpf(int id);
typedef struct {
    Link wait;
    uint32_t *top, *end, *write, *read;
    uint32_t count, capacity, status;
} DataQueueCB;
typedef struct {
    Link wait;
    uint16_t owner, ceiling;
    Link held;
    uint32_t status;
} MutexCB;
_Static_assert(sizeof(DataQueueCB) == 36 && offsetof(DataQueueCB, count) == 24, "DTQCB1");
_Static_assert(sizeof(MutexCB) == 24 && offsetof(MutexCB, held) == 12, "MTXCB");
extern DataQueueCB data_queues[33];
extern MutexCB mutexes[9];
typedef struct {
    Link wait;
    uint8_t *free_head, *free_tail;
    uint32_t size, exinf, status;
} VariableCB;
typedef struct {
    Link wait;
    uint8_t *top, *end, *read, *write;
    uint32_t max_message, size, count, status;
} MessageBufferCB;
_Static_assert(sizeof(VariableCB) == 28 && offsetof(VariableCB, status) == 24, "MPLCB");
_Static_assert(sizeof(MessageBufferCB) == 40 && offsetof(MessageBufferCB, count) == 32, "MBFCB1");
extern VariableCB variable_pools[17];
extern MessageBufferCB message_buffers[17];
int cre_mpl(int id, unsigned attr, unsigned bytes);
int tget_mpl(int id, unsigned bytes, void **out, int timeout);
int pget_mpl(int id, unsigned bytes, void **out);
int rel_mpl(int id, void *ptr);
int cre_mbf(int id, unsigned attr, unsigned max_message, unsigned bytes);
int tsnd_mbf(int id, const void *message, unsigned bytes, int timeout);
int trcv_mbf(int id, void *message, int timeout);
int psnd_mbf(int id, const void *message, unsigned bytes);
int prcv_mbf(int id, void *message);
int cre_dtq(int id, unsigned attr, unsigned capacity);
int tsnd_dtq(int id, uint32_t data, int timeout);
int trcv_dtq(int id, uint32_t *data, int timeout);
int psnd_dtq(int id, uint32_t data);
int prcv_dtq(int id, uint32_t *data);
int ipsnd_dtq(int id, uint32_t data);
int cre_mtx(int id, unsigned attr);
int tloc_mtx(int id, int timeout);
int loc_mtx(int id);
int ploc_mtx(int id);
int unl_mtx(int id);

typedef struct {
    Link timeouts;
    Link cyclics, alarms;
    uint32_t clock_low;
    uint16_t clock_high, status;
} Timer7002;

typedef struct {
    Timer7002 live;
    uint32_t optimized_initial, optimized_remaining, long_tick, optimized_count, normal_count;
} ui_rom_timer;

enum {
    UI_ROM_READY = 0x100,
    UI_ROM_WAIT = 0x200,
    UI_ROM_SUSPEND = 0x400,
    UI_ROM_DORMANT = 0x800,
    UI_ROM_SLEEP = 0x1000,
    UI_ROM_DELAY = 0x2000,
    UI_ROM_SEM = 0x4000,
    UI_ROM_FLG = 0x8000,
    UI_ROM_SDTQ = 0x00010000,
    UI_ROM_RDTQ = 0x00020000,
    UI_ROM_MBX = 0x00040000,
    UI_ROM_MTX = 0x00080000,
    UI_ROM_SMBF = 0x00100000,
    UI_ROM_RMBF = 0x00200000,
    UI_ROM_MPF = 0x00400000,
    UI_ROM_MPL = 0x00800000,
    UI_ROM_TFL = 0x01000000,
    UI_ROM_TIMER = 0x08000000,
    UI_ROM_WAKE_MASK = 0xf,
    UI_ROM_SUS_MASK = 0xf0
};

typedef struct {
    uint32_t current_tcb, quantum;
    uint8_t dispatch_request, kernel_exec, hook, interrupt_mask;
    uint32_t next_tcb, max_priority;
    uint16_t system_status;
    int16_t coprocessor_id;
    uint32_t dispatch, dispatch_switch, irq_count, lock_sr;
} ui_rom_syscb;

/* SYSMT prefix and offsets confirmed against fw3070.bin +0x633b74.
 * Unsupported sections retain the exact offsets but are not advertised. */
typedef struct {
    uint32_t kernel_mask;
    int16_t timer_interval;
    uint8_t upper_nest, lower_nest;
    int16_t max_task, static_task, max_priority, max_flag, max_sem, max_mbx, max_mbf, max_mpl,
        max_mpf, max_cyc, max_alm, max_svc;
    uint16_t max_iodev, reserved;
    uint32_t init_sp, init_blocks, init_end, init_handlers, trace_stack, kernel_stack;
    uint32_t syscb, ready_priority, ready_queue, tcb;
    uint32_t reserved_04c, task_flags, time_quantum, quantum, stack_sizes, reserved_060;
    uint32_t flag, flagattr, sem, semattr;
    uint32_t mailbox, mailbox2, mailbox_attr, message_buffer, message_buffer2, message_attr,
        variable_pool, variable_attr, fixed_pool, fixed_attr;
    uint32_t timer;
    uint32_t cyclic_table, alarm_table, svc_table, cyclic_aux;
    uint32_t stack_pool, message_pool, variable_area, fixed_area, vector_pool;
    uint32_t object_names[9], trace_init, trace_base, reserved_0f0;
    uint32_t stack_size, message_size, variable_size, fixed_size, expansion[4];
    uint32_t trap_pool, vector_table, page_size, max_pages, physical_blocks, page_pool,
        page_blocks, physical_pages, physical_pool, pages;
    uint32_t virtual_start, virtual_end, physical_start, physical_end, tlb_geometry;
    uint32_t interrupt_stack, page_index, page_table, cache_geometry;
    uint32_t task_attr, svc_attr, stdio_attr, prefetch, system_init, debug_ready, trace_mode,
        trace_control;
    uint16_t debug_queue, debug_period;
    uint32_t debug_memory, timer_stack, exception_table, exception_attr;
    uint16_t max_dtq, max_mutex;
    uint32_t dtq, dtq2, dtq_attr, dtq_pool, dtq_size, mutex, mutex_attr, task_mutex, overrun,
        overrun_handler;
    uint32_t tick_numerator, tick_denominator;
    int16_t max_message_priority;
    uint16_t reserved6;
    uint32_t cache;
} ui_rom_sysmt;

_Static_assert(sizeof(ui_rom_timer) == 52 && sizeof(Timer7002) == 32 &&
                   offsetof(Timer7002, status) == 30,
               "timer");
_Static_assert(sizeof(ui_rom_syscb) == 40 && offsetof(ui_rom_syscb, next_tcb) == 12 &&
                   offsetof(ui_rom_syscb, max_priority) == 16,
               "SYSCB");
_Static_assert(sizeof(ui_rom_sysmt) == 0x1d0 && offsetof(ui_rom_sysmt, max_task) == 8 &&
                   offsetof(ui_rom_sysmt, syscb) == 0x3c &&
                   offsetof(ui_rom_sysmt, tcb) == 0x48 &&
                   offsetof(ui_rom_sysmt, flag) == 0x64 &&
                   offsetof(ui_rom_sysmt, sem) == 0x6c &&
                   offsetof(ui_rom_sysmt, timer) == 0x9c &&
                   offsetof(ui_rom_sysmt, tick_numerator) == 0x1c0,
               "SYSMT");

_Static_assert(offsetof(ui_rom_sysmt, stack_size) == 0xf4 &&
                   offsetof(ui_rom_sysmt, interrupt_stack) == 0x150 &&
                   offsetof(ui_rom_sysmt, max_dtq) == 0x194,
               "SYSMT extensions");
_Static_assert(offsetof(ui_rom_syscb, dispatch) == 24 &&
                   offsetof(ui_rom_syscb, dispatch_switch) == 28 &&
                   offsetof(ui_rom_syscb, irq_count) == 32,
               "dispatch vectors");

static inline void advance_clock(Timer7002 *clock, unsigned step) {
    clock->clock_low += step;
    if (clock->clock_low < step) {
        clock->clock_high = (clock->clock_high + 1) & 0x7fff;
    }
}

extern ui_rom_syscb syscb;
extern ui_rom_sysmt sysmt;
/* Markers in the original 7002 empty initialization streams. */
#define BOOT_INI UINT32_C(0x26494e49)
#define BOOT_ENI UINT32_C(0x26454e49)
#define KERNEL_NOT_READY UINT32_C(0xcd7e0000)
#define KERNEL_READY UINT32_C(0xcd7e0001)
extern uint32_t boot_init_words[6], boot_debug_ready, boot_trace_base;
typedef struct { uint32_t address, sr; } VectorEntry;
typedef struct { VectorEntry *interrupts, *traps; } VectorCB;
typedef struct { uint32_t carry, queued; } CyclicAux;
typedef struct { uint32_t budget, remaining, status; } OverrunCB;
typedef void (*OverrunHandler)(int id, unsigned exinf);
_Static_assert(sizeof(VectorEntry) == 8 && sizeof(VectorCB) == 8 &&
               sizeof(CyclicAux) == 8 && sizeof(OverrunCB) == 12, "HIOS extension ABI");
extern VectorCB vector_cb;
extern VectorEntry interrupt_vectors[128], trap_vectors[128];
extern uint32_t task_flags[NTASK+1];
extern uint8_t task_attrs[NTASK+1];
extern CyclicAux cyclic_aux[5];
extern OverrunCB overruns[NTASK+1];
typedef void (*TaskExceptionHandler)(unsigned pattern, unsigned exinf);
typedef struct {
    TaskExceptionHandler handler;
    uint32_t pending;
    uint16_t status, action;
    uint32_t *frame;
} TaskExceptionCB;
_Static_assert(sizeof(TaskExceptionCB) == 16 && offsetof(TaskExceptionCB, frame) == 12,
               "TEXCB");
enum { TTEX_DIS = 1, TTEX_ENA = 2 };
extern TaskExceptionCB task_exceptions[NTASK+1];
extern uint8_t task_exception_attrs[NTASK+1];
int def_tex(int id, unsigned attr, TaskExceptionHandler handler);
int ras_tex(int id, unsigned pattern);
int iras_tex(int id, unsigned pattern);
int dis_tex(void);
int ena_tex(void);
int sns_tex(void);
int ref_tex(int id, unsigned *status, unsigned *pending);
int vset_tfl(int id, unsigned pattern);
int ivset_tfl(int id, unsigned pattern);
int vclr_tfl(int id, unsigned keep);
int vtwai_tfl(unsigned mask, unsigned *out, int timeout);
int vwai_tfl(unsigned mask, unsigned *out);
int vpol_tfl(unsigned mask, unsigned *out);
int def_ovr(OverrunHandler handler);
int sta_ovr(int id, unsigned budget);
int stp_ovr(int id);
int ref_ovr(int id, OverrunCB *out);
typedef void (*AlarmHandler)(unsigned);
int cre_alm(int id, AlarmHandler handler, unsigned exinf);
int sta_alm(int id, unsigned delay);
int stp_alm(int id);

int sus_tsk(int);
int rsm_tsk(int);
int frsm_tsk(int);

typedef struct {
    Link node;
    uint8_t restore, initial;
    uint16_t priority;
    uint32_t state, ready, queue, bit, *sp;

    // fw3070 SYSMT +0x9c points into the unused slot zero at +32.
    union {
        Timer7002 clock;

        struct {
            Link timeout;
            uint32_t left, object;
            uint8_t pending, activations, base, pattern;
            uint32_t *stack_limit;
            void (*entry)(void);
            uint32_t exinf;
        };
    };
} TCB;

_Static_assert(sizeof(TCB) == 64 && offsetof(TCB, state) == 12 &&
                   offsetof(TCB, timeout) == 32 && offsetof(TCB, activations) == 49 &&
                   offsetof(TCB, sp) == 28 && offsetof(TCB, entry) == 56,
               "7002 TCB");
extern TCB tasks[NTASK + 1];
extern TCB idle_tcb;
#define TIMCB (tasks[0].clock)
extern volatile unsigned ticks;
void kernel_init(void);
void cpuini(void);
void trace(const char *);
void panic(void) __attribute__((noreturn));
#define CHECK(x)                                                                               \
    do {                                                                                       \
        if (!(x))                                                                              \
            panic();                                                                           \
    } while (0)
int cre_tsk(int, int, void (*)(void));
int act_tsk(int);
int can_act(int);
int tslp_tsk(int);
int wup_tsk(int);
int iwup_tsk(int);
int rel_wai(int);
int irel_wai(int);
int isig_sem(int);
int dly_tsk(unsigned);
int rot_rdq(int);
int dis_dsp(void);
int ena_dsp(void);
int twai_sem(int, int);
int sig_sem(int);
int set_flg(int, unsigned);
int clr_flg(int, unsigned);
int twai_flg(int, unsigned, int, unsigned *, int);
int snd_mbx(int, Message *);
int trcv_mbx(int, Message **, int);
int iset_flg(int, unsigned);
int sta_cyc(int);
int stp_cyc(int);
void cyclic(void);
int tget_mpf(int, void **, int);
int rel_mpf(int, void *);
