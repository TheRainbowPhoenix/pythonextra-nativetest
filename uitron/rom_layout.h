#ifndef PE_UITRON_ROM_LAYOUT_H
#define PE_UITRON_ROM_LAYOUT_H
#include <stdint.h>
#include <stddef.h>
/* Observational layouts only. 32-bit target addresses, never host pointers.
 * The active scheduler does not claim to implement ROM private queues yet. */
typedef struct {
    uint32_t next,prev;
    uint8_t restore,initial_priority;
    uint16_t current_priority;
    uint32_t status,ready_queue,ready_priority,priority_bits,context;
    uint32_t timeout_next,timeout_prev,remaining,wait_object;
    uint8_t pending_create,activation_count,base_priority,pending_pattern;
    uint32_t stack_limit,entry,exinf;
} ui_rom_tcb;
typedef struct {
    uint32_t r8,r9,r10,r11,mach,r12,macl,r13,gbr,r14;
    uint32_t r0,r1,r2,r3,r4,r5,r6,r7,pr,pc,sr,next,prev,register_size;
} ui_rom_context;
typedef struct { uint32_t next,prev; } ui_rom_ready_queue;
typedef struct { uint32_t bits[8]; } ui_rom_ready_priority;
typedef struct { uint32_t next,prev,pattern,status,size; } ui_rom_flag;
typedef struct { uint32_t r[8],pr,pc,sr; } ui_hi7700_exception;
typedef struct { uint32_t r[8],pr,fpscr,pc,sr; } ui_hi7750_exception;
enum { UI_ROM_READY=0x100, UI_ROM_WAIT=0x200, UI_ROM_SUSPEND=0x400, UI_ROM_DORMANT=0x800 };
_Static_assert(sizeof(ui_rom_tcb)==64,"TCB size");
_Static_assert(offsetof(ui_rom_tcb,current_priority)==10,"TCB priority");
_Static_assert(offsetof(ui_rom_tcb,status)==12,"TCB status");
_Static_assert(offsetof(ui_rom_tcb,context)==28,"TCB context");
_Static_assert(offsetof(ui_rom_tcb,wait_object)==44,"TCB wait");
_Static_assert(offsetof(ui_rom_tcb,activation_count)==49,"TCB activation");
_Static_assert(offsetof(ui_rom_tcb,entry)==56,"TCB entry");
_Static_assert(sizeof(ui_rom_context)==96 && offsetof(ui_rom_context,pc)==76,"ROM context");
_Static_assert(sizeof(ui_rom_ready_queue)==8 && sizeof(ui_rom_ready_priority)==32,"ready queues");
_Static_assert(sizeof(ui_rom_flag)==20 && offsetof(ui_rom_flag,pattern)==8,"flag");
_Static_assert(sizeof(ui_hi7700_exception)==44 && offsetof(ui_hi7700_exception,pc)==36,"SH3 exception");
_Static_assert(sizeof(ui_hi7750_exception)==48 && offsetof(ui_hi7750_exception,pc)==40,"SH4 exception");
#endif
