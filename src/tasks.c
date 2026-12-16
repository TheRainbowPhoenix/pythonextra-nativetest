#include "kernel.h"
#include <stdint.h>
/* M6809.ASM DISP/SCH. Four FIFO queues, context switch at service boundaries.
 */
enum { N = 4, DORMANT = 0, READY, RUNNING, WAIT };
typedef struct task {
  uintptr_t *sp;
  void (*entry)(void);
  int name, state, rank, next;
  uintptr_t stack[512] __attribute__((aligned(8)));
} Task;
static Task tasks[N + 1];
static int head[4], tail[4], current;
static uintptr_t *dispatcher;
extern void switch_stack(uintptr_t **old, uintptr_t *next);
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
  tasks[current].state = DORMANT;
  switch_stack(&tasks[current].sp, dispatcher);
}
int GET_TID(int name, int *id) {
  if (!id)
    return BAD_PTR;
  for (int i = 1; i <= N; i++)
    if (name && tasks[i].name == name) {
      *id = i;
      return 0;
    }
  return 30;
}
int CRE_TSK(int name, void (*entry)(void), unsigned level, unsigned priority,
            int *id) {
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
  if (id < 1 || id > N || !tasks[id].name)
    return 30;
  Task *t = &tasks[id];
  if (t->state != DORMANT)
    return 31;
  t->sp = t->stack + 504;
  t->sp[7] = (uintptr_t)run;
  enqueue(id);
  return 0;
}
int SLP_TSK(void) {
  tasks[current].state = WAIT;
  switch_stack(&tasks[current].sp, dispatcher);
  return 0;
}
int WUP_TSK(int id) {
  if (id < 1 || id > N)
    return 30;
  if (tasks[id].state != WAIT)
    return 31;
  enqueue(id);
  return 0;
}
void yield_task(void) {
  enqueue(current);
  switch_stack(&tasks[current].sp, dispatcher);
}
static void expire(void);
static int pending_timer(void);
void dispatch(void) {
  for (;;) {
    expire();
    int q = 0;
    while (q < 4 && !head[q])
      q++;
    if (q == 4 && pending_timer())
      continue;
    if (q == 4)
      return;
    current = head[q];
    Task *t = &tasks[current];
    head[q] = t->next;
    t->state = RUNNING;
    switch_stack(&dispatcher, t->sp);
  }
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
  if (ms <= 0)
    return BAD_TIME;
  int slot = 0;
  int rc = block(&slot, ms);
  return rc == TIMEOUT ? 0 : rc;
}
int DEL_TSK(int id) {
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
