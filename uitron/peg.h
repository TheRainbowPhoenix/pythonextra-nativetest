#pragma once
#include <stdint.h>

/* Original PEG-inspired screen/presentation subset, not the vendor C++ ABI. */
enum { PEG_WIDTH = 320, PEG_HEIGHT = 528 };

typedef struct {
    int16_t left, top, right, bottom;
} PegRect;

typedef struct {
    volatile uint16_t *pixels;
    PegRect clip;
} PegScreen;

void peg_screen_init(PegScreen *screen);
void peg_screen_clip(PegScreen *screen, PegRect clip);
void peg_screen_fill(PegScreen *screen, PegRect rect, uint16_t color);
void peg_screen_present(PegScreen *screen);
void peg_desktop_init(void);
void peg_desktop_key(unsigned key, unsigned direction);
void peg_desktop_pen(unsigned raw_x, unsigned raw_y, int down);
void peg_desktop_tick(void);
