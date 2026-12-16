#define _XOPEN_SOURCE 700
#include "kernel.h"
#include "rom_layout.h"
#ifdef UI_HOST
#include <ucontext.h>
#include <stdlib.h>
typedef ucontext_t Context;
#define STACK_STORAGE 32768
static void transfer(Context *from,Context *to) { if(swapcontext(from,to)<0) abort(); }
#else
typedef uint32_t Context;
#define STACK_STORAGE UI_STACK_BYTES
extern void ui_switch(Context *from,Context *to);
#define transfer ui_switch
#endif

/* Actual scheduler objects: no duplicate task state, ready ordering, object
 * counts or timeout deadline arrays. Only C-call continuation and host-only
 * address translation live outside the target-width control blocks. */
ui_rom_tables ui_hios;
typedef struct {
    T_CTSK def;
#ifdef UI_HOST
    Context ctx;
#endif
    EXINF start;
    ER result;
    FLGPTN pattern,observed;
    MODE mode;
    unsigned slot;
} TaskExtra;
static TaskExtra extra[UI_TASKS+1];
static _Alignas(16) unsigned char stacks[UI_STACK_SLOTS][STACK_STORAGE];
static ID owners[UI_STACK_SLOTS];
static Context root;
static int disabled;
static void entry(void);

