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
typedef uint32_t *Context;
#define STACK_STORAGE UI_STACK_BYTES
extern void ui_switch(Context *from,Context *to);
#define transfer ui_switch
#endif

typedef struct {
    T_CTSK def;
    Context ctx;
    uint32_t state,order,wait,act,wup;
    PRI priority;
    ID object;
    TMO remaining;
    ER result;
    FLGPTN pattern,observed;
    MODE mode;
    EXINF start;
} Tcb;
typedef struct { uint32_t exists,attr,count,max; } Sem;
typedef struct { uint32_t exists,attr,pattern; } Flag;
static Tcb tasks[UI_TASKS+1];
static Sem sems[UI_OBJECTS+1];
static Flag flags[UI_OBJECTS+1];
static _Alignas(16) unsigned char stacks[UI_TASKS][STACK_STORAGE];
static Context root;
static ID current;
static uint32_t sequence;
static int disabled;
static void entry(void);

static int valid_task(ID id) { return id>0 && id<=UI_TASKS; }
static int valid_object(ID id) { return id>0 && id<=UI_OBJECTS; }
static ER task_error(ID id) { return !valid_task(id)?E_ID:!tasks[id].state?E_NOEXS:E_OK; }
static ER sem_error(ID id) { return !valid_object(id)?E_ID:!sems[id].exists?E_NOEXS:E_OK; }
static ER flag_error(ID id) { return !valid_object(id)?E_ID:!flags[id].exists?E_NOEXS:E_OK; }
static int earlier(ID a,ID b,int priority) {
    return !b || (priority && tasks[a].priority!=tasks[b].priority ?
        tasks[a].priority<tasks[b].priority :
        (int32_t)(tasks[a].order-tasks[b].order)<0);
}
static ID ready(void) {
    ID best=0;
    for(ID i=1;i<=UI_TASKS;i++) if(tasks[i].state==TTS_RDY && earlier(i,best,1)) best=i;
    return best;
}
static ID waiter(uint32_t kind,ID object,ATR attr) {
    ID best=0;
    for(ID i=1;i<=UI_TASKS;i++)
        if(tasks[i].state==TTS_WAI && tasks[i].wait==kind && tasks[i].object==object &&
           earlier(i,best,attr&TA_TPRI)) best=i;
    return best;
}
static void prepare(ID id,EXINF start) {
    Tcb *t=&tasks[id];
    t->start=start; t->priority=t->def.itskpri; t->state=TTS_RDY; t->order=++sequence;
    t->wait=0; t->object=0; t->remaining=0; t->wup=0; t->result=E_OK;
#ifdef UI_HOST
    if(getcontext(&t->ctx)<0) abort();
    t->ctx.uc_stack.ss_sp=stacks[id-1];
    t->ctx.uc_stack.ss_size=sizeof stacks[id-1];
    t->ctx.uc_stack.ss_flags=0;
    t->ctx.uc_link=0;
    makecontext(&t->ctx,entry,0);
#else
    uint32_t *sp=(uint32_t *)(void *)(stacks[id-1]+STACK_STORAGE);
    /* ui_switch pops PR followed by R14..R8. This is a C call frame,
       deliberately not the ROM exception/context frame. */
    sp-=8;
    for(unsigned i=0;i<8;i++) sp[i]=0;
    sp[0]=(uint32_t)(uintptr_t)entry;
    t->ctx=sp;
#endif
}
void ui_reset(void) {
    if(current) return;
    for(ID i=0;i<=UI_TASKS;i++) tasks[i]=(Tcb){0};
    for(ID i=0;i<=UI_OBJECTS;i++) { sems[i]=(Sem){0}; flags[i]=(Flag){0}; }
    sequence=0; disabled=0;
}
static void dispatch(void) {
    if(!current || disabled) return;
    ID n=ready();
    if(n && earlier(n,current,1)) {
        tasks[current].state=TTS_RDY;
        transfer(&tasks[current].ctx,&root);
    }
}
static void release(ID id,ER result) {
    Tcb *t=&tasks[id]; t->state=TTS_RDY; t->order=++sequence;
    t->result=result; t->wait=0; t->object=0; t->remaining=0;
}
static ER block(uint32_t kind,ID id,TMO tmo) {
    Tcb *t=&tasks[current];
    t->state=TTS_WAI; t->wait=kind; t->object=id; t->remaining=tmo; t->order=++sequence;
    transfer(&t->ctx,&root);
    return t->result;
}
ER ui_run(void) {
    if(current) return E_CTX;
    ID id;
    while((id=ready())!=0) {
        current=id; tasks[id].state=TTS_RUN;
        transfer(&root,&tasks[id].ctx);
        current=0;
        if(tasks[id].state==TTS_DMT && tasks[id].act) {
            --tasks[id].act; prepare(id,tasks[id].def.exinf);
        }
    }
    return E_OK;
}
ER ui_tick(uint32_t ticks) {
    if(current) return E_CTX;
    if(ticks>0x7fffffffu) return E_PAR;
    /* Release expired waits in deadline order, then FIFO wait order for ties.
       ui_tick batches time without running tasks between individual ticks. */
    for(;;) {
        ID first=0;
        for(ID i=1;i<=UI_TASKS;i++) {
            Tcb *t=&tasks[i];
            if(t->state!=TTS_WAI || t->remaining==TMO_FEVR || (uint32_t)t->remaining>ticks) continue;
            if(!first || t->remaining<tasks[first].remaining ||
               (t->remaining==tasks[first].remaining && earlier(i,first,0))) first=i;
        }
        if(!first) break;
        release(first,E_TMOUT);
    }
    for(ID i=1;i<=UI_TASKS;i++)
        if(tasks[i].state==TTS_WAI && tasks[i].remaining!=TMO_FEVR)
            tasks[i].remaining-=(TMO)ticks;
    return E_OK;
}
static void entry(void) { tasks[current].def.task(tasks[current].start); ext_tsk(); }
ER cre_tsk(ID id,const T_CTSK *p) {
    if(!valid_task(id)) return E_ID;
    if(!p || !p->task || p->itskpri<1 || p->itskpri>255 || !p->stksz) return E_PAR;
    if(p->tskatr&~(ATR)TA_ACT) return E_RSATR;
    if(p->stk || p->stksz>UI_STACK_BYTES) return E_NOSPT;
    if(tasks[id].state) return E_OBJ;
    tasks[id].def=*p; tasks[id].priority=p->itskpri; tasks[id].state=TTS_DMT;
    if(p->tskatr&TA_ACT) { prepare(id,p->exinf); dispatch(); }
    return E_OK;
}
ER act_tsk(ID id) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e;
    if(tasks[id].state==TTS_DMT) { prepare(id,tasks[id].def.exinf); dispatch(); }
    else { if(tasks[id].act) return E_QOVR; tasks[id].act=1; }
    return E_OK;
}
ER sta_tsk(ID id,EXINF start) {
    ER e=task_error(id); if(e) return e;
    if(tasks[id].state!=TTS_DMT) return E_OBJ;
    prepare(id,start); dispatch(); return E_OK;
}
void ext_tsk(void) {
    Tcb *t=&tasks[current]; t->state=TTS_DMT; t->wup=0; disabled=0;
    transfer(&t->ctx,&root);
    for(;;) {}
}
ER ref_tsk(ID id,T_RTSK *p) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e; if(!p) return E_PAR;
    Tcb *t=&tasks[id];
    *p=(T_RTSK){t->state,t->priority,t->priority,t->wait,t->object,t->remaining,t->act,t->wup,0};
    return E_OK;
}
ER can_act(ID id) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e;
    ER n=(ER)tasks[id].act; tasks[id].act=0; return n;
}
ER can_wup(ID id) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e;
    if(tasks[id].state==TTS_DMT) return E_OBJ;
    ER n=(ER)tasks[id].wup; tasks[id].wup=0; return n;
}
ER get_pri(ID id,PRI *pri) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e;
    if(!pri) return E_PAR;
    if(tasks[id].state==TTS_DMT) return E_OBJ;
    *pri=tasks[id].priority; return E_OK;
}
ER chg_pri(ID id,PRI pri) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e;
    if(pri<0 || pri>255) return E_PAR;
    Tcb *t=&tasks[id]; if(t->state==TTS_DMT) return E_OBJ;
    t->priority=pri?pri:t->def.itskpri;
    if(t->state!=TTS_WAI ||
       (t->wait==TTW_SEM && (sems[t->object].attr&TA_TPRI)) ||
       (t->wait==TTW_FLG && (flags[t->object].attr&TA_TPRI))) t->order=++sequence;
    dispatch(); return E_OK;
}
ER rot_rdq(PRI pri) {
    if(!pri && current) pri=tasks[current].priority;
    if(pri<1 || pri>255) return E_PAR;
    ID first=0;
    for(ID i=1;i<=UI_TASKS;i++)
        if((tasks[i].state==TTS_RDY || tasks[i].state==TTS_RUN) &&
           tasks[i].priority==pri && earlier(i,first,0)) first=i;
    if(first) tasks[first].order=++sequence;
    dispatch(); return E_OK;
}
ER get_tid(ID *id) { if(!id) return E_PAR; *id=current; return E_OK; }
ER dis_dsp(void) { if(!current) return E_CTX; disabled=1; return E_OK; }
ER ena_dsp(void) { if(!current) return E_CTX; disabled=0; dispatch(); return E_OK; }
ER tslp_tsk(TMO tmo) {
    if(!current || disabled) return E_CTX;
    if(tmo<TMO_FEVR) return E_PAR;
    if(tasks[current].wup) { --tasks[current].wup; return E_OK; }
    return tmo==TMO_POL?E_TMOUT:block(TTW_SLP,0,tmo);
}
ER slp_tsk(void) { return tslp_tsk(TMO_FEVR); }
ER wup_tsk(ID id) {
    if(!id && current) id=current;
    ER e=task_error(id); if(e) return e;
    Tcb *t=&tasks[id];
    if(t->state==TTS_DMT) return E_OBJ;
    if(t->state==TTS_WAI && t->wait==TTW_SLP) { release(id,E_OK); dispatch(); }
    else { if(t->wup==UI_MAX_WUP) return E_QOVR; ++t->wup; }
    return E_OK;
}
ER rel_wai(ID id) {
    ER e=task_error(id); if(e) return e;
    if(tasks[id].state!=TTS_WAI) return E_OBJ;
    release(id,E_RLWAI); dispatch(); return E_OK;
}
ER cre_sem(ID id,const T_CSEM *p) {
    if(!valid_object(id)) return E_ID;
    if(!p || !p->maxsem || p->isemcnt>p->maxsem) return E_PAR;
    if(p->sematr&~(ATR)TA_TPRI) return E_RSATR;
    if(sems[id].exists) return E_OBJ;
    sems[id]=(Sem){1,p->sematr,p->isemcnt,p->maxsem}; return E_OK;
}
ER sig_sem(ID id) {
    ER e=sem_error(id); if(e) return e;
    Sem *s=&sems[id]; ID w=waiter(TTW_SEM,id,s->attr);
    if(w) { release(w,E_OK); dispatch(); }
    else { if(s->count==s->max) return E_QOVR; ++s->count; }
    return E_OK;
}
ER twai_sem(ID id,TMO tmo) {
    if(!current || (disabled && tmo!=TMO_POL)) return E_CTX;
    ER e=sem_error(id); if(e) return e; if(tmo<TMO_FEVR) return E_PAR;
    if(sems[id].count) { --sems[id].count; return E_OK; }
    return tmo==TMO_POL?E_TMOUT:block(TTW_SEM,id,tmo);
}
ER wai_sem(ID id) { return twai_sem(id,TMO_FEVR); }
ER pol_sem(ID id) { return twai_sem(id,TMO_POL); }
ER ref_sem(ID id,T_RSEM *p) {
    ER e=sem_error(id); if(e) return e; if(!p) return E_PAR;
    *p=(T_RSEM){waiter(TTW_SEM,id,sems[id].attr),sems[id].count}; return E_OK;
}
ER cre_flg(ID id,const T_CFLG *p) {
    if(!valid_object(id)) return E_ID;
    if(!p) return E_PAR;
    if(p->flgatr&~(ATR)(TA_TPRI|TA_WMUL|TA_CLR)) return E_RSATR;
    if(flags[id].exists) return E_OBJ;
    flags[id]=(Flag){1,p->flgatr,p->iflgptn}; return E_OK;
}
static int match(FLGPTN value,FLGPTN bits,MODE mode) {
    return mode==TWF_ORW?(value&bits)!=0:(value&bits)==bits;
}
ER set_flg(ID id,FLGPTN bits) {
    ER e=flag_error(id); if(e) return e;
    Flag *f=&flags[id]; f->pattern|=bits;
    for(;;) {
        ID best=0;
        for(ID i=1;i<=UI_TASKS;i++)
            if(tasks[i].state==TTS_WAI && tasks[i].wait==TTW_FLG && tasks[i].object==id &&
               match(f->pattern,tasks[i].pattern,tasks[i].mode) && earlier(i,best,f->attr&TA_TPRI)) best=i;
        if(!best) break;
        tasks[best].observed=f->pattern; release(best,E_OK);
        if(f->attr&TA_CLR) { f->pattern=0; break; }
    }
    dispatch(); return E_OK;
}
ER clr_flg(ID id,FLGPTN mask) {
    ER e=flag_error(id); if(e) return e; flags[id].pattern&=mask; return E_OK;
}
ER twai_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out,TMO tmo) {
    if(!current || (disabled && tmo!=TMO_POL)) return E_CTX;
    ER e=flag_error(id); if(e) return e;
    if(!bits || !out || (mode!=TWF_ANDW && mode!=TWF_ORW) || tmo<TMO_FEVR) return E_PAR;
    Flag *f=&flags[id];
    if(!(f->attr&TA_WMUL) && waiter(TTW_FLG,id,f->attr)) return E_ILUSE;
    if(match(f->pattern,bits,mode)) {
        *out=f->pattern; if(f->attr&TA_CLR) f->pattern=0; return E_OK;
    }
    if(tmo==TMO_POL) return E_TMOUT;
    Tcb *t=&tasks[current]; t->pattern=bits; t->mode=mode;
    e=block(TTW_FLG,id,tmo); if(e==E_OK) *out=t->observed; return e;
}
ER wai_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out) { return twai_flg(id,bits,mode,out,TMO_FEVR); }
ER pol_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out) { return twai_flg(id,bits,mode,out,TMO_POL); }
ER ref_flg(ID id,T_RFLG *p) {
    ER e=flag_error(id); if(e) return e; if(!p) return E_PAR;
    *p=(T_RFLG){waiter(TTW_FLG,id,flags[id].attr),flags[id].pattern}; return E_OK;
}
