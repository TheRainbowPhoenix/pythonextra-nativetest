#pragma once
#include <stdint.h>
/* Hollyhock-3 sdk/os/serial.h uses six packed bytes, not C int enums. */
int os_serial_open(const uint8_t mode[6]);
int os_serial_isopen(void);
int os_serial_close(int abort_pending);
int os_serial_read(void *out, uint16_t size, uint16_t *count);
int os_serial_readsingle(void *out);
int os_serial_peek(uint16_t index, void *out);
uint16_t os_serial_pollrx(void);
int os_serial_clearrx(void);
int os_serial_write(const void *buf, uint16_t size);
int os_serial_writesingle(uint8_t x);
int os_serial_writeunbuffered(uint8_t x);
uint16_t os_serial_polltx(void);
int os_serial_cleartx(void);
void os_serial_irq(void);

int os_serial_txidle(void);
