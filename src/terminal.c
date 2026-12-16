#include "board.h"
#include "font.h"
#include "kernel.h"

static volatile int preempted;
static int input, reader, online, stopping;
static unsigned char last_local, sequence;
static const char keys[] = "1234567890QWERTYUIOPASDFGHJKL.ZXCVBNM -=";
static void keypad(void);
static unsigned x, y;
static void clear(void) {
  address_range(0x2a, 40, 359);
  address_range(0x2b, 0, 395);
  command(0x2c);
  for (int i = 0; i < 320 * 396; i++)
    LCD = 0x0864;
  x = y = 0;
}
static void display(unsigned c) {
  if (c == '\r') {
    x = 0;
    return;
  }
  if (c == '\n' || x >= 320) {
    x = 0;
    y += 12;
    if (y >= 396)
      clear();
  }
  if (c < 32 || c > 126)
    return;
  if (c >= 'a' && c <= 'z')
    c -= 32;
  if (!font[c - 32][0] && c != ' ' && c != '.' && c != ',' && c != '-' &&
      c != '_' && c != '+' && c != '=') {
    unsigned any = 0;
    for (int i = 0; i < 7; i++)
      any |= font[c - 32][i];
    if (!any)
      c = '?';
  }
  address_range(0x2a, 40 + x, 47 + x);
  address_range(0x2b, y, y + 11);
  command(0x2c);
  for (int j = 0; j < 12; j++)
    for (int i = 0; i < 8; i++)
      LCD = (j >= 2 && j < 9 && i < 5 && (font[c - 32][j - 2] & (16 >> i)))
                ? 0x67fa
                : 0x0864;
  x += 8;
}
static void keypad(void) {
  for (unsigned row = 0; row < 4; row++)
    for (unsigned col = 0; col < 10; col++) {
      unsigned left = col * 32, top = 396 + row * 33;
      address_range(0x2a, 40 + left, 71 + left);
      address_range(0x2b, top, top + 32);
      command(0x2c);
      for (unsigned j = 0; j < 33; j++)
        for (unsigned i = 0; i < 32; i++)
          LCD = (i == 0 || j == 0) ? 0x23ed : 0x0864;
      x = left + 13;
      y = top + 11;
      display(keys[row * 10 + col]);
    }
  x = y = 0;
}
static void send_char(unsigned char c) { SND_MSG(input, 1, &c); }
static void local_char(unsigned char c) {
  last_local = c;
  sequence++;
  send_char(c);
}
static void console(void) {
  unsigned char c;
  int n;
  unsigned before;
  if (WAI_EVF(online, ALL_BITS, 3, NOLIMIT, &before) || before != 3)
    return;
  trace("FLAGS OK\n");
  int probe;
  if (CRE_MBX(3, 1, 1, MOVE, &probe) ||
      REM_MSG(probe, 1, &c, 2, &n) != TIMEOUT || DEL_MBX(probe))
    return;
  preempted = 1;
  trace("PREEMPT OK\n");
  trace("READY\n");
  for (;;) {
    if (REM_MSG(input, 1, &c, NOLIMIT, &n))
      return;
#ifdef HH3
    if (c == 4) {
      stopping = 1;
      return;
    }
#endif
    if (c == 12)
      clear();
    else
      display(c);
    put(c);
  }
}
static void usb(void) {
  unsigned status = USB_STATUS;
  if (!(status & 0x800))
    return;
  unsigned req = R16(0xa4d80054), value = R16(0xa4d80056),
           len = R16(0xa4d8005a);
  USB_STATUS = (uint16_t)~(status & 0x9808);
  if ((req == 0x80 || req == 0x02c0) && !value && !R16(0xa4d80058) &&
      len == 2) {
    R16(0xa4d80020) = 0x20;
    R8(0xa4d80014) = req == 0x80 ? 0 : sequence;
    R8(0xa4d80014) = req == 0x80 ? 0 : last_local;
    R16(0xa4d80022) = 0x8000;
    R16(0xa4d80060) = 5;
  } else if (req == 0x0140 && value < 128 && !R16(0xa4d80058) && !len) {
    send_char(value);
    R16(0xa4d80060) = 5;
  } else
    R16(0xa4d80060) = 6;
}
static void poll_devices(void) {
  unsigned before;
  SET_EVF(online, OR_SET, 1, &before);
  yield_task();
  SET_EVF(online, OR_SET, 2, &before);
  while (!preempted)
    __asm__ volatile("nop");
  unsigned held = 0, pen = 0, cycle = 0;
  while (!stopping) {
    if (FDR & 31) {
      send_char(R8(0xa4410014));
      R16(0xa4410010) = 0;
    }
    usb();
    unsigned key = 0;
    for (unsigned i = 0; i < 6; i++) {
      unsigned row = R16(0xa44b0000u + 2 * i);
      for (unsigned j = 0; j < 16; j++)
        if (row & (1u << j))
          key = keymap[2 * i + (j >> 3)][j & 7];
    }
    if (key && key != held) {
      trace("KEY ");
      local_char(key <= 126 ? key : '?');
    }
    held = key;
    if (!(++cycle & 255)) {
      uint16_t adc[8];
      if (touch_sample(adc)) {
        if (adc[2] && !pen) {
          trace("PEN ");
          unsigned px = calibrate(adc[0], 0x1b8, 0x9e5, 319);
          unsigned py = calibrate(adc[1], 0x104, 0x660, 527);
          if (py >= 396)
            local_char(keys[((py - 396) / 33) * 10 + px / 32]);
          else
            local_char('\n');
        }
        pen = adc[2];
      }
      ICCR = 0;
    }
    yield_task();
  }
}
int terminal(void) {
  SCR = 0;
  R16(0xa4410018) = 6;
  R16(0xa4410000) = 0;
  R8(0xa4410004) = 12;
  R16(0xa4410018) = 0;
  SCR = 0x30;
#ifdef HH3
  trace("cITRON HH3\n");
#else
  trace("cITRON BARE\n");
#endif
  key_init();
  command(0x11);
  command(0x3a);
  LCD = 0x55;
  command(0x36);
  LCD = 0;
  command(0x29);
  clear();
  keypad();
  R16(0xa4d8005e) = 64;
  R16(0xa4d80000) = 0x11;
  USB_ENABLE = 0x9800;
  int poll, b, n, pool, block;
  void *storage;
  if (CRE_MPL(1, 256, 0, 256, &pool) || ALC_MEM(16, pool, 0, &block, &storage))
    return 1;
  void *p;
  char title[] = "CITRON / SH4\n";
  for (unsigned i = 0; i < sizeof title; i++)
    ((char *)storage)[i] = title[i];
  if (CRE_MBX(1, sizeof title, 1, LOCATE, &b) ||
      SND_MSG(b, sizeof title, storage) || REL_MSG(b, 0, &n, &p) ||
      p != storage || DEL_MBX(b))
    return 1;
  for (char *s = p; *s; s++)
    display(*s);
  if (FRE_MEM(block, p) || DEL_MPL(pool))
    return 1;
  timer_init();
  if (CRE_EVF(1, &online) || CRE_MBX(2, 1, 8, MOVE, &input) ||
      CRE_TSK(1, console, 0, 0, &reader) ||
      CRE_TSK(2, poll_devices, 1, 0, &poll) || STA_TSK(reader) || STA_TSK(poll))
    return 2;
  dispatch();
  USB_ENABLE = 0;
  R16(0xa4d80000) = 0;
  R8(0xa4490004) &= ~1;
  return stopping ? 0 : 3;
}
#ifdef HH3
int addin(int argc, char **argv, char **env) {
  if (argc != 1 || !argv || !argv[0] || !env || !env[0])
    return 4;
  unsigned sr;
  __asm__ volatile("stc sr,%0" : "=r"(sr));
  __asm__ volatile("ldc %0,sr" ::"r"(sr | 0xf0u) : "memory");
  int result = terminal();
  __asm__ volatile("ldc %0,sr" ::"r"(sr) : "memory");
  return result;
}
#endif
