/* Native ClassPad PVOS mailbox -> HollyHock 3 GetInput adapter.
 * Task 8 is the sole producer; an HH3 task is the sole consumer.
 * No PEG event loop and no polling KIU/I2C from the HH3 application. */
#include "kernel.h"
#include <stdint.h>
#include <stddef.h>

enum { EVENT_KEY=0x17, EVENT_TOUCH=0x4000, EVENT_NONE=0x0fff };
typedef struct {
    uint16_t type, zero;
    uint8_t data[48]; /* largest HollyHock 3 Input_Event union */
} HH3Event;
_Static_assert(sizeof(HH3Event)==52,"HollyHock Input_Event ABI");
static HH3Event events[32];
static volatile unsigned write_index, read_index;
static uint8_t pen_down;

static void put32(uint8_t *p, uint32_t v) {
    p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;
}
static void put16(uint8_t *p,uint16_t v){p[0]=v>>8;p[1]=v;}
static void post(const HH3Event *e) {
    if(write_index-read_index==32)read_index++; /* bounded overwrite oldest */
    events[write_index&31]=*e;
    __asm__ volatile("":::"memory");
    write_index++;
    CHECK(set_flg(5,1)==E_OK);
}
void rush_hh3_key(unsigned code,unsigned direction) {
    HH3Event e={0};
    e.type=EVENT_KEY;
    put32(e.data,direction==1?1u:direction==2?0x100u:0x40u);
    put16(e.data+4,(uint16_t)code);
    trace("RUSH: KEY queued\n");
    post(&e);
}
static unsigned divide(unsigned numerator,unsigned denominator){
    unsigned quotient=0,rem=0;
    for(int bit=31;bit>=0;bit--){
        rem=(rem<<1)|((numerator>>bit)&1u);
        if(rem>=denominator){rem-=denominator;quotient|=1u<<bit;}
    }
    return quotient;
}
/* ExQlem's cp_touch_raw and the actual 7002 I2C controller return
 * 12-bit ADC positions in 16-bit samples with the low four bits empty.
 * ExQlem computes raw=(base + pixel*scale/0x100)<<4, so the exact
 * inverse uses 0x100, NOT the display dimensions (320x528).
 * Failing to shift produces saturated right/bottom coordinates. */
static int32_t coord(unsigned raw,unsigned base,unsigned scale,unsigned size){
    raw >>= 4;
    if(raw<=base)return 0;
    unsigned px=divide((raw-base)*256u,scale);
    return (int32_t)(px>=size?size-1:px);
}
void rush_hh3_touch(unsigned direction,const uint32_t *adc_words){
    HH3Event e={0};
    e.type=EVENT_TOUCH;
    unsigned is_down=direction==0x10001u;
    unsigned key_direction=is_down?(pen_down?2u:1u):0x40u;
    pen_down=(uint8_t)is_down;
    put32(e.data,key_direction);
    put32(e.data+4,(uint32_t)coord(adc_words[0]>>16,0x1b8,0x9e5,320));
    put32(e.data+8,(uint32_t)coord(adc_words[0]&65535,0x104,0x660,528));
    for(unsigned i=0;i<8;i++){
        unsigned sample=i==0?adc_words[0]>>16:i==1?adc_words[0]&65535:
                        i==2?adc_words[1]>>16:i==3?adc_words[1]&65535:
                        i==4?adc_words[2]>>16:i==5?adc_words[2]&65535:
                        i==6?adc_words[3]>>16:adc_words[3]&65535;
        put16(e.data+12+2*i,(uint16_t)sample);
    }
    extern void hex(uint32_t);
    trace("RUSH: TOUCH dir="); hex(key_direction);
    trace(" x="); hex((uint32_t)coord(adc_words[0]>>16,0x1b8,0x9e5,320));
    trace(" y="); hex((uint32_t)coord(adc_words[0]&65535,0x104,0x660,528));
    trace("\n");
    trace("RUSH: TOUCH queued\n");
    post(&e);
}
int os_get_input(void *dest,uint32_t mode,uint32_t options){
    HH3Event *out=dest;
    unsigned bits;
    (void)options;
    if(!out)return -1;
#ifdef RUSH_HH3
    /* HollyHock's user-mode initialization can start TMU2 while clearing
     * TSTR.TMU0. Preserve TMU2 and restore the µITRON scheduler tick. */
    volatile uint8_t *tstr=(volatile uint8_t *)0xa4490004u;
    if(!(*tstr&1u)){
        *tstr|=1u;
        trace("RUSH: TMU0 restored after HH3 init\n");
    }

#endif
    while(read_index==write_index){
        if(mode!=0xffffffffu){*out=(HH3Event){.type=EVENT_NONE};return 0;}
        if(twai_flg(5,1,1,&bits,TMO_FEVR)!=E_OK)return -1;
        CHECK(clr_flg(5,~1u)==E_OK);
    }
    *out=events[read_index&31];
    __asm__ volatile("":::"memory");
    read_index++;
    if(out->type==EVENT_KEY)trace("RUSH: KEY dispatched\n");
    if(out->type==EVENT_TOUCH)trace("RUSH: TOUCH dispatched\n");
    return 0;
}
int os_input_get_key_state(const uint16_t *scan) {
    if(!scan)return 0;
    unsigned row=*scan&255u,col=(*scan>>8)&255u;
    if(row>=8||col>=8)return 0;
    volatile uint16_t *matrix=(volatile uint16_t *)0xa44b0000u;
    return !!(matrix[row/2]&(1u<<(col+8u*(row&1u))));
}
