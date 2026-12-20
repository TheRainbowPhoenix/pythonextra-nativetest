/* R61523 ClassPad controller, extracted from the rush7002 standalone
 * presentation driver. PEG object model deliberately not linked. */
#include <stdint.h>
#define PANEL (*(volatile uint16_t *)0xb4000000u)
#define DCX (*(volatile uint8_t *)0xa405013cu)
#define VRAM ((volatile uint16_t *)0x8c000000u)
static unsigned initialized;
static void command(unsigned c) {
    DCX &= (uint8_t)~0x10u;
    PANEL=(uint16_t)c;
    DCX |= 0x10u;
}
static void range(unsigned index,unsigned first,unsigned last) {
    command(index);
    PANEL=(uint16_t)(first>>8);PANEL=(uint16_t)(first&255u);
    PANEL=(uint16_t)(last>>8);PANEL=(uint16_t)(last&255u);
}
void os_lcd_refresh(void) {
    if(!initialized) {
        command(0x11);command(0x3a);PANEL=0x55;
        command(0x36);PANEL=0;command(0x29);
        initialized=1;
    }
    /* The R61523 GRAM has a 40-pixel horizontal offset. */
    range(0x2a,40,359);
    range(0x2b,0,527);
    command(0x2c);
    for(unsigned i=0;i<320u*528u;i++)PANEL=VRAM[i];
}