#ifdef UI_HOST
#define TABLE_BASE 0x10000000u
#else
#define TABLE_BASE ((uint32_t)(uintptr_t)&ui_hios)
#endif
uint32_t ui_rom_address(const void *p) {
    return TABLE_BASE+(uint32_t)((const unsigned char *)p-(const unsigned char *)&ui_hios);
}
static uint32_t addr(const void *p) { return ui_rom_address(p); }
static uint32_t *word(uint32_t a) {
    return (uint32_t *)(void *)((unsigned char *)&ui_hios+(a-TABLE_BASE));
}
static uint32_t next(uint32_t a) { return *word(a); }
static uint32_t prev(uint32_t a) { return *word(a+4); }
static void init_queue(uint32_t h) { *word(h)=*word(h+4)=h; }
static void insert_before(uint32_t h,uint32_t a) {
    uint32_t p=prev(h);
    *word(a)=h; *word(a+4)=p; *word(p)=a; *word(h+4)=a;
}
static void unlink(uint32_t a) {
    uint32_t n=next(a),p=prev(a);
    *word(p)=n; *word(n+4)=p; *word(a)=*word(a+4)=0;
}
static ui_rom_tcb *tcb(ID id) { return &ui_hios.tcb[id]; }
static uint32_t node(ID id) { return addr(tcb(id)); }
static ID node_id(uint32_t a) { return (ID)((a-addr(tcb(0)))/sizeof(ui_rom_tcb)); }
static ID current_id(void) {
    return ui_hios.sys.current_tcb==UINT32_MAX?0:node_id(ui_hios.sys.current_tcb);
}
#define current (current_id())
static void set_current(ID id) {
    ui_hios.sys.current_tcb=id?node(id):UINT32_MAX;
}
static uint32_t timer_node(ID id) { return addr(&tcb(id)->timeout_next); }
static ID timer_id(uint32_t a) { return node_id(a-(uint32_t)offsetof(ui_rom_tcb,timeout_next)); }
static uint32_t timer_head(void) { return addr(&ui_hios.timer); }
static uint32_t sem_head(ID id) { return addr(&ui_hios.sem[id]); }
static uint32_t flag_head(ID id) { return addr(&ui_hios.flag[id]); }
static int valid_task(ID id) { return id>0 && id<=UI_TASKS; }
static int valid_object(ID id) { return id>0 && id<=UI_OBJECTS; }
static ID self(ID id) { return id? id:current; }
static ER task_error(ID id) { return !valid_task(id)?E_ID:!tcb(id)->status?E_NOEXS:E_OK; }
static ER sem_error(ID id) { return !valid_object(id)?E_ID:ui_hios.semattr[id]==0xff?E_NOEXS:E_OK; }
static ER flag_error(ID id) { return !valid_object(id)?E_ID:ui_hios.flagattr[id]==0xff?E_NOEXS:E_OK; }
static void priority(ID id,PRI p) {
    ui_rom_tcb *t=tcb(id);
    t->current_priority=(uint16_t)p; t->base_priority=(uint8_t)p;
    t->ready_queue=addr(&ui_hios.ready[p]);
    t->ready_priority=addr(&ui_hios.priority.bits[(unsigned)p>>5]);
    t->priority_bits=0x80000000u>>((unsigned)p&31);
}
static ID ready(void);
static void ready_add(ID id) {
    ui_rom_tcb *t=tcb(id);
    t->status|=UI_ROM_READY;
    insert_before(t->ready_queue,node(id));
    *word(t->ready_priority)|=t->priority_bits;
    (void)ready();
}
static void ready_remove(ID id) {
    ui_rom_tcb *t=tcb(id); unlink(node(id)); t->status&=~(uint32_t)UI_ROM_READY;
    if(next(t->ready_queue)==t->ready_queue) *word(t->ready_priority)&=~t->priority_bits;
    (void)ready();
}
static ID ready(void) {
    for(unsigned p=1;p<=UI_MAX_PRIORITY;p++) {
        if(ui_hios.priority.bits[p>>5]&(0x80000000u>>(p&31))) {
            uint32_t n=ui_hios.ready[p].next;
            ui_hios.sys.next_tcb=n; ui_hios.sys.max_priority=p;
            return node_id(n);
        }
    }
    ui_hios.sys.next_tcb=UINT32_MAX; ui_hios.sys.max_priority=0x100;
    return 0;
}
static void wait_insert(ID id,uint32_t h,ATR attr) {
    uint32_t n=next(h);
    if(attr&TA_TPRI) {
        while(n!=h && tcb(node_id(n))->current_priority<=tcb(id)->current_priority) n=next(n);
    } else n=h;
    insert_before(n,node(id));
}
static void object_insert(ID id,uint32_t reason,ID object) {
    uint32_t h;
    if(reason==UI_ROM_SEM) {
        h=sem_head(object);
        /* Empty semaphore's second word is the count, not a link. */
        if(next(h)==h) *word(h+4)=h;
        wait_insert(id,h,ui_hios.semattr[object]);
        ui_hios.sem[object].status|=2;
    } else if(reason==UI_ROM_FLG) {
        h=flag_head(object);
        wait_insert(id,h,ui_hios.flagattr[object]);
        ui_hios.flag[object].status|=2;
    } else return;
    tcb(id)->wait_object=h;
}
static void object_remove(ID id) {
    ui_rom_tcb *t=tcb(id);
    uint32_t h=t->wait_object;
    if(!h) return;
    unlink(node(id));
    if(t->status&UI_ROM_SEM) {
        ID o=(ID)((h-sem_head(0))/sizeof(ui_rom_sem));
        ui_hios.sem[o].status|=2;
        if(next(h)==h) { ui_hios.sem[o].u.count=0; ui_hios.sem[o].status|=1; }
    } else if(t->status&UI_ROM_FLG) {
        ID o=(ID)((h-flag_head(0))/sizeof(ui_rom_flag));
        ui_hios.flag[o].status|=2;
    }
    t->wait_object=0;
}
static void timer_insert(ID id,uint32_t delta) {
    uint32_t h=timer_head(),n=next(h);
    while(n!=h) {
        ui_rom_tcb *t=tcb(timer_id(n));
        if(delta<t->remaining) { t->remaining-=delta; break; }
        delta-=t->remaining; n=next(n);
    }
    tcb(id)->remaining=delta; tcb(id)->status|=UI_ROM_TIMER;
    insert_before(n,timer_node(id)); ui_hios.timer.status|=4;
}
static void timer_remove(ID id) {
    ui_rom_tcb *t=tcb(id);
    if(!(t->status&UI_ROM_TIMER)) return;
    uint32_t n=next(timer_node(id));
    if(n!=timer_head()) tcb(timer_id(n))->remaining+=t->remaining;
    unlink(timer_node(id)); t->remaining=0; t->status&=~(uint32_t)UI_ROM_TIMER;
    ui_hios.timer.status|=4;
}
static TMO left(ID id) {
    if(!(tcb(id)->status&UI_ROM_TIMER)) return TMO_FEVR;
    uint32_t sum=0,h=timer_head();
    for(uint32_t n=next(h);n!=h;n=next(n)) {
        ID i=timer_id(n); sum+=tcb(i)->remaining; if(i==id) return (TMO)sum;
    }
    return TMO_FEVR;
}
static void prepare(ID id,EXINF start) {
    TaskExtra *e=&extra[id]; ui_rom_tcb *t=tcb(id);
    e->start=start; e->result=E_OK;
    t->status=0; t->pending_pattern=0; t->wait_object=0; t->remaining=0;
    priority(id,t->initial_priority);
#ifdef UI_HOST
    if(getcontext(&e->ctx)<0) abort();
    e->ctx.uc_stack.ss_sp=stacks[e->slot];
    e->ctx.uc_stack.ss_size=sizeof stacks[e->slot];
    e->ctx.uc_stack.ss_flags=0; e->ctx.uc_link=0;
    makecontext(&e->ctx,entry,0);
    t->context=0; /* Host context is not a SuperH frame. */
#else
    uint32_t *sp=(uint32_t *)(void *)(stacks[e->slot]+STACK_STORAGE);
    sp-=24;
    for(unsigned i=0;i<24;i++) sp[i]=0;
    sp[18]=(uint32_t)(uintptr_t)entry; sp[19]=sp[18];
    t->context=(uint32_t)(uintptr_t)sp; t->restore=2;
#endif
    ready_add(id);
}
static void to_root(ID id) {
#ifdef UI_HOST
    transfer(&extra[id].ctx,&root);
#else
    tcb(id)->restore=1;
    transfer(&tcb(id)->context,&root);
#endif
}
static void from_root(ID id) {
#ifdef UI_HOST
    transfer(&root,&extra[id].ctx);
#else
    transfer(&root,&tcb(id)->context);
#endif
}
void ui_reset(void) {
    if(ui_hios.sys.current_tcb!=0 && current) return;
    ui_hios=(ui_rom_tables){0};
    set_current(0);
    for(ID i=0;i<=UI_TASKS;i++) extra[i]=(TaskExtra){0};
    for(unsigned i=0;i<UI_STACK_SLOTS;i++) owners[i]=0;
    for(unsigned i=0;i<=UI_MAX_PRIORITY;i++) init_queue(addr(&ui_hios.ready[i]));
    for(ID i=0;i<=UI_OBJECTS;i++) {
        ui_hios.semattr[i]=ui_hios.flagattr[i]=0xff;
        ui_hios.sem[i].next=sem_head(i); init_queue(flag_head(i));
    }
    init_queue(timer_head());
    init_queue(addr(&ui_hios.timer.cyclic_next));
    init_queue(addr(&ui_hios.timer.alarm_next));
    ui_hios.sys.next_tcb=UINT32_MAX; ui_hios.sys.max_priority=0x100;
    ui_hios.config=(ui_rom_sysmt){
        .max_task=UI_TASKS,.static_task=UI_STATIC_TASKS,.max_priority=UI_MAX_PRIORITY,
        .max_flag=UI_OBJECTS,.max_sem=UI_OBJECTS,
        .syscb=addr(&ui_hios.sys),.ready_priority=addr(&ui_hios.priority),
        .ready_queue=addr(&ui_hios.ready[0]),.tcb=addr(tcb(0)),
        .flag=flag_head(0),.flagattr=addr(&ui_hios.flagattr[0]),
        .sem=sem_head(0),.semattr=addr(&ui_hios.semattr[0]),
        .timer=timer_head(),.tick_numerator=1,.tick_denominator=1,
    };
    disabled=0;
}
static void dispatch(void) {
    ID n=ready();
    ui_hios.sys.dispatch_request=(n!=current)?2:0;
    if(current && !disabled && n!=current) to_root(current);
}
static void release(ID id,ER result) {
    ui_rom_tcb *t=tcb(id);
    object_remove(id); timer_remove(id);
    t->status&=~(uint32_t)(UI_ROM_WAIT|UI_ROM_SLEEP|UI_ROM_DELAY|UI_ROM_SEM|UI_ROM_FLG);
    extra[id].result=result;
    if(!(t->status&UI_ROM_SUSPEND)) ready_add(id);
}
static ER block(uint32_t reason,ID object,TMO tmo) {
    ID id=current; ui_rom_tcb *t=tcb(id);
    ready_remove(id); t->status|=UI_ROM_WAIT|reason;
    object_insert(id,reason,object);
    if(tmo!=TMO_FEVR) timer_insert(id,(uint32_t)tmo);
    to_root(id); return extra[id].result;
}
ER ui_run(void) {
    if(current) return E_CTX;
    ID id;
    while((id=ready())!=0) {
        set_current(id); ui_hios.sys.dispatch_request=0;
        from_root(id); set_current(0);
        if((tcb(id)->status&UI_ROM_DORMANT) && tcb(id)->activation_count) {
            --tcb(id)->activation_count; prepare(id,extra[id].def.exinf);
        }
    }
    return E_OK;
}
ER ui_tick(uint32_t ticks) {
    if(current) return E_CTX;
    if(ticks>0x7fffffffu) return E_PAR;
    uint32_t old=ui_hios.timer.clock_low;
    ui_hios.timer.clock_low+=ticks;
    if(ui_hios.timer.clock_low<old) ++ui_hios.timer.clock_high;
    uint32_t h=timer_head();
    while(next(h)!=h) {
        ID id=timer_id(next(h)); ui_rom_tcb *t=tcb(id);
        if(t->remaining>ticks) { t->remaining-=ticks; break; }
        ticks-=t->remaining; t->remaining=0;
        release(id,(t->status&UI_ROM_DELAY)?E_OK:E_TMOUT);
    }
    return E_OK;
}
static void entry(void) { extra[current].def.task(extra[current].start); ext_tsk(); }
ER cre_tsk(ID id,const T_CTSK *p) {
    if(!valid_task(id)) return E_ID;
    if(!p || !p->task || p->itskpri<1 || p->itskpri>UI_MAX_PRIORITY || !p->stksz) return E_PAR;
    if(p->tskatr&~(ATR)TA_ACT) return E_RSATR;
    if(p->stk || p->stksz>UI_STACK_BYTES) return E_NOSPT;
    if(tcb(id)->status) return E_OBJ;
    unsigned slot=0; while(slot<UI_STACK_SLOTS && owners[slot]) ++slot;
    if(slot==UI_STACK_SLOTS) return E_NOMEM;
    owners[slot]=id; extra[id].def=*p; extra[id].slot=slot;
    *tcb(id)=(ui_rom_tcb){0}; tcb(id)->initial_priority=(uint8_t)p->itskpri;
    priority(id,p->itskpri); tcb(id)->status=UI_ROM_DORMANT;
    tcb(id)->exinf=(uint32_t)p->exinf;
#ifndef UI_HOST
    tcb(id)->entry=(uint32_t)(uintptr_t)p->task;
    tcb(id)->stack_limit=(uint32_t)(uintptr_t)stacks[slot];
#endif
    if(p->tskatr&TA_ACT) { prepare(id,p->exinf); dispatch(); }
    return E_OK;
}
ER acre_tsk(const T_CTSK *p) {
    /* ROM allocates IDs downward and excludes statically reserved ID 1. */
    for(ID id=UI_TASKS;id>UI_STATIC_TASKS;--id) if(!tcb(id)->status) {
        ER e=cre_tsk(id,p); return e?e:id;
    }
    return E_NOID;
}
ER del_tsk(ID id) {
    ER e=task_error(id); if(e) return e;
    if(!(tcb(id)->status&UI_ROM_DORMANT)) return E_OBJ;
    owners[extra[id].slot]=0; *tcb(id)=(ui_rom_tcb){0}; extra[id]=(TaskExtra){0};
    return E_OK;
}
static void dormant(ID id) {
    ui_rom_tcb *t=tcb(id);
    if(t->status&UI_ROM_READY) ready_remove(id);
    if(t->status&UI_ROM_WAIT) { object_remove(id); timer_remove(id); }
    t->status=UI_ROM_DORMANT; t->pending_pattern=0;
    priority(id,t->initial_priority);
}
ER ter_tsk(ID id) {
    ER e=task_error(id); if(e) return e;
    if(id==current || (tcb(id)->status&UI_ROM_DORMANT)) return E_OBJ;
    dormant(id);
    if(tcb(id)->activation_count) { --tcb(id)->activation_count; prepare(id,extra[id].def.exinf); }
    dispatch(); return E_OK;
}
ER act_tsk(ID id) {
    id=self(id); ER e=task_error(id); if(e) return e;
    ui_rom_tcb *t=tcb(id);
    if(t->status&UI_ROM_DORMANT) { prepare(id,extra[id].def.exinf); dispatch(); }
    else { if(t->activation_count==UI_MAX_ACT) return E_QOVR; ++t->activation_count; }
    return E_OK;
}
ER sta_tsk(ID id,EXINF start) {
    ER e=task_error(id); if(e) return e;
    if(!(tcb(id)->status&UI_ROM_DORMANT)) return E_OBJ;
    prepare(id,start); dispatch(); return E_OK;
}
void ext_tsk(void) {
    ID id=current; dormant(id); disabled=0; to_root(id); for(;;) {}
}
ER ref_tsk(ID id,T_RTSK *p) {
    id=self(id); ER e=task_error(id); if(e) return e; if(!p) return E_PAR;
    ui_rom_tcb *t=tcb(id); uint32_t s=t->status;
    uint32_t stat=(s&UI_ROM_DORMANT)?TTS_DMT:(s&UI_ROM_WAIT)?
        ((s&UI_ROM_SUSPEND)?TTS_WAS:TTS_WAI):(s&UI_ROM_SUSPEND)?TTS_SUS:id==current?TTS_RUN:TTS_RDY;
    uint32_t reason=(s&UI_ROM_SLEEP)?TTW_SLP:(s&UI_ROM_DELAY)?TTW_DLY:
        (s&UI_ROM_SEM)?TTW_SEM:(s&UI_ROM_FLG)?TTW_FLG:0;
    ID object=0;
    if(s&UI_ROM_SEM) object=(ID)((t->wait_object-sem_head(0))/sizeof(ui_rom_sem));
    if(s&UI_ROM_FLG) object=(ID)((t->wait_object-flag_head(0))/sizeof(ui_rom_flag));
    *p=(T_RTSK){.tskstat=stat,.tskpri=(PRI)t->current_priority,.tskbpri=t->base_priority,
        .tskwait=reason,.wobjid=object,.lefttmo=(s&UI_ROM_WAIT)?left(id):0,
        .actcnt=t->activation_count,.wupcnt=s&15,.suscnt=(s>>4)&15};
    return E_OK;
}
ER sus_tsk(ID id) {
    id=self(id); ER e=task_error(id); if(e) return e;
    ui_rom_tcb *t=tcb(id);
    if(id==current && disabled) return E_CTX;
    if(t->status&UI_ROM_DORMANT) return E_OBJ;
    if((t->status&UI_ROM_SUS_MASK)==UI_ROM_SUS_MASK) return E_QOVR;
    if(t->status&UI_ROM_READY) ready_remove(id);
    t->status=(t->status|UI_ROM_SUSPEND)+0x10;
    dispatch(); return E_OK;
}
static ER resume(ID id,int force) {
    ER e=task_error(id); if(e) return e;
    ui_rom_tcb *t=tcb(id); if(!(t->status&UI_ROM_SUSPEND)) return E_OBJ;
    if(force) t->status&=~(uint32_t)UI_ROM_SUS_MASK; else t->status-=0x10;
    if(!(t->status&UI_ROM_SUS_MASK)) {
        t->status&=~(uint32_t)UI_ROM_SUSPEND;
        if(!(t->status&UI_ROM_WAIT)) ready_add(id);
    }
    dispatch(); return E_OK;
}
ER rsm_tsk(ID id) { return resume(id,0); }
ER frsm_tsk(ID id) { return resume(id,1); }
ER can_act(ID id) {
    id=self(id); ER e=task_error(id); if(e) return e;
    ER n=tcb(id)->activation_count; tcb(id)->activation_count=0; return n;
}
ER can_wup(ID id) {
    id=self(id); ER e=task_error(id); if(e) return e;
    if(tcb(id)->status&UI_ROM_DORMANT) return E_OBJ;
    ER n=(ER)(tcb(id)->status&15); tcb(id)->status&=~15u; return n;
}
ER get_pri(ID id,PRI *p) {
    id=self(id); ER e=task_error(id); if(e) return e;
    if(!p) return E_PAR;
    if(tcb(id)->status&UI_ROM_DORMANT) return E_OBJ;
    *p=(PRI)tcb(id)->current_priority; return E_OK;
}
ER chg_pri(ID id,PRI p) {
    id=self(id); ER e=task_error(id); if(e) return e;
    if(p<0 || p>UI_MAX_PRIORITY) return E_PAR;
    ui_rom_tcb *t=tcb(id); if(t->status&UI_ROM_DORMANT) return E_OBJ;
    if(!p) p=t->initial_priority;
    uint32_t s=t->status;
    if(s&UI_ROM_READY) { ready_remove(id); priority(id,p); ready_add(id); }
    else {
        priority(id,p);
        if(s&(UI_ROM_SEM|UI_ROM_FLG)) {
            int sem=(s&UI_ROM_SEM)!=0;
            ID o=sem?(ID)((t->wait_object-sem_head(0))/sizeof(ui_rom_sem)):
                     (ID)((t->wait_object-flag_head(0))/sizeof(ui_rom_flag));
            if((sem?ui_hios.semattr[o]:ui_hios.flagattr[o])&TA_TPRI) {
                object_remove(id); object_insert(id,sem?UI_ROM_SEM:UI_ROM_FLG,o);
            }
        }
    }
    dispatch(); return E_OK;
}
ER rot_rdq(PRI p) {
    if(!p && current) p=(PRI)tcb(current)->current_priority;
    if(p<1 || p>UI_MAX_PRIORITY) return E_PAR;
    uint32_t h=addr(&ui_hios.ready[p]),n=next(h);
    if(n!=h) { unlink(n); insert_before(h,n); }
    dispatch(); return E_OK;
}
ER get_tid(ID *id) { if(!id) return E_PAR; *id=current; return E_OK; }
ER dis_dsp(void) { if(!current) return E_CTX; disabled=1; return E_OK; }
ER ena_dsp(void) { if(!current) return E_CTX; disabled=0; dispatch(); return E_OK; }
ER tslp_tsk(TMO tmo) {
    if(!current || disabled) return E_CTX;
    if(tmo<TMO_FEVR) return E_PAR;
    if(tcb(current)->status&15) { --tcb(current)->status; return E_OK; }
    return tmo==TMO_POL?E_TMOUT:block(UI_ROM_SLEEP,0,tmo);
}
ER slp_tsk(void) { return tslp_tsk(TMO_FEVR); }
ER dly_tsk(uint32_t delay) {
    if(!current || disabled) return E_CTX;
    if(delay>0x7fffffffu) return E_PAR;
    return block(UI_ROM_DELAY,0,(TMO)delay);
}
ER wup_tsk(ID id) {
    id=self(id); ER e=task_error(id); if(e) return e;
    ui_rom_tcb *t=tcb(id); if(t->status&UI_ROM_DORMANT) return E_OBJ;
    if((t->status&(UI_ROM_WAIT|UI_ROM_SLEEP))==(UI_ROM_WAIT|UI_ROM_SLEEP)) { release(id,E_OK); dispatch(); }
    else { if((t->status&15)==UI_MAX_WUP) return E_QOVR; ++t->status; }
    return E_OK;
}
ER rel_wai(ID id) {
    ER e=task_error(id); if(e) return e;
    if(!(tcb(id)->status&UI_ROM_WAIT)) return E_OBJ;
    release(id,E_RLWAI); dispatch(); return E_OK;
}
ER cre_sem(ID id,const T_CSEM *p) {
    if(!valid_object(id)) return E_ID;
    if(!p || !p->maxsem || p->maxsem>65535 || p->isemcnt>p->maxsem) return E_PAR;
    if(p->sematr&~(ATR)TA_TPRI) return E_RSATR;
    if(ui_hios.semattr[id]!=0xff) return E_OBJ;
    ui_hios.semattr[id]=(uint8_t)p->sematr;
    ui_hios.sem[id]=(ui_rom_sem){.next=sem_head(id),.u.count=p->isemcnt,.max=p->maxsem};
    return E_OK;
}
ER del_sem(ID id) {
    ER e=sem_error(id); if(e) return e;
    uint32_t h=sem_head(id);
    while(next(h)!=h) release(node_id(next(h)),E_DLT);
    ui_hios.semattr[id]=0xff; dispatch(); return E_OK;
}
ER sig_sem(ID id) {
    ER e=sem_error(id); if(e) return e;
    ui_rom_sem *s=&ui_hios.sem[id]; uint32_t h=sem_head(id);
    if(s->next!=h) { release(node_id(s->next),E_OK); dispatch(); }
    else { if(s->u.count==s->max) return E_QOVR; ++s->u.count; s->status|=1; }
    return E_OK;
}
ER twai_sem(ID id,TMO tmo) {
    if(!current || (disabled && tmo!=TMO_POL)) return E_CTX;
    ER e=sem_error(id); if(e) return e; if(tmo<TMO_FEVR) return E_PAR;
    ui_rom_sem *s=&ui_hios.sem[id];
    if(s->next==sem_head(id) && s->u.count) { --s->u.count; s->status|=1; return E_OK; }
    return tmo==TMO_POL?E_TMOUT:block(UI_ROM_SEM,id,tmo);
}
ER wai_sem(ID id) { return twai_sem(id,TMO_FEVR); }
ER pol_sem(ID id) { return twai_sem(id,TMO_POL); }
ER ref_sem(ID id,T_RSEM *p) {
    ER e=sem_error(id); if(e) return e; if(!p) return E_PAR;
    ui_rom_sem *s=&ui_hios.sem[id]; int empty=s->next==sem_head(id);
    *p=(T_RSEM){empty?0:node_id(s->next),empty?s->u.count:0}; return E_OK;
}
ER cre_flg(ID id,const T_CFLG *p) {
    if(!valid_object(id)) return E_ID;
    if(!p) return E_PAR;
    if(p->flgatr&~(ATR)(TA_TPRI|TA_WMUL|TA_CLR)) return E_RSATR;
    if(ui_hios.flagattr[id]!=0xff) return E_OBJ;
    ui_hios.flagattr[id]=(uint8_t)p->flgatr;
    ui_hios.flag[id]=(ui_rom_flag){flag_head(id),flag_head(id),p->iflgptn,0}; return E_OK;
}
ER del_flg(ID id) {
    ER e=flag_error(id); if(e) return e;
    uint32_t h=flag_head(id);
    while(next(h)!=h) release(node_id(next(h)),E_DLT);
    ui_hios.flagattr[id]=0xff; dispatch(); return E_OK;
}
static int match(FLGPTN value,FLGPTN bits,MODE mode) {
    return mode==TWF_ORW?(value&bits)!=0:(value&bits)==bits;
}
ER set_flg(ID id,FLGPTN bits) {
    ER e=flag_error(id); if(e) return e;
    ui_rom_flag *f=&ui_hios.flag[id]; f->pattern|=bits; f->status|=1;
    uint32_t h=flag_head(id),n=next(h);
    while(n!=h) {
        ID w=node_id(n); n=next(n);
        if(match(f->pattern,extra[w].pattern,extra[w].mode)) {
            extra[w].observed=f->pattern; release(w,E_OK);
            if(ui_hios.flagattr[id]&TA_CLR) { f->pattern=0; break; }
        }
    }
    dispatch(); return E_OK;
}
ER clr_flg(ID id,FLGPTN mask) {
    ER e=flag_error(id); if(e) return e;
    ui_hios.flag[id].pattern&=mask; ui_hios.flag[id].status|=1; return E_OK;
}
ER twai_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out,TMO tmo) {
    if(!current || (disabled && tmo!=TMO_POL)) return E_CTX;
    ER e=flag_error(id); if(e) return e;
    if(!bits || !out || (mode!=TWF_ANDW && mode!=TWF_ORW) || tmo<TMO_FEVR) return E_PAR;
    ui_rom_flag *f=&ui_hios.flag[id];
    if(!(ui_hios.flagattr[id]&TA_WMUL) && f->next!=flag_head(id)) return E_ILUSE;
    if(match(f->pattern,bits,mode)) {
        *out=f->pattern;
        if(ui_hios.flagattr[id]&TA_CLR) { f->pattern=0; f->status|=1; }
        return E_OK;
    }
    if(tmo==TMO_POL) return E_TMOUT;
    TaskExtra *x=&extra[current]; x->pattern=bits; x->mode=mode;
    e=block(UI_ROM_FLG,id,tmo); if(e==E_OK) *out=x->observed; return e;
}
ER wai_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out) { return twai_flg(id,bits,mode,out,TMO_FEVR); }
ER pol_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out) { return twai_flg(id,bits,mode,out,TMO_POL); }
ER ref_flg(ID id,T_RFLG *p) {
    ER e=flag_error(id); if(e) return e; if(!p) return E_PAR;
    ui_rom_flag *f=&ui_hios.flag[id];
    *p=(T_RFLG){f->next==flag_head(id)?0:node_id(f->next),f->pattern}; return E_OK;
}
