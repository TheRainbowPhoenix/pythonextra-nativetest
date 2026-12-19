#pragma once
#include <stdint.h>
#include <stddef.h>
#define BOOT_ADDR 0x8cfc0000u
#define FS_ADDR 0x82000000u
#define FS_LIMIT 0x83821000u /* 25,300,992-byte read-only NOR fixture, ClassPad 64 MiB */
#define HEAP_START 0x8c280000u
#define HEAP_END 0x8ce80000u
#define HIGH_APP_START 0x8cc80000u
#define HIGH_APP_END 0x8ce80000u
#define LCD_BACKUP_ADDR 0x8c200000u
#define DEBUG_FONT_ADDR 0x8c252800u
#define VRAM ((volatile uint16_t *)0x8c000000u)
#define WIDTH 320u
#define HEIGHT 528u
#define GUARD "2023.0209.1500"
#define RW_ADDR 0x8ce80000u
#define RW_SIZE 0x140000u
#define RW_MAGIC 0x464c5357u

struct boot_info {
    uint32_t magic, entry;
    char app_name[128];
    uint32_t rw_enable;
};

struct fs_header {
    uint32_t magic, count, size;
};

struct fs_entry {
    char path[128];
    uint32_t directory, size, offset;
};

struct file_stat {
    uint32_t attributes, size;
    uint16_t dates[6];
};

struct find_info {
    uint32_t length;
    uint16_t type, attributes;
    uint32_t size;
    uint8_t reserved[8];
};

_Static_assert(sizeof(struct find_info) == 20, "BFile ABI");
_Static_assert(sizeof(struct fs_entry) == 140, "FS ABI");
void serial(const char *s);
void hex(uint32_t n);
void *copy(void *d, const void *s, size_t n);
void *zero(void *d, int c, size_t n);
void halt(void) __attribute__((noreturn));
void *os_malloc(size_t n);
void os_free(void *p);
void init_heap(uint32_t app_entry);
void init_fs(void);

void os_lcd_backup(void);
void os_lcd_restore(void);
void os_debug_printf(unsigned x, unsigned y, int invert, int zero, const char *fmt, ...);
int os_debug_set_cursor(unsigned x, unsigned y);
void os_debug_get_cursor(unsigned *x, unsigned *y);
int os_debug_print_string(const char *s, int invert);
int os_debug_wait_key(void);
