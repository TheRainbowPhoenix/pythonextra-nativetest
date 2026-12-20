#include "abi.h"
#include "serial.h"
extern void *os_sbrk(long);
extern int os_sbrk_mode(int);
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
    SYM("File_Write",os_write);SYM("File_Remove",os_remove);SYM("File_Mkdir",os_mkdir);SYM("File_Rename",os_readonly);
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
void firmware_main(void){
    serial("PE: BOOT SH4BE\n");
    const struct boot_info *boot=(const void*)BOOT_ADDR;
    if(boot->magic!=0x50454254u||!((boot->entry>=0x8c052800u&&boot->entry<0x8c200000u)||
         (boot->entry>=HEAP_START&&boot->entry<HIGH_APP_END)||
         (boot->entry>=0x8cff0000u&&boot->entry<0x8d000000u))||(boot->entry&1)){serial("PE: invalid entry\n");halt();}
    if(boot->app_name[0]){
        unsigned i=0;
        while(i<sizeof(app_name)-1 && boot->app_name[i]){
            app_name[i]=boot->app_name[i];i++;
        }
        app_name[i]=0;
    }
    serial("PE: APP_NAME ");serial(app_name);serial("\n");
    if(boot->heap_end<=HEAP_START+4u*1024u*1024u+8192u||
       boot->heap_end>HEAP_END||(boot->heap_end&3u)){
        serial("PE: invalid heap reservation\n");halt();
    }
#ifdef RUSH_HH3
    init_heap(boot->heap_end < 0x8c900000u ? boot->heap_end : 0x8c900000u);
#else
    init_heap(boot->heap_end);
#endif
    init_fs();init_symbols();os_lcd_clear();
    void *a=os_malloc(4096),*b=os_malloc(4*1024*1024);
    if(!a||!b||((uint32_t*)a)[-1]<4096||((uint32_t*)b)[-1]<4*1024*1024){
        serial("PE: allocator ABI check failed\n");halt();
    }
    os_free(b);os_free(a);
    serial("PE: allocator ABI OK\n");
    serial("PE: ABI_READY entry=");hex(boot->entry);serial("\n");
    /* Direct boot starts with IMASK=15; a normal OS-to-HH3 call does not.
     * gint saves and restores IMASK around driver initialization, so leave
     * it unmasked before entering the application. The board powers up with
     * interrupt priorities zero and gint installs its own vectors. */
    uint32_t sr;
    __asm__ volatile("stc sr,%0" : "=r"(sr));
    sr &= ~0xf0u;
    __asm__ volatile("ldc %0,sr" : : "r"(sr) : "memory");
    int rc=((int(*)(int,char**,char**))(uintptr_t)boot->entry)(1,argv,env);
    if(os_serial_isopen()) os_serial_close(0);
    serial("PE: APP_RETURN ");hex(rc);serial("\n");halt();
}
