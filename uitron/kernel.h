#ifndef PE_UITRON_KERNEL_H
#define PE_UITRON_KERNEL_H
#include <stdint.h>
#include <stddef.h>

typedef int32_t ER, TMO;
typedef int16_t ID, PRI;
typedef uint32_t ATR, FLGPTN, MODE;
typedef intptr_t EXINF;
typedef void (*TASK)(EXINF);
enum { E_OK=0, E_NOSPT=-9, E_RSATR=-11, E_PAR=-17, E_ID=-18,
       E_CTX=-25, E_ILUSE=-28, E_NOMEM=-33, E_NOID=-34, E_OBJ=-41, E_NOEXS=-42,
       E_QOVR=-43, E_RLWAI=-49, E_TMOUT=-50, E_DLT=-51 };
enum { TA_NULL=0, TA_ACT=2, TA_TFIFO=0, TA_TPRI=1,
       TA_WSGL=0, TA_WMUL=2, TA_CLR=4, TWF_ANDW=0, TWF_ORW=1 };
enum { TMO_POL=0, TMO_FEVR=-1 };
enum { TTS_RUN=1, TTS_RDY=2, TTS_WAI=4, TTS_SUS=8, TTS_WAS=12, TTS_DMT=16 };
enum { TTW_SLP=1, TTW_DLY=2, TTW_SEM=4, TTW_FLG=8 };
enum { UI_TASKS=48, UI_STATIC_TASKS=1, UI_MAX_PRIORITY=16, UI_OBJECTS=32,
       UI_STACK_SLOTS=6, UI_STACK_BYTES=8192,
       UI_MAX_WUP=15, UI_MAX_ACT=15, UI_MAX_SUS=15 };
typedef struct { ATR tskatr; EXINF exinf; TASK task; PRI itskpri; size_t stksz; void *stk; } T_CTSK;
typedef struct { ATR sematr; uint32_t isemcnt,maxsem; } T_CSEM;
typedef struct { ATR flgatr; FLGPTN iflgptn; } T_CFLG;
typedef struct { uint32_t tskstat; PRI tskpri,tskbpri; uint32_t tskwait; ID wobjid; TMO lefttmo; uint32_t actcnt,wupcnt,suscnt,tskmode,tflptn; } T_RTSK;
typedef struct { ID wtskid; uint32_t semcnt; } T_RSEM;
typedef struct { ID wtskid; FLGPTN flgptn; } T_RFLG;

/* Boot/test harness: configure objects, dispatch until no task is ready,
 * then deliver ticks from the harness. No interrupt-driven clock yet. */
void ui_reset(void);
ER ui_run(void);
ER ui_tick(uint32_t ticks);
ER cre_tsk(ID id,const T_CTSK *p);
ER acre_tsk(const T_CTSK *p);
ER del_tsk(ID id);
ER ter_tsk(ID id);
ER sus_tsk(ID id);
ER rsm_tsk(ID id);
ER frsm_tsk(ID id);
ER act_tsk(ID id);
ER sta_tsk(ID id,EXINF start);
void ext_tsk(void) __attribute__((noreturn));
ER ref_tsk(ID id,T_RTSK *p);
ER can_act(ID id);
ER can_wup(ID id);
ER chg_pri(ID id,PRI pri);
ER get_pri(ID id,PRI *pri);
ER rot_rdq(PRI pri);
ER get_tid(ID *id);
ER dis_dsp(void);
ER ena_dsp(void);
ER tslp_tsk(TMO tmo);
ER slp_tsk(void);
ER dly_tsk(uint32_t delay);
ER wup_tsk(ID id);
ER rel_wai(ID id);
ER cre_sem(ID id,const T_CSEM *p);
ER del_sem(ID id);
ER sig_sem(ID id);
ER twai_sem(ID id,TMO tmo);
ER wai_sem(ID id);
ER pol_sem(ID id);
ER ref_sem(ID id,T_RSEM *p);
ER cre_flg(ID id,const T_CFLG *p);
ER del_flg(ID id);
ER set_flg(ID id,FLGPTN bits);
ER clr_flg(ID id,FLGPTN mask);
ER twai_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out,TMO tmo);
ER wai_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out);
ER pol_flg(ID id,FLGPTN bits,MODE mode,FLGPTN *out);
ER ref_flg(ID id,T_RFLG *p);
_Static_assert(sizeof(ID)==2 && sizeof(PRI)==2,"HIOS short ID and priority");
_Static_assert(sizeof(T_RTSK)==40 && offsetof(T_RTSK,tskpri)==4 &&
               offsetof(T_RTSK,tskbpri)==6 && offsetof(T_RTSK,wobjid)==12 &&
               offsetof(T_RTSK,lefttmo)==16 && offsetof(T_RTSK,suscnt)==28 &&
               offsetof(T_RTSK,tflptn)==36,"HIOS task reference packet");
_Static_assert(sizeof(T_RSEM)==8 && offsetof(T_RSEM,semcnt)==4,"HIOS semaphore reference");
_Static_assert(sizeof(T_RFLG)==8 && offsetof(T_RFLG,flgptn)==4,"HIOS flag reference");
#if UINTPTR_MAX == UINT32_MAX
_Static_assert(sizeof(T_CTSK)==24,"task creation packet");
#endif
#endif
