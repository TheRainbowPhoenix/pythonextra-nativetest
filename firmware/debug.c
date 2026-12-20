/* ROM-free HH3 display/debug subset, matching SDK signatures. */
#include "abi.h"
#include <stdarg.h>
static unsigned cx, cy;
static int backup_valid;
static volatile uint16_t *const font=(volatile uint16_t *)DEBUG_FONT_ADDR;
void os_lcd_backup(void) {
    volatile uint16_t *dst=(volatile uint16_t *)LCD_BACKUP_ADDR;
    for(unsigned i=0;i<WIDTH*HEIGHT;i++) dst[i]=VRAM[i];
    backup_valid=1;
}
void os_lcd_restore(void) {
    if(!backup_valid)return;
    const volatile uint16_t *src=(const volatile uint16_t *)LCD_BACKUP_ADDR;
    for(unsigned i=0;i<WIDTH*HEIGHT;i++)VRAM[i]=src[i];
    backup_valid=0;
}
int os_debug_set_cursor(unsigned x,unsigned y){cx=x;cy=y;return 0;}
void os_debug_get_cursor(unsigned *x,unsigned *y){if(x)*x=cx;if(y)*y=cy;}
#ifdef RUSH_HH3
static unsigned use_mini_font; /* Debug_Printf calls 7002 OS_GUI_PRINTF_MINI. */
#endif
static int draw(char c,int inv) {
#ifdef RUSH_HH3
    if(use_mini_font) {
        /* OS_GUI_PRINTMINI -> FUN_8002caa4: unscaled 8x12 RGB565 glyph
         * at x=6*cursor column, y=12*cursor row, with 2px overlap. */
        if(c=='\n'){cx=0;cy++;return cy<HEIGHT/12;}
        if(cx>52 || cy>43)return 0;
        unsigned ch=(uint8_t)c;
        if(ch<32||ch>126)ch=' ';
        unsigned px=cx*6u,py=cy*12u;
        for(unsigned y=0;y<12u;y++)for(unsigned x=0;x<8u;x++){
            uint16_t color=font[(ch-32u)*96u+y*8u+x];
            VRAM[(py+y)*WIDTH+px+x]=inv==1?(uint16_t)~color:color;
        }
        cx++;return 1;
    }
    /* Recovered 7002 OS_GUI_PRINT (Debug_PrintString) at 0x8002d9f4:
     * 12-pixel cursor advance, 24-pixel line, original 8x12 RGB565 glyph
     * scaled 2x in each axis, with four columns of overlap. Source:
     * decompiled FUN_8002cb12 and OS_GUI_PRINT, not a guessed bitmap font. */
    if(c=='\n'){cx=0;cy++;return cy<HEIGHT/24;}
    if(cx>25 || cy>21)return 0;
    unsigned ch=(uint8_t)c;
    if(ch<32||ch>126)ch=' ';
    for(unsigned y=0;y<12;y++)for(unsigned x=0;x<8;x++){
        uint16_t color=font[(ch-32)*96+y*8+x];
        if(inv==1)color=(uint16_t)~color;
        unsigned px=cx*12+x*2,py=cy*24+y*2;
        VRAM[py*WIDTH+px]=color;
        VRAM[py*WIDTH+px+1]=color;
        VRAM[(py+1)*WIDTH+px]=color;
        VRAM[(py+1)*WIDTH+px+1]=color;
    }
    cx++;return 1;
#else
    if(c=='\n'){cx=0;cy++;return cy<HEIGHT/14;}
    if(cx>=WIDTH/8){cx=0;cy++;}
    if(cy>=HEIGHT/14)return 0;
    unsigned ch=(unsigned char)c;
    if(ch<32||ch>127)ch='?';
    for(unsigned y=0;y<12;y++)for(unsigned x=0;x<8;x++){
        uint16_t color=font[(ch-32)*96+y*8+x];
        VRAM[(cy*14+y)*WIDTH+cx*8+x]=inv?(uint16_t)~color:color;
    }
    cx++;return 1;
#endif
}
int os_debug_print_string(const char *s,int inv){
    if(!s)s="(null)";
    while(*s)if(!draw(*s++,inv))return 0;
    return 1;
}
/* Integer divide by a small base, avoiding a libgcc dependency. */
static unsigned divide(unsigned x,unsigned d,unsigned *rem){
    unsigned q=0,r=0;
    for(int i=31;i>=0;i--){r=(r<<1)|((x>>i)&1u);if(r>=d){r-=d;q|=1u<<i;}}
    *rem=r;return q;
}
static void number(unsigned v,int neg,unsigned base,unsigned width,int pad,int upper,int inv){
    char b[32];unsigned n=0,r;
    do{v=divide(v,base,&r);b[n++]=(upper?"0123456789ABCDEF":"0123456789abcdef")[r];}while(v&&n<sizeof(b));
    if(neg&&pad=='0'){draw('-',inv);neg=0;if(width)width--;}
    while(width>n+(unsigned)neg){draw((char)pad,inv);width--;}
    if(neg)draw('-',inv);
    while(n)draw(b[--n],inv);
}
void os_debug_printf(unsigned x,unsigned y,int inv,int unused,const char *fmt,...){
    (void)unused;os_debug_set_cursor(x,y);
#ifdef RUSH_HH3
    use_mini_font=1;
#endif
    va_list ap;va_start(ap,fmt);
    while(*fmt){
        if(*fmt!='%'){draw(*fmt++,inv);continue;}
        fmt++;int pad=' ';unsigned width=0;
        if(*fmt=='0'){pad='0';fmt++;}
        while(*fmt>='0'&&*fmt<='9'){if(width<100)width=width*10+(unsigned)(*fmt-'0');fmt++;}
        int lng=0;
        if(*fmt=='l'){lng=1;fmt++;}
        char c=*fmt;if(!c)break;fmt++;
        if(c=='%')draw('%',inv);
        else if(c=='s')os_debug_print_string(va_arg(ap,const char *),inv);
        else if(c=='c')draw((char)va_arg(ap,int),inv);
        else if(c=='d'||c=='i'){int v=lng?(int)va_arg(ap,long):va_arg(ap,int);number(v<0?0u-(unsigned)v:(unsigned)v,v<0,10,width,pad,0,inv);}
        else if(c=='p'){number((unsigned)(uintptr_t)va_arg(ap,void*),0,16,8,'0',0,inv);}
        else if(c=='u'||c=='x'||c=='X'){unsigned v=lng?(unsigned)va_arg(ap,unsigned long):va_arg(ap,unsigned);number(v,0,c=='u'?10:16,width,pad,c=='X',inv);}
        else{draw('%',inv);draw(c,inv);}
    }
    va_end(ap);
#ifdef RUSH_HH3
    use_mini_font=0;
#endif
}
static unsigned key(void){
    volatile uint16_t *m=(volatile uint16_t *)0xa44b0000u;
    static const struct {unsigned row,col,code;} k[]={
        {5,2,'0'},{5,3,'1'},{4,3,'2'},{2,3,'3'},
        {5,4,'4'},{4,4,'5'},{2,4,'6'},{5,5,'7'},{4,5,'8'},{2,5,'9'},
        {0,1,0x98},{1,2,0x94}};
    for(unsigned i=0;i<sizeof(k)/sizeof(k[0]);i++)
        if(m[k[i].row/2]&(1u<<(k[i].col+8*(k[i].row&1))))return k[i].code;
    return 0;
}
int os_debug_wait_key(void){
    unsigned k;
    while(key()){}
    while(!(k=key())){}
    while(key()){}
    return (int)k;
}
