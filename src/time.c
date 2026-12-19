#include "lock.h"
#include <stdint.h>
static volatile unsigned ticks;
static unsigned offset;

void timer_init(void) {
    ticks = offset = 0;
}

void timer_tick(void) {
    ticks++;
}

unsigned monotonic_ms(void) {
    return ticks;
}

unsigned GET_TIM(void) {
    return ticks + offset;
}

void SET_TIM(unsigned value) {
    LOCK;
    offset = value - ticks;
}
