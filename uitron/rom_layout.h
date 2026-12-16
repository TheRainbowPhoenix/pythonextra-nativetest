#ifndef PE_UITRON_ROM_LAYOUT_H
#define PE_UITRON_ROM_LAYOUT_H
#include "kernel.h"
/* ROM private ABI, independent of host pointer width. Live storage on SH;
   host uses a synthetic 32-bit address window for intrusive links. */
typedef struct {
    uint32_t next,prev;
    uint8_t restore,initial_priority;
    uint16_t current_priority;
    uint32_t status,ready_queue,ready_priority,priority_bits,context;
    uint32_t timeout_next,timeout_prev,remaining,wait_object;
    uint8_t pending_create,activation_count,base_priority,pending_pattern;
    uint32_t stack_limit,entry,exinf;
} ui_rom_tcb;
/* Register save order confirmed by FUN_8002394e and FUN_8002697e,
   correcting the earlier guessed hios_tskstk labels. */
typedef struct {
    uint32_t r8,r9,mach,r10,macl,r11,gbr,r12,r13,r14;
    uint32_t r0,r1,r2,r3,r4,r5,r6,r7,pr,pc,sr,next,prev,register_size;
} ui_rom_context;
typedef struct { uint32_t next,prev; } ui_rom_ready_queue;
typedef struct { uint32_t bits[8]; } ui_rom_ready_priority;
typedef struct { uint32_t next,prev,pattern,status; } ui_rom_flag;
typedef struct { uint32_t next; union { uint32_t prev,count; } u; uint32_t max,status; } ui_rom_sem;
typedef struct {
    uint32_t next,prev,cyclic_next,cyclic_prev,alarm_next,alarm_prev,clock_low;
    uint16_t clock_high,status;
    uint32_t optimized_initial,optimized_remaining,long_tick,optimized_count,normal_count;
} ui_rom_timer;
typedef struct { uint32_t r[8],pr,pc,sr; } ui_hi7700_exception;
typedef struct { uint32_t r[8],pr,fpscr,pc,sr; } ui_hi7750_exception;
enum { UI_ROM_READY=0x100, UI_ROM_WAIT=0x200, UI_ROM_SUSPEND=0x400, UI_ROM_DORMANT=0x800,
       UI_ROM_SLEEP=0x1000, UI_ROM_DELAY=0x2000, UI_ROM_SEM=0x4000, UI_ROM_FLG=0x8000,
       UI_ROM_TIMER=0x08000000, UI_ROM_WAKE_MASK=0xf, UI_ROM_SUS_MASK=0xf0 };
typedef struct {
    ui_rom_tcb tcb[UI_TASKS+1];
    ui_rom_ready_queue ready[256];
    ui_rom_ready_priority priority;
    ui_rom_sem sem[UI_OBJECTS+1];
    ui_rom_flag flag[UI_OBJECTS+1];
    uint8_t semattr[UI_OBJECTS+1],flagattr[UI_OBJECTS+1];
    ui_rom_timer timer;
} ui_rom_tables;
extern ui_rom_tables ui_hios;
uint32_t ui_rom_address(const void *p);
_Static_assert(sizeof(ui_rom_tcb)==64,"TCB size");
_Static_assert(offsetof(ui_rom_tcb,current_priority)==10,"TCB priority");
_Static_assert(offsetof(ui_rom_tcb,status)==12,"TCB status");
_Static_assert(offsetof(ui_rom_tcb,context)==28,"TCB context");
_Static_assert(offsetof(ui_rom_tcb,timeout_next)==32,"TCB timeout node");
_Static_assert(offsetof(ui_rom_tcb,remaining)==40,"TCB delta");
_Static_assert(offsetof(ui_rom_tcb,wait_object)==44,"TCB wait");
_Static_assert(offsetof(ui_rom_tcb,activation_count)==49,"TCB activation");
_Static_assert(offsetof(ui_rom_tcb,entry)==56,"TCB entry");
_Static_assert(sizeof(ui_rom_context)==96 && offsetof(ui_rom_context,pc)==76 &&
               offsetof(ui_rom_context,mach)==8 && offsetof(ui_rom_context,gbr)==24,"ROM context");
_Static_assert(sizeof(ui_rom_ready_queue)==8 && sizeof(ui_rom_ready_priority)==32,"ready queues");
_Static_assert(sizeof(ui_rom_flag)==16 && offsetof(ui_rom_flag,pattern)==8,"flag");
_Static_assert(sizeof(ui_rom_sem)==16 && offsetof(ui_rom_sem,u)==4 &&
               offsetof(ui_rom_sem,max)==8,"semaphore");
_Static_assert(sizeof(ui_rom_timer)==52 && offsetof(ui_rom_timer,status)==30,"timer");
_Static_assert(sizeof(ui_hi7700_exception)==44 && offsetof(ui_hi7700_exception,pc)==36,"SH3 exception");
_Static_assert(sizeof(ui_hi7750_exception)==48 && offsetof(ui_hi7750_exception,pc)==40,"SH4 exception");
#endif
