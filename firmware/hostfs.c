/*
 * Live fls0 file API over ExQlem's optional ClassPad host-directory backend.
 * See hw/sh4/exword_cp_fsmirror.c in TheRainbowPhoenix/ExQlem.
 *
 * The ClassPad hardware stores FAT16 on Fugue-managed NOR. This driver is
 * intentionally the emulator transport, not a physical Fugue flash driver:
 * the original HH3 File_* ABI stays unchanged.
 */
#include "hostfs.h"
/* Para-virtual ClassPad host filesystem transport, NOT SDHI/FLCTL. */
#define FSIO ((volatile uint32_t *)0xa5f00000u)
#define FSIO_MAGIC 0x43504631u

enum {
    CPFS_OPEN=1, CPFS_CLOSE, CPFS_READ, CPFS_WRITE, CPFS_SEEK,
    CPFS_STAT, CPFS_FSTAT, CPFS_FIND_FIRST, CPFS_FIND_NEXT,
    CPFS_FIND_CLOSE, CPFS_MKDIR, CPFS_REMOVE, CPFS_FLUSH, CPFS_RENAME
};
typedef struct {
    uint32_t op, a, b, c, data, length;
    int32_t result;
    uint32_t attributes, size;
    char path[128], name[128];
} HostReq;
_Static_assert(sizeof(HostReq)==292,"CPF1 wire format");
int hostfs_mounted;
static int invoke(HostReq *r) {
    __asm__ volatile("":::"memory");
    FSIO[1]=(uintptr_t)r;
    __asm__ volatile("":::"memory");
    return r->result;
}
int hostfs_probe(void) {return FSIO[0]==FSIO_MAGIC;}
static int strcopy(char out[128],const char *in){
    unsigned i=0;
    for(;i<127&&in[i];i++)out[i]=in[i];
    out[i]=0;return in[i]? -2:0;
}
static void init(HostReq*r,unsigned op) {
    zero(r,0,sizeof(*r));r->op=op;
}
static void fill_stat(struct file_stat *s,const HostReq *r){
    zero(s,0,sizeof(*s));s->attributes=r->attributes;s->size=r->size;
}
static void fill_find(uint16_t *name,struct find_info *info,const HostReq *r){
    zero(info,0,sizeof(*info));
    info->length=20;info->type=(r->attributes&0x10)?5:1;
    info->size=r->size;
    unsigned i=0;
    for(;i<127&&r->name[i];i++)name[i]=(uint8_t)r->name[i];
    name[i]=0;
}
static int pathcall(unsigned op,const char *path){
    HostReq r;init(&r,op);
    if(strcopy(r.path,path))return -2;
    return invoke(&r);
}
int hostfs_open(const char *path,int flags){
    HostReq r;init(&r,CPFS_OPEN);r.a=flags;
    if(strcopy(r.path,path))return -2;
    return invoke(&r);
}
static struct {int fd;void *p;} cache[32];
static void drop_cache(int fd){
    for(unsigned i=0;i<32;i++)if(cache[i].p&&cache[i].fd==fd){
        os_free(cache[i].p);cache[i].p=0;cache[i].fd=0;
    }
}
int hostfs_close(int fd){
    drop_cache(fd);
    HostReq r;init(&r,CPFS_CLOSE);r.a=fd;return invoke(&r);
}
static int transfer(int fd,void *buf,int count,unsigned op){
    if(count<0)return -2;
    int done=0;
    while(done<count){
        HostReq r;init(&r,op);
        r.a=fd;r.data=(uintptr_t)((uint8_t*)buf+done);
        r.length=((unsigned)(count-done)>4096u)?4096u:(unsigned)(count-done);
        int n=invoke(&r);
        if(n<0)return done?done:n;
        if(!n)break;
        done+=n;
        if((unsigned)n<r.length)break;
    }
    return done;
}
int hostfs_read(int fd,void *buf,int count){return transfer(fd,buf,count,CPFS_READ);}
int hostfs_write(int fd,const void*buf,int count){return transfer(fd,(void*)buf,count,CPFS_WRITE);}
int hostfs_seek(int fd,int offset,int mode){
    HostReq r;init(&r,CPFS_SEEK);r.a=fd;r.b=offset;r.c=mode;
    return invoke(&r);
}
int hostfs_stat(const char*path,struct file_stat*st){
    HostReq r;init(&r,CPFS_STAT);
    if(strcopy(r.path,path))return -2;
    int rc=invoke(&r);if(!rc)fill_stat(st,&r);return rc;
}
int hostfs_fstat(int fd,struct file_stat*st){
    HostReq r;init(&r,CPFS_FSTAT);r.a=fd;
    int rc=invoke(&r);if(!rc)fill_stat(st,&r);return rc;
}
int hostfs_getaddr(int fd,int off,const void**out){
    /* Optional HH3 mmap ABI: materialize the file once into the guest heap.
     * Valid until File_Close, like the embedded PEFS pointer. */
    struct file_stat st;
    if(off<0||hostfs_fstat(fd,&st)||!st.size||(unsigned)off>=st.size)return -2;
    for(unsigned i=0;i<32;i++)if(cache[i].p&&cache[i].fd==fd){
        *out=(const uint8_t*)cache[i].p+off;return 0;
    }
    unsigned slot=0;
    while(slot<32&&cache[slot].p)slot++;
    if(slot==32||st.size>4u*1024u*1024u)return -13;
    uint8_t *buf=os_malloc(st.size);
    if(!buf)return -13;
    int old=hostfs_seek(fd,0,1);
    if(old<0||hostfs_seek(fd,0,0)<0){os_free(buf);return -2;}
    unsigned pos=0;
    while(pos<st.size){
        int n=hostfs_read(fd,buf+pos,st.size-pos);
        if(n<=0)break;
        pos+=(unsigned)n;
    }
    hostfs_seek(fd,old,0);
    if(pos!=st.size){os_free(buf);return -2;}
    cache[slot].p=buf;cache[slot].fd=fd;
    *out=buf+off;return 0;
}
int hostfs_findfirst(const uint16_t *pattern,int *handle,uint16_t *name,
                     struct find_info *info){
    HostReq r;init(&r,CPFS_FIND_FIRST);
    unsigned i=0;
    for(;i<127&&pattern[i];i++){
        if(pattern[i]>127)return -2;
        r.path[i]=(char)pattern[i];
    }
    if(pattern[i])return -2;
    int rc=invoke(&r);
    if(!rc){*handle=r.a;fill_find(name,info,&r);}
    return rc;
}
int hostfs_findnext(int fd,uint16_t *name,struct find_info *info){
    HostReq r;init(&r,CPFS_FIND_NEXT);r.a=fd;
    int rc=invoke(&r);if(!rc)fill_find(name,info,&r);return rc;
}
int hostfs_findclose(int fd){
    HostReq r;init(&r,CPFS_FIND_CLOSE);r.a=fd;return invoke(&r);
}
int hostfs_mkdir(const char*path){return pathcall(CPFS_MKDIR,path);}
int hostfs_remove(const char*path){return pathcall(CPFS_REMOVE,path);}
int hostfs_flush(int fd){
    HostReq r;init(&r,CPFS_FLUSH);r.a=fd;return invoke(&r);
}
int hostfs_rename(const char*old,const char*newpath){
    HostReq r;init(&r,CPFS_RENAME);
    if(strcopy(r.path,old)||strcopy(r.name,newpath))return -2;
    return invoke(&r);
}
