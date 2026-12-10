/* ROM-free services; signatures follow Hollyhock-3 sdk/os headers.
 * Not the Casio OS. Unsupported writes fail explicitly. */
#include "abi.h"
#define SCIF_TX (*(volatile uint8_t *)0xa441000cu)
void serial(const char *s){while(*s){if(*s=='\n')SCIF_TX='\r';SCIF_TX=(uint8_t)*s++;}}
void hex(uint32_t n){for(int i=28;i>=0;i-=4)SCIF_TX="0123456789abcdef"[(n>>i)&15];}
void halt(void){for(;;)__asm__ volatile("sleep");}
void *copy(void*d,const void*s,size_t n){uint8_t*a=d;const uint8_t*b=s;while(n--)*a++=*b++;return d;}
void *zero(void*d,int c,size_t n){uint8_t*a=d;while(n--)*a++=(uint8_t)c;return d;}
void *memcpy(void*d,const void*s,size_t n){return copy(d,s,n);}
void *memset(void*d,int c,size_t n){return zero(d,c,n);}
static unsigned slen(const char*s){unsigned n=0;while(s[n])n++;return n;}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int prefix(const char*a,const char*b){while(*b)if(*a++!=*b++)return 0;return 1;}
/* ClassPad malloc ABI: a 4-byte PAYLOAD size immediately before the
 * returned pointer. Only FREE blocks overlay the first payload word with
 * a next pointer. gint's HH3 realloc directly reads that size word and may
 * return a split tail via Mem_Free, so an 8-byte private header is wrong. */
