#include "abi.h"
#include "serial.h"
extern void *os_sbrk(long);
extern int os_sbrk_mode(int);
extern int os_rename(const char*,const char*);
extern int os_write(int,const void*,int),os_mkdir(const char*),os_remove(const char*);
extern int os_open(const char*,int),os_close(int),os_read(int,void*,int),os_lseek(int,int,int),
           os_stat(const char*,struct file_stat*),os_fstat(int,struct file_stat*),
           os_getaddr(int,int,const void**),os_readonly(void),os_flush(int),
           os_findfirst(const uint16_t*,int*,uint16_t*,struct find_info*),
           os_findnext(int,uint16_t*,struct find_info*),os_findclose(int),os_any_key(void);
extern struct block **free_list_head;
extern uint16_t *os_vram(void);
extern void os_lcd_size(unsigned*,unsigned*),os_lcd_clear(void),os_lcd_refresh(void);
extern int os_get_input(void *,uint32_t,uint32_t),os_input_get_key_state(const uint16_t *);
extern void os_lcd_set_pixel(unsigned,unsigned,uint16_t),os_lcd_set_palette(unsigned,unsigned,unsigned);
extern uint16_t os_lcd_get_pixel(unsigned,unsigned);
extern int os_mcs_get_variable(const char *,const char *,uint8_t *,char **,void **,uint32_t *);
extern int os_mcs_create_folder(const char *,uint8_t *);
extern int os_mcs_set_variable(const char *,const char *,unsigned,unsigned,const void *);
static unsigned char symbols[4096];
static unsigned used;
static char env_table[]="HHK_SYMBOL_TABLE=00000000";
static char env_len[]="HHK_SYMBOL_TABLE_LEN=00000000";
static char *env[]={env_table,env_len,0};
static char app_name[128]="\\fls0\\PythonExtra.hh3"; /* legacy descriptor fallback */
static char *argv[]={app_name,0};
static void add(const char *name,uintptr_t address){
    while(*name)symbols[used++]=(uint8_t)*name++;
    symbols[used++]=0;
    for(int s=24;s>=0;s-=8)symbols[used++]=(uint8_t)(address>>s);
    if(used>sizeof(symbols)-128){serial("PE: symbol overflow\n");halt();}
}
static void hexstr(char *out,uint32_t x){for(int i=28;i>=0;i-=4)*out++="0123456789abcdef"[(x>>i)&15];}
#define SYM(n,f) add(n,(uintptr_t)(f))
static void init_symbols(void){
    const char*guard=GUARD;while(*guard)symbols[used++]=(uint8_t)*guard++;symbols[used++]=0;
    SYM("Mem_Malloc",os_malloc);SYM("Mem_Free",os_free);
    SYM("Mem_Memcpy",copy);SYM("Mem_Memset",zero);SYM("Mem_Sbrk",os_sbrk);SYM("Mem_SbrkMode",os_sbrk_mode);
    SYM("free_list_head",free_list_head);
    SYM("File_Open",os_open);SYM("File_Close",os_close);SYM("File_Read",os_read);
    SYM("File_Lseek",os_lseek);SYM("File_Stat",os_stat);SYM("File_Fstat",os_fstat);SYM("File_GetAddr",os_getaddr);
    SYM("File_Write",os_write);SYM("File_Remove",os_remove);SYM("File_Mkdir",os_mkdir);SYM("File_Rename",os_rename);
    SYM("File_Flush",os_flush);SYM("File_FindFirst",os_findfirst);SYM("File_FindNext",os_findnext);SYM("File_FindClose",os_findclose);
    SYM("LCD_GetVRAMAddress",os_vram);SYM("LCD_GetSize",os_lcd_size);SYM("LCD_ClearScreen",os_lcd_clear);
    SYM("LCD_Refresh",os_lcd_refresh);SYM("Input_IsAnyKeyDown",os_any_key);
    SYM("GetInput",os_get_input);SYM("Input_GetKeyState",os_input_get_key_state);
    SYM("LCD_SetPixel",os_lcd_set_pixel);SYM("LCD_GetPixel",os_lcd_get_pixel);
    SYM("LCD_SetPixelFromPalette",os_lcd_set_palette);
    SYM("MCS_GetVariable",os_mcs_get_variable);
    SYM("MCS_CreateFolder",os_mcs_create_folder);SYM("MCS_SetVariable",os_mcs_set_variable);
    SYM("LCD_VRAMBackup",os_lcd_backup);SYM("LCD_VRAMRestore",os_lcd_restore);
    SYM("DEBUG_FONTBASE",DEBUG_FONT_ADDR);
    SYM("Debug_Printf",os_debug_printf);SYM("Debug_SetCursorPosition",os_debug_set_cursor);
    SYM("Debug_GetCursorPosition",os_debug_get_cursor);SYM("Debug_PrintString",os_debug_print_string);
    SYM("Debug_WaitKey",os_debug_wait_key);
    SYM("Serial_Open",os_serial_open);SYM("Serial_IsOpen",os_serial_isopen);
    SYM("Serial_Close",os_serial_close);SYM("Serial_Read",os_serial_read);
    SYM("Serial_ReadSingle",os_serial_readsingle);SYM("Serial_Peek",os_serial_peek);
    SYM("Serial_PollRX",os_serial_pollrx);SYM("Serial_ClearRX",os_serial_clearrx);
    SYM("Serial_Write",os_serial_write);SYM("Serial_WriteSingle",os_serial_writesingle);
    SYM("Serial_WriteUnbuffered",os_serial_writeunbuffered);
    SYM("Serial_PollTX",os_serial_polltx);SYM("Serial_ClearTX",os_serial_cleartx);
    hexstr(env_table+17,(uintptr_t)symbols);hexstr(env_len+21,used);
}
void firmware_fault(uint32_t spc,uint32_t ssr,uint32_t evt,uint32_t tea){
    serial("PE: FAULT spc=");hex(spc);serial(" ssr=");hex(ssr);serial(" expevt=");hex(evt);serial(" tea=");hex(tea);serial("\n");halt();
}

