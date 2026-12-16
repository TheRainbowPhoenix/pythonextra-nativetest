#include "../kernel.h"

// Snapshot live 7002-layout TCB fields, not fabricated demo values.
void peg_task_snapshot(uint32_t *states, uint32_t *priorities) {
    static const unsigned ids[] = {1, 2, 3, 4, 5, 6, 8, 9, 10};
    unsigned sr, masked;
    __asm__ volatile("stc sr,%0" : "=r"(sr)::"memory");
    masked = sr | 0xf0;
    __asm__ volatile("ldc %0,sr" ::"r"(masked) : "memory");
    for (unsigned i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        states[i] = tasks[ids[i]].state;
        priorities[i] = tasks[ids[i]].priority;
    }
    __asm__ volatile("ldc %0,sr" ::"r"(sr) : "memory");
}
