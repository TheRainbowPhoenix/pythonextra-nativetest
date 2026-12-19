#pragma once
#ifdef __sh__
static inline unsigned lock_cpu(void) {
    unsigned sr;
    __asm__ volatile("stc sr,%0" : "=r"(sr)::"memory");
    __asm__ volatile("ldc %0,sr" ::"r"(sr | 240u) : "memory");
    return sr;
}

static inline void restore_cpu(unsigned sr) {
    __asm__ volatile("ldc %0,sr" ::"r"(sr) : "memory");
}

void unlock_cpu(unsigned *sr);
#define LOCK unsigned saved_sr __attribute__((cleanup(unlock_cpu))) = lock_cpu()
#else
#define LOCK ((void)0)
#endif