#ifdef RUSH_HH3
extern int dly_tsk(unsigned);
static char choices[128][128];
static unsigned count;
static unsigned lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int compare(const char *a,const char *b){
    while(*a&&lower(*a)==lower(*b)){a++;b++;}
    return (int)lower(*a)-(int)lower(*b);
}
static uint32_t word(const unsigned char *p){
    return ((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
}
/* Load the HH3 from File_* streams, not a PEFS-only direct pointer.
 * All program headers are validated before any guest memory is modified. */
struct hh3_segment {
    uint32_t offset,addr,file_bytes,mem_bytes,flags;
};
static struct hh3_segment hh3_segments[128];
static unsigned char hh3_buffer[4096];
static int read_at(int fd,uint32_t off,void *buf,unsigned len){
    if(off>0x7fffffffu||os_lseek(fd,(int)off,0)<0)return 0;
    return os_read(fd,buf,(int)len)==(int)len;
}
static int load_app(uint32_t *entry,uint32_t *heap){
    struct file_stat st;
    unsigned char hdr[52],ph[32];
    int fd=os_open(app_name,1),ok=0;
    if(fd<0)return 0;
    if(os_fstat(fd,&st)||st.size<52||!read_at(fd,0,hdr,sizeof(hdr)))goto done;
    if(word(hdr)!=0x7f454c46||hdr[4]!=1||hdr[5]!=2||hdr[6]!=1||
       word(hdr+16)!=0x0002002au||word(hdr+20)!=1u||
       hdr[40]!=0||hdr[41]!=52||hdr[42]!=0||hdr[43]!=32)goto done;
    uint32_t phoff=word(hdr+28),n=((unsigned)hdr[44]<<8)|hdr[45];
    uint32_t ent=word(hdr+24),limit=0x8c900000u;
    int executable=0;
    if(!n||n>128||phoff>st.size||n>(st.size-phoff)/32||(ent&1))goto done;
    for(unsigned i=0;i<n;i++){
        struct hh3_segment *s=&hh3_segments[i];
        if(!read_at(fd,phoff+i*32,ph,sizeof(ph)))goto done;
        uint32_t type=word(ph),a=word(ph+8),o=word(ph+4);
        uint32_t f=word(ph+16),m=word(ph+20),flags=word(ph+24);
        s->offset=o;s->addr=a;s->file_bytes=f;s->mem_bytes=m;s->flags=flags;
        if(type==2||type==3)goto done;
        if(type!=1||!m){s->mem_bytes=0;continue;}
        if(!((a>=0x8c052800u&&a<0x8c200000u&&m<=0x8c200000u-a)||
             (a>=HEAP_START&&a<0x8c900000u&&m<=0x8c900000u-a)||
             (a>=0x8cff0000u&&a<0x8d000000u&&m<=0x8d000000u-a)||
             (a>=0xe5007000u&&a<0xe5009000u&&m<=0xe5009000u-a)||
             (a>=0xe5017000u&&a<0xe5019000u&&m<=0xe5019000u-a)))goto done;
        if(f>m||o>st.size||f>st.size-o||(flags&~7u))goto done;
        for(unsigned j=0;j<i;j++){
            const struct hh3_segment *q=&hh3_segments[j];
            if(q->mem_bytes&&a<q->addr+q->mem_bytes&&q->addr<a+m)goto done;
        }
        if(a>=HEAP_START&&a<limit)limit=a;
        if((flags&1)&&ent>=a&&ent-a<m)executable=1;
    }
    if(!executable||limit<=HEAP_START+4u*1024u*1024u+8192u||(limit&3))goto done;
    for(unsigned i=0;i<n;i++){
        const struct hh3_segment *s=&hh3_segments[i];
        if(!s->mem_bytes)continue;
        if(os_lseek(fd,(int)s->offset,0)<0)goto done;
        for(uint32_t j=0;j<s->file_bytes;){
            unsigned chunk=s->file_bytes-j;
            if(chunk>sizeof(hh3_buffer))chunk=sizeof(hh3_buffer);
            if(os_read(fd,hh3_buffer,chunk)!=(int)chunk)goto done;
            copy((void*)(s->addr+j),hh3_buffer,chunk);
            j+=chunk;
        }
        zero((void*)(s->addr+s->file_bytes),0,s->mem_bytes-s->file_bytes);
    }
    *entry=ent;*heap=limit;ok=1;
done:
    os_close(fd);
    return ok;
}

static void choose_name(unsigned i){
    const char prefix[]="\\fls0\\";
    copy(app_name,prefix,sizeof(prefix)-1);
    unsigned j=0;
    while(choices[i][j]&&j<sizeof(app_name)-sizeof(prefix)){
        app_name[sizeof(prefix)-1+j]=choices[i][j];j++;
    }
    app_name[sizeof(prefix)-1+j]=0;
}
static void draw_menu(unsigned selected){
    os_lcd_clear();
    os_debug_set_cursor(0,0);
    os_debug_print_string("Minitron",0);
    unsigned first=selected/20*20;
    for(unsigned i=first;i<count&&i<first+20;i++){
        char line[26];unsigned j=0;
        while(j<25&&choices[i][j]){line[j]=choices[i][j];j++;}
        line[j]=0;
        os_debug_set_cursor(0,i-first+2);
        os_debug_print_string(line,i==selected);
    }
    os_lcd_refresh();
}
static int launcher(uint32_t *entry,uint32_t *heap){
    uint16_t pattern[]={ '*',0 },name[128];
    struct find_info info;
    int handle;
    int rc=os_findfirst(pattern,&handle,name,&info);
    if(!rc){
        do{
            unsigned n=0;
            while(n<127&&name[n])n++;
            if(info.type!=1||n<5||n>120||name[n-4]!='.'||
               lower(name[n-3])!='h'||lower(name[n-2])!='h'||name[n-1]!='3')continue;
            char s[128];for(unsigned j=0;j<n;j++)s[j]=(char)name[j];s[n]=0;
            if(!compare(s,"autorun.hh3")){
                copy(choices[0],s,n+1);choose_name(0);
                os_findclose(handle);
                return load_app(entry,heap);
            }
            if(count==128)continue;
            unsigned i=count++;
            while(i&&compare(choices[i-1],s)>0){
                copy(choices[i],choices[i-1],128);i--;
            }
            copy(choices[i],s,n+1);
        }while(!os_findnext(handle,name,&info));
        os_findclose(handle);
    }
    if(!count){
        os_lcd_clear();os_debug_set_cursor(0,0);
        os_debug_print_string("No HH3 files",0);os_lcd_refresh();return 0;
    }
    unsigned selected=0,elapsed=0,automatic=1;
    draw_menu(selected);
    for(;;){
        uint32_t event[13]={0};
        os_get_input(event,0,0x10);
        if((event[0]>>16)==0x17&&event[1]==1){
            unsigned key=event[2]>>16;
            if(key==0x94)break;
            automatic=0;
            if(key==0x90&&selected)selected--;
            if(key==0x91&&selected+1<count)selected++;
            draw_menu(selected);
        }
        if(automatic&&elapsed>=2000000u)break;
        dly_tsk(10000);elapsed+=10000;
    }
    choose_name(selected);
    return load_app(entry,heap);
}
#endif

void firmware_main(void){
    serial("PE: BOOT SH4BE\n");
    const struct boot_info *boot=(const void*)BOOT_ADDR;
    uint32_t entry=boot->entry,heap_end=boot->heap_end;
#ifdef RUSH_HH3
    if(boot->magic==0x50454254u&&!entry){
        init_fs();
        if(!launcher(&entry,&heap_end)){serial("PE: no valid HH3\n");halt();}
    }
#endif
    if(boot->magic!=0x50454254u||!((entry>=0x8c052800u&&entry<0x8c200000u)||
         (entry>=HEAP_START&&entry<HIGH_APP_END)||
         (entry>=0x8cff0000u&&entry<0x8d000000u))||(entry&1)){serial("PE: invalid entry\n");halt();}
    if(boot->app_name[0]){
        unsigned i=0;
        while(i<sizeof(app_name)-1 && boot->app_name[i]){
            app_name[i]=boot->app_name[i];i++;
        }
        app_name[i]=0;
    }
    serial("PE: APP_NAME ");serial(app_name);serial("\n");
    if(heap_end<=HEAP_START+4u*1024u*1024u+8192u||
       heap_end>HEAP_END||(heap_end&3u)){
        serial("PE: invalid heap reservation\n");halt();
    }
#ifdef RUSH_HH3
    init_heap(heap_end < 0x8c900000u ? heap_end : 0x8c900000u);
#else
    init_heap(heap_end);
#endif
    if(boot->entry) init_fs();init_symbols();os_lcd_clear();
    void *a=os_malloc(4096),*b=os_malloc(4*1024*1024);
    if(!a||!b||((uint32_t*)a)[-1]<4096||((uint32_t*)b)[-1]<4*1024*1024){
        serial("PE: allocator ABI check failed\n");halt();
    }
    os_free(b);os_free(a);
    serial("PE: allocator ABI OK\n");
    serial("PE: ABI_READY entry=");hex(entry);serial("\n");
    /* Direct boot starts with IMASK=15; a normal OS-to-HH3 call does not.
     * gint saves and restores IMASK around driver initialization, so leave
     * it unmasked before entering the application. The board powers up with
     * interrupt priorities zero and gint installs its own vectors. */
    uint32_t sr;
    __asm__ volatile("stc sr,%0" : "=r"(sr));
    sr &= ~0xf0u;
    __asm__ volatile("ldc %0,sr" : : "r"(sr) : "memory");
    int rc=((int(*)(int,char**,char**))(uintptr_t)entry)(1,argv,env);
    if(os_serial_isopen()) os_serial_close(0);
    serial("PE: APP_RETURN ");hex(rc);serial("\n");halt();
}
