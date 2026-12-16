#include "board.h"
#include "font.h"
#include "kernel.h"

static int input, reader;
static unsigned x, y;
static void clear(void) {
  address_range(0x2a, 40, 359);
  address_range(0x2b, 0, 527);
  command(0x2c);
  for (int i = 0; i < 320 * 528; i++)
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
    if (y >= 528)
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
static void send_char(unsigned char c) {
  if (!SND_MSG(input, 1, &c))
    WUP_TSK(reader);
}
static void console(void) {
  unsigned char c;
  int n;
  for (;;) {
    while (!REM_MSG(input, 1, &c, 0, &n)) {
      display(c);
      put(c);
    }
    SLP_TSK();
  }
}
static void usb(void) {
  unsigned status = USB_STATUS;
  if (!(status & 0x800))
    return;
  unsigned req = R16(0xa4d80054), value = R16(0xa4d80056),
           len = R16(0xa4d8005a);
  USB_STATUS = (uint16_t)~(status & 0x9808);
  if (req == 0x80 && !value && !R16(0xa4d80058) && len == 2) {
    R16(0xa4d80020) = 0x20;
    R8(0xa4d80014) = 0;
    R8(0xa4d80014) = 0;
    R16(0xa4d80022) = 0x8000;
    R16(0xa4d80060) = 5;
  } else if (req == 0x0140 && value < 128 && !len) {
    send_char(value);
    R16(0xa4d80060) = 5;
  } else
    R16(0xa4d80060) = 6;
}
static void poll_devices(void) {
  unsigned held = 0, pen = 0, cycle = 0;
  for (;;) {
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
      send_char(key <= 126 ? key : '?');
    }
    held = key;
    if (!(++cycle & 255)) {
      uint16_t adc[8];
      if (touch_sample(adc)) {
        if (adc[2] && !pen) {
          trace("PEN ");
          send_char('0' + ((adc[0] >> 9) & 7));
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
  R16(0xa4d8005e) = 64;
  R16(0xa4d80000) = 0x11;
  USB_ENABLE = 0x9800;
  int poll, b, n;
  void *p;
  char title[] = "CITRON / SH4\n";
  if (CRE_MBX(1, sizeof title, 1, LOCATE, &b) ||
      SND_MSG(b, sizeof title, title) || REL_MSG(b, 0, &n, &p) || p != title ||
      DEL_MBX(b))
    return 1;
  for (char *s = p; *s; s++)
    display(*s);
  if (CRE_MBX(2, 1, 8, MOVE, &input) || CRE_TSK(1, console, 0, 0, &reader) ||
      CRE_TSK(2, poll_devices, 1, 0, &poll) || STA_TSK(reader) || STA_TSK(poll))
    return 2;
  trace("READY\n");
  dispatch();
  return 3;
}
#ifdef HH3
int addin(int argc, char **argv, char **env) {
  if (argc != 1 || !argv || !argv[0] || !env || !env[0])
    return 4;
  return terminal();
}
#endif