struct block { uint32_t size; struct block *next; };
static struct block *free_head;
static uintptr_t heap_end;
struct block **free_list_head = &free_head;
static uintptr_t block_end(const struct block *b) {
    return (uintptr_t)b + 4u + b->size;
}
void init_heap(uint32_t app_entry) {
    heap_end = app_entry >= HIGH_APP_START ? HIGH_APP_START : HEAP_END;
    free_head = (void *)HEAP_START;
    free_head->size = heap_end - HEAP_START - 4u;
    free_head->next = 0;
}
void *os_malloc(size_t n) {
    if (!n || n > heap_end - HEAP_START - 4u) return 0;
    n = (n + 3u) & ~3u;
    struct block **link = &free_head;
    while (*link) {
        struct block *b = *link;
        if (b->size >= n) {
            uint32_t remaining = b->size - n;
            if (remaining >= 8u) {
                /* Match the original allocator: split from the high end. */
                b->size = remaining - 4u;
                b = (void *)block_end(b);
                b->size = n;
            } else {
                *link = b->next;
            }
            return (uint8_t *)b + 4u;
        }
        link = &b->next;
    }
    serial("PE: OOM\n");
    return 0;
}
void os_free(void *p) {
    if (!p) return;
    uintptr_t addr = (uintptr_t)p;
    if ((addr & 3u) || addr < HEAP_START + 4u || addr >= heap_end) {
        serial("PE: invalid free pointer\n");
        halt();
    }
    struct block *b = (void *)(addr - 4u);
    if (b->size < 4u || (b->size & 3u) || b->size > heap_end - addr) {
        serial("PE: invalid free size\n");
        halt();
    }
    struct block **link = &free_head, *prev = 0;
    while (*link && (uintptr_t)*link < (uintptr_t)b) {
        prev = *link;
        link = &prev->next;
    }
    if ((*link && block_end(b) > (uintptr_t)*link) ||
        (prev && block_end(prev) > (uintptr_t)b)) {
        serial("PE: overlapping free\n");
        halt();
    }
    b->next = *link;
    *link = b;
    if (b->next && block_end(b) == (uintptr_t)b->next) {
        b->size += 4u + b->next->size;
        b->next = b->next->next;
    }
    if (prev && block_end(prev) == (uintptr_t)b) {
        prev->size += 4u + b->size;
        prev->next = b->next;
    }
}
void *os_sbrk(long n){(void)n;return (void*)-1;}
int os_sbrk_mode(int n){(void)n;return 1;}
static const struct fs_header *fs=(const void*)FS_ADDR;
static const struct fs_entry *entries=(const void*)(FS_ADDR+sizeof(struct fs_header));
static struct {const struct fs_entry *e;unsigned pos;} fd[32];
static struct {unsigned active,index;char dir[128],pattern[128];} find[8];
void init_fs(void){
    if(fs->magic!=0x50454653u||fs->size>FS_LIMIT-FS_ADDR||fs->size<sizeof(*fs)||fs->count>(fs->size-sizeof(*fs))/sizeof(*entries)){serial("PE: invalid filesystem\n");halt();}
}
static int normalize(const char *in,char *out){
    while(*in=='\\'||*in=='/')in++;
    if(prefix(in,"fls0")&&(in[4]=='/'||in[4]=='\\'||!in[4]))in+=4;
    while(*in=='\\'||*in=='/')in++;
    unsigned n=0;
    while(*in){char c=*in++;if(c=='\\')c='/';if(n>=127)return -1;
        if(c=='/'&&(!n||out[n-1]=='/'))continue;out[n++]=c;}
    while(n&&out[n-1]=='/')n--;out[n]=0;return 0;
}
static const struct fs_entry *lookup(const char *path){
    char name[128];if(normalize(path,name))return 0;
    for(unsigned i=0;i<fs->count;i++)if(eq(entries[i].path,name))return entries+i;return 0;
}
int os_open(const char *path,int flags){
    serial("PE: File_Open ");serial(path);serial("\n");
    if(flags&~1)return -5;
    const struct fs_entry*e=lookup(path);if(!e)return -14;if(e->directory)return -15;
    for(unsigned i=3;i<32;i++)if(!fd[i].e){fd[i].e=e;fd[i].pos=0;return i;}return -17;
}
int os_close(int n){if(n<3||n>=32||!fd[n].e)return -18;fd[n].e=0;return 0;}
int os_read(int n,void *buf,int count){
    if(n<3||n>=32||!fd[n].e)return -18;if(count<0)return -2;
    const struct fs_entry*e=fd[n].e;
    if((unsigned)count>e->size-fd[n].pos)count=e->size-fd[n].pos;
    copy(buf,(void*)(FS_ADDR+e->offset+fd[n].pos),count);fd[n].pos+=count;
    serial("PE: File_Read "); serial(e->path); serial(" bytes="); hex(count); serial("\n");
    return count;
}
int os_lseek(int n,int off,int whence){
    if(n<3||n>=32||!fd[n].e)return -18;
    int base=whence==0?0:whence==1?(int)fd[n].pos:whence==2?(int)fd[n].e->size:-1;
    if(base<0||off< -base||off>(int)fd[n].e->size-base)return -11;fd[n].pos=base+off;return fd[n].pos;
}
static int stat_entry(const struct fs_entry*e,struct file_stat*s){
    if(!e)return -14;zero(s,0,sizeof(*s));s->attributes=e->directory?0x10:0x20;s->size=e->size;return 0;
}
int os_stat(const char *path,struct file_stat*s){
    char name[128];if(normalize(path,name))return -2;
    if(!*name){zero(s,0,sizeof(*s));s->attributes=0x10;return 0;}return stat_entry(lookup(path),s);
}
int os_fstat(int n,struct file_stat*s){return n>=3&&n<32&&fd[n].e?stat_entry(fd[n].e,s):-18;}
int os_getaddr(int n,int off,const void**addr){
    if(n<3||n>=32||!fd[n].e)return -18;
    if(off<0||(unsigned)off>=fd[n].e->size)return -2;
    *addr=(void*)(FS_ADDR+fd[n].e->offset+(unsigned)off);return 0;
}
int os_readonly(void){serial("PE: read-only filesystem operation denied\n");return -5;}
int os_flush(int n){return n>=3&&n<32&&fd[n].e?0:-18;}
/* Iterative wildcard matching, no recursion; *.* is Casio's all-files alias. */
static int match(const char *s,const char *p){
    if(eq(p,"*.*"))return 1;
    const char *star=0,*retry=0;
    while(*s){
        if(*p=='?'||*p==*s){s++;p++;}
        else if(*p=='*'){star=p++;retry=s;}
        else if(star){p=star+1;s=++retry;}
        else return 0;
    }
    while(*p=='*')p++;
    return !*p;
}
static int next_entry(int h,uint16_t *name,struct find_info *info){
    if(h<1||h>8||!find[h-1].active)return -2;
    unsigned d=slen(find[h-1].dir);
    while(find[h-1].index<fs->count){
        const struct fs_entry*e=entries+find[h-1].index++;const char *s=e->path;
        if(d){if(!prefix(s,find[h-1].dir)||s[d]!='/')continue;s+=d+1;}
        if(!*s)continue;const char*t=s;while(*t&&*t!='/')t++;if(*t||!match(s,find[h-1].pattern))continue;
        zero(info,0,sizeof(*info));info->length=20;info->type=e->directory?5:1;info->size=e->size;
        unsigned i=0;while(s[i]){name[i]=(uint8_t)s[i];i++;}name[i]=0;
        serial("PE: File_FindEntry ");serial(e->path);serial("\n");serial("PE: File_FindSize ");hex(e->size);serial("\n");return 0;
    }serial("PE: File_FindEnd\n");return -16;
}
int os_findfirst(const uint16_t *pattern,int *handle,uint16_t*name,struct find_info*info){
    char p[128],norm[128];unsigned i=0;
    for(;i<127&&pattern[i];i++){if(pattern[i]>127)return -2;p[i]=(char)pattern[i];}
    if(pattern[i])return -2;p[i]=0;serial("PE: File_FindFirst ");serial(p);serial("\n");
    if(normalize(p,norm))return -2;unsigned len=slen(norm);
    while(len&&norm[len-1]!='/')len--;
    char pattern_copy[128];copy(pattern_copy,norm+len,slen(norm+len)+1);
    if(len)len--;
    norm[len]=0;
    for(i=0;i<8;i++)if(!find[i].active){find[i].active=1;find[i].index=0;copy(find[i].dir,norm,slen(norm)+1);copy(find[i].pattern,pattern_copy,slen(pattern_copy)+1);*handle=i+1;
        int rc=next_entry(*handle,name,info);if(rc<0)find[i].active=0;return rc;}return -30;
}
int os_findnext(int h,uint16_t *name,struct find_info *info){return next_entry(h,name,info);}
int os_findclose(int h){
    if(h<1||h>8||!find[h-1].active)return -2;
    find[h-1].active=0;serial("PE: File_FindClose\n");return 0;
}
uint16_t*os_vram(void){return (uint16_t*)VRAM;}
void os_lcd_size(unsigned*w,unsigned*h){*w=WIDTH;*h=HEIGHT;}
void os_lcd_clear(void){for(unsigned i=0;i<WIDTH*HEIGHT;i++)VRAM[i]=0xffff;}
void os_lcd_refresh(void){serial("PE: LCD_Refresh\n");}
int os_any_key(void) {
    volatile uint16_t *matrix = (volatile uint16_t *)0xa44b0000u;
    for (unsigned i = 0; i < 6; i++)
        if (matrix[i]) return 1;
    return 0;
}
