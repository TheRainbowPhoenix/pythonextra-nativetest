/* ROM-free HH3 input, LCD pixels and minimal fls0-backed MCS services.
 * API signatures follow HollyHock 3 sdk/include/sdk/os/{input,lcd,mcs}.h. */
#include "abi.h"
extern int os_stat(const char *, struct file_stat *);
extern int os_mkdir(const char *);
extern int os_open(const char *, int);
extern int os_read(int, void *, int);
extern int os_write(int, const void *, int);
extern int os_close(int);

struct input_header {
    uint16_t type, zero;
    uint32_t direction;
    uint16_t key_code;
} __attribute__((packed));

/* ClassPad KIU mapping from ExQlem cp_key_event: row/col are the reverse
 * of HollyHock's 16-bit scancode: (column << 8) | row. */
static const struct { uint8_t row, col; uint16_t code; } keys[] = {
    {5,7,0x00b3}, {3,6,0x0092}, {4,7,0x0090}, {3,7,0x0093},
    {2,7,0x0097}, {1,7,0x00a0}, {4,6,0x0091}, {0,1,0x0080},
    {6,6,0xedb8}, {5,6,0xedb9}, {3,5,0xedba}, {1,6,0x002f},
    {6,5,0x0028}, {5,5,0x0037}, {4,5,0x0038}, {2,5,0x0039},
    {1,5,0xee10}, {6,4,0x0029}, {5,4,0x0034}, {4,4,0x0035},
    {2,4,0x0036}, {1,4,0x002d}, {6,3,0x002c}, {5,3,0x0031},
    {4,3,0x0032}, {2,3,0x0033}, {1,3,0x002b}, {5,2,0x0030},
    {4,2,0x002e}, {2,2,0x001d}, {1,2,0x0094}
};
static unsigned pressed(unsigned row, unsigned col) {
    volatile uint16_t *m=(volatile uint16_t *)0xa44b0000u;
    return !!(m[row/2] & (1u << (col + 8u*(row&1u))));
}
#ifndef RUSH_HH3
int os_get_input(void *event, uint32_t mode, uint32_t options) {
    static uint8_t previous[sizeof(keys)/sizeof(keys[0])];
    struct input_header *e=event;
    (void)options;
    if (!e) return -1;
    for (;;) {
        for (unsigned i=0;i<sizeof(keys)/sizeof(keys[0]);i++) {
            unsigned down=pressed(keys[i].row,keys[i].col);
            if (down==previous[i]) continue;
            previous[i]=(uint8_t)down;
            zero(e,0,sizeof(*e));
            e->type=0x17; /* EVENT_KEY */
            e->direction=down?1u:0x40u; /* KEY_PRESSED/KEY_RELEASED */
            e->key_code=keys[i].code;
            return 0;
        }
        if (mode!=0xffffffffu) {
            /* The real OS's GetInput polling path has measurable overhead.
             * Without pacing, this synthetic implementation executes Tetris's
             * whole lifetime in a fraction of a second under QEMU TCG.
             * A finite guest-side delay makes the nonblocking poll playable. */
            for (volatile unsigned spin=0;spin<250000u;spin++)
                __asm__ volatile("nop");
            zero(e,0,sizeof(*e));
            e->type=0x0fff; /* EVENT_NONE */
            return 0;
        }
    }
}
int os_input_get_key_state(const uint16_t *scan) {
    if (!scan) return 0;
    unsigned row=*scan&255u,col=(*scan>>8)&255u;
    return row<8u&&col<8u&&pressed(row,col);
}
#endif /* RUSH_HH3: native event mailbox supplies GetInput */
void os_lcd_set_pixel(unsigned x,unsigned y,uint16_t c) {
    if(x<WIDTH&&y<HEIGHT)VRAM[y*WIDTH+x]=c;
}
uint16_t os_lcd_get_pixel(unsigned x,unsigned y) {
    return x<WIDTH&&y<HEIGHT?VRAM[y*WIDTH+x]:0xffffu;
}
void os_lcd_set_palette(unsigned x,unsigned y,unsigned idx) {
    idx&=7u;
    uint16_t c=((idx&4u)?0xf800u:0u)|((idx&2u)?0x07e0u:0u)|((idx&1u)?0x001fu:0u);
    os_lcd_set_pixel(x,y,c);
}
/* Minimal MCS support: persistent theme variables on the bounded writable
 * fls0 overlay, not the proprietary Casio MCS database.  The fls0 mirror
 * must be explicitly opted into by the packer. */
static int make_path(char *out,const char *folder,const char *name) {
    const char *p="mcs/";unsigned n=0;
    if(!folder||!*folder)return -1;
    while(*p)out[n++]=*p++;
    for(p=folder;*p;p++) {
        unsigned c=(uint8_t)*p;
        if(n>=100||c<33||c>126||c=='/'||c=='\\'||c==':'||c=='.')return -1;
        out[n++]=(char)c;
    }
    if(name) {
        if(!*name)return -1;
        out[n++]='/';
        for(p=name;*p;p++) {
            unsigned c=(uint8_t)*p;
            if(n>=120||c<33||c>126||c=='/'||c=='\\'||c==':'||c=='.')return -1;
            out[n++]=(char)c;
        }
    }
    out[n]=0;return 0;
}
int os_mcs_create_folder(const char *folder,uint8_t *index) {
    char path[128];struct file_stat st;
    if(index)*index=0;
    if(make_path(path,folder,0))return 0x40;
    if(!os_stat(path,&st))return 0x42; /* MCS_FOLDER_EXISTS */
    (void)os_mkdir("mcs");
    return os_mkdir(path)==0?0:0x40;
}
int os_mcs_get_variable(const char *folder,const char *name,
                        uint8_t *type,char **outname,void **data,uint32_t *size) {
    static uint8_t content[256];
    char path[128],dir[128];struct file_stat st;
    if(make_path(path,folder,name)||make_path(dir,folder,0))return 0x40;
    if(os_stat(dir,&st))return 0x40; /* MCS_NO_FOLDER */
    if(os_stat(path,&st)||st.size>sizeof(content))return 0x30; /* MCS_NO_VARIABLE */
    int fd=os_open(path,1);
    if(fd<0)return 0x30;
    int count=os_read(fd,content,st.size);
    os_close(fd);
    if(count<0||(unsigned)count!=st.size)return 0x30;
    if(type)*type=5; /* VARTYPE_STR */
    if(outname)*outname=(char*)name;
    if(data)*data=content;
    if(size)*size=st.size;
    return 0;
}
int os_mcs_set_variable(const char *folder,const char *name,
                        unsigned type,unsigned size,const void *data) {
    char path[128],dir[128];struct file_stat st;
    (void)type;
    if(!data||size>256u||make_path(path,folder,name)||make_path(dir,folder,0))return 0x40;
    if(os_stat(dir,&st))return 0x40;
    int fd=os_open(path,6); /* WRITE|CREATE */
    if(fd<0)return 0x40;
    int count=os_write(fd,data,(int)size);
    os_close(fd);
    return count==(int)size?0:0x40;
}
