#include "kernel.h"
#define R8(a) (*(volatile uint8_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
void trace(const char *s) {
  while (*s)
    R8(0xa441000c) = *s++;
}
void panic(void) {
  trace("FAIL\n");
  for (;;)
    __asm__ volatile("sleep");
}

static uint32_t stacks[7][512] __attribute__((aligned(8)));
static volatile uint16_t matrix[6];
static volatile unsigned cycles;

static void idle(void) {
  for (;;)
    __asm__ volatile("sleep");
}
void cyclic(void) {

  for (int i = 0; i < 6; i++)
    matrix[i] = R16(0xa44b0000u + 2 * i);
  cycles++;
  iset_flg(1, 1);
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
static void init(void);
static void initial_task(void) {
  key_init();
#ifdef SELFTEST
  CHECK(act_tsk(7) == E_ID && wup_tsk(2) == E_OBJ);
#endif
  for (int i = 2; i <= 6; i++)
    CHECK(act_tsk(i) == 0);
  CHECK(sta_cyc(1) == 0);
  init();
}
#ifdef SELFTEST
static Message key = {.priority = 1};
static void init(void) {
  unsigned now_bits;
  trace("1 init\n");

  trace("2-6 active, cyclic started\n");
  static Message low = {.priority = 8}, high = {.priority = 1}, *out;
  CHECK(snd_mbx(3, &low) == 0 && snd_mbx(3, &high) == 0);
  CHECK(trcv_mbx(3, &out, 0) == 0 && out == &high);
  CHECK(trcv_mbx(3, &out, 0) == 0 && out == &low);
  CHECK(twai_sem(6, 0) == E_NOEXS);
  void *a, *b, *c;
  CHECK(tget_mpf(2, &a, 0) == 0 && tget_mpf(2, &b, 0) == 0 && a != b);
  CHECK(tget_mpf(2, &c, 0) == E_TMOUT);
  CHECK(rel_mpf(2, a) == 0 && tget_mpf(2, &c, 0) == 0 && c == a);
  CHECK(rel_mpf(2, b) == 0 && rel_mpf(2, c) == 0);
  CHECK(act_tsk(2) == 0 && can_act(2) == 1);
  CHECK(dis_dsp() == 0 && tslp_tsk(1) == E_CTX && ena_dsp() == 0);
  CHECK(tslp_tsk(0) == E_TMOUT && tslp_tsk(-2) == E_PAR);
  CHECK(twai_sem(2, 0) == 0 && twai_sem(2, 0) == E_TMOUT);
  CHECK(tslp_tsk(-1) == 0);
  trace("1 resumed\n");
  CHECK(sig_sem(2) == 0);
  CHECK(tslp_tsk(-1) == 0);
  CHECK(twai_flg(1, 1, 1, &now_bits, -1) == 0);
  CHECK(cycles && tasks[2].state == TTS_WAI);
  trace("PASS 7002\n");
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
static void mail(void) {
  trace("2 mailbox\n");
  Message *m;
  for (;;) {
    CHECK(trcv_mbx(2, &m, -1) == 0 && m == &key);
    CHECK(set_flg(1, 3) == 0);
  }
}
static void peer(void) {
  trace("3 rotate\n");
  CHECK(rot_rdq(0) == 0);
  trace("3 send\n");
  CHECK(snd_mbx(2, &key) == 0);
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
static void input(void) {
  trace("4 flag\n");
  unsigned bits;
  CHECK(twai_flg(1, 3, 0, &bits, -1) == 0 && bits == 3);
  CHECK(twai_flg(1, 3, 1, &bits, 0) == E_TMOUT);
  CHECK(set_flg(5, 3) == 0 && clr_flg(5, 2) == 0 &&
        twai_flg(5, 3, 1, &bits, 0) == 0 && bits == 2);
  CHECK(wup_tsk(1) == 0);
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
static void worker(void) {
  trace("5 semaphore\n");
  CHECK(twai_sem(2, -1) == 0);
  trace("5 resumed\n");
  CHECK(sig_sem(2) == 0 && sig_sem(2) == E_QOVR);
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
static void background(void) {
  trace("6 timer\n");
  unsigned now = ticks;
  CHECK(tslp_tsk(3) == E_TMOUT && ticks - now >= 3);
  CHECK(dly_tsk(8) == 0);
  CHECK(wup_tsk(1) == 0);
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}

#else
// The service bodies are a minimal exercise of the recovered startup topology.
static void init(void) {
  trace("1 PVOS services\n");
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
static void receive(int id) {
  Message *m;
  for (;;) {
    CHECK(trcv_mbx(id, &m, -1) == 0);
    if (id == 2)
      trace("2 input sample\n");
    else
      trace("5 service\n");
    CHECK(sig_sem(id == 2 ? 2 : 4) == 0);
  }
}
static void mail(void) { receive(2); }
static void worker(void) { receive(3); }
static void peer(void) {
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
static void input(void) {
  static Message sample = {.priority = 1};
  unsigned bits;
  for (;;) {
    CHECK(twai_flg(1, 1, 1, &bits, -1) == 0);
    CHECK(twai_sem(2, -1) == 0);
    sample.data = matrix[0];
    CHECK(snd_mbx(2, &sample) == 0);
  }
}
static void background(void) {
  static Message msg = {.priority = 1};
  CHECK(twai_sem(4, -1) == 0);
  CHECK(snd_mbx(3, &msg) == 0);
  for (;;)
    CHECK(tslp_tsk(-1) == 0);
}
#endif
void cpuini(void) {
  trace("cpuini\n");
  static const struct {
    int16_t kind, id;
    unsigned attr, exinf;
    void (*entry)(void);
    uint16_t priority, pad;
    unsigned bytes;
    void *stack;
  } config[] __attribute__((section(".rodata.tasks"), used)) = {
      {-29, 1, 2, 0, initial_task, 3, 0, 0, NULL},
      {-3, 2, 0, 0, mail, 11, 0, 2048, NULL},
      {-3, 3, 0, 0, peer, 12, 0, 2048, NULL},
      {-3, 4, 0, 0, input, 12, 0, 2048, NULL},
      {-3, 5, 0, 0, worker, 4, 0, 2048, NULL},
      {-3, 6, 0, 0, background, 15, 0, 2048, NULL}};
  _Static_assert(sizeof(config) == NTASK * 28, "7002 static records");
  tasks[0].entry = idle;
  tasks[0].initial = 255;
  tasks[0].top = stacks[0] + 512;
  for (unsigned i = 0; i < NTASK; i++) {
    int id = config[i].id;
    tasks[id].initial = config[i].priority;
    tasks[id].entry = config[i].entry;
    tasks[id].exinf = config[i].exinf;
    tasks[id].top = stacks[id] + (config[i].bytes ? config[i].bytes / 4 : 512);
  }
  kernel_init();
  trace("objects ready\n");
  R8(0xa4490004) = 0;
  R32(0xa4490008) = 244;
  R32(0xa449000c) = 244;
  R16(0xa4490010) = 0x23;
  R16(0xa4080000) = 0xd000;
  R8(0xa40800d0) = 0x10;
  R8(0xa4490004) = 1;
}
