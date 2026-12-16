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

enum { STATIC_TASKS = 6, NTASK = 10 };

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

typedef struct {
    uint32_t next, prev;
    uint8_t restore, initial;
    uint16_t priority;
    uint32_t state, ready, queue, bit, *sp, tnext, tprev, left, object;
    uint8_t pending, activations, base, pattern;
    uint32_t *top;
    void (*entry)(void);
    uint32_t exinf;
} TCB;

_Static_assert(sizeof(TCB) == 64 && offsetof(TCB, sp) == 28 && offsetof(TCB, entry) == 56,
               "7002 TCB");
extern TCB tasks[NTASK + 1];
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
