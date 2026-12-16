#include <stdint.h>
/* TMU0, P/256, free-running. Account for wrap using unsigned subtraction. */
#define TSTR (*(volatile uint8_t *)0xa4490004)
#define TCOR (*(volatile uint32_t *)0xa4490008)
#define TCNT (*(volatile uint32_t *)0xa449000c)
#define TCR (*(volatile uint16_t *)0xa4490010)
static unsigned last, ms, fraction, offset;
void timer_init(void) {
  TSTR &= ~1;
  TCR = 3;
  TCOR = TCNT = last = 0xffffffffu;
  TSTR |= 1;
}
unsigned monotonic_ms(void) {
  unsigned now = TCNT;
  // ExQlem SH4 TMU input at 60 MHz, 234.375 counts/ms.
  fraction += (last - now) * 8;
  last = now;
  while (fraction >= 1875) {
    fraction -= 1875;
    ms++;
  }
  return ms;
}
unsigned GET_TIM(void) { return monotonic_ms() + offset; }
void SET_TIM(unsigned value) { offset = value - monotonic_ms(); }
