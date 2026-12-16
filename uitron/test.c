#include "kernel.h"
#include "rom_layout.h"
#ifdef UI_HOST
#include <stdio.h>
#include <stdlib.h>
static void logline(const char *s) { puts(s); }
static void fail(const char *s) { puts(s); exit(1); }
#else
static void logline(const char *s) {
    volatile uint8_t *tx=(void *)0xa441000cu;
    while(*s) *tx=(uint8_t)*s++;
    *tx='\r'; *tx='\n';
}
static void fail(const char *s) { logline(s); for(;;) __asm__ volatile("sleep"); }
void *memset(void *d,int c,size_t n) { unsigned char *p=d; while(n--) *p++=(unsigned char)c; return d; }
void *memcpy(void *d,const void *s,size_t n) { unsigned char *p=d; const unsigned char *q=s; while(n--) *p++=*q++; return d; }
void os_serial_irq(void) { fail("UITRON: unexpected IRQ"); }
void firmware_fault(uint32_t pc,uint32_t sr,uint32_t evt,uint32_t tea) {
    (void)pc;(void)sr;(void)evt;(void)tea; fail("UITRON: FAULT");
}
#endif
#define CHECK(x) do { if(!(x)) fail("UITRON: FAIL " #x); } while(0)
static unsigned trace[32],n;
static void mark(unsigned v) { CHECK(n<32); trace[n++]=v; }
static void expect(unsigned count,const unsigned *p) {
    CHECK(n==count); for(unsigned i=0;i<n;i++) CHECK(trace[i]==p[i]); n=0;
}
static void create(ID id,PRI pri,ATR attr,TASK task,EXINF arg) {
    T_CTSK c={attr,arg,task,pri,UI_STACK_BYTES,0};
    CHECK(cre_tsk(id,&c)==E_OK);
}
static void high(EXINF arg) {
    ID id; CHECK(get_tid(&id)==E_OK && id==1);
    volatile unsigned canary=0x12345678;
    mark((unsigned)arg); CHECK(wai_sem(1)==E_OK); CHECK(canary==0x12345678); mark(3);
    FLGPTN got=0; CHECK(wai_flg(1,3,TWF_ANDW,&got)==E_OK && got==3); mark(5);
}
static void low(EXINF arg) {
    (void)arg; T_RSEM s; T_RFLG f;
    mark(2); CHECK(ref_sem(1,&s)==E_OK && s.wtskid==1 && s.semcnt==0);
    CHECK(dis_dsp()==E_OK); CHECK(sig_sem(1)==E_OK);
    CHECK(slp_tsk()==E_CTX); CHECK(n==2); CHECK(ena_dsp()==E_OK);
    CHECK(n==3); CHECK(ref_flg(1,&f)==E_OK && f.wtskid==1);
    CHECK(set_flg(1,1)==E_OK); mark(4); CHECK(set_flg(1,2)==E_OK);
    CHECK(ref_flg(1,&f)==E_OK && f.flgptn==0); mark(6);
    CHECK(pol_sem(1)==E_TMOUT); CHECK(sig_sem(1)==E_OK);
    CHECK(sig_sem(1)==E_QOVR); CHECK(pol_sem(1)==E_OK);
    CHECK(pol_sem(0)==E_ID); CHECK(pol_sem(8)==E_NOEXS);
    CHECK(pol_flg(1,0,TWF_ORW,&f.flgptn)==E_PAR);
}
static void timed(EXINF arg) {
    (void)arg; FLGPTN got=0x1234;
    mark(1); CHECK(twai_sem(1,3)==E_TMOUT); mark(2);
    CHECK(twai_flg(1,1,TWF_ORW,&got,2)==E_RLWAI && got==0x1234); mark(3);
    CHECK(slp_tsk()==E_OK); mark(4);
    CHECK(tslp_tsk(TMO_POL)==E_TMOUT);
    CHECK(wup_tsk(0)==E_OK); CHECK(tslp_tsk(TMO_POL)==E_OK); mark(5);
}
static void once(EXINF arg) { mark((unsigned)arg); }
static void wait_sem(EXINF arg) { CHECK(wai_sem(1)==E_OK); mark((unsigned)arg); }
static void wait_flag(EXINF arg) {
    FLGPTN got=0; CHECK(wai_flg(1,1,TWF_ORW,&got)==E_OK && got==1); mark((unsigned)arg);
}
static void rotate(EXINF arg) {
    PRI pri=0;
    CHECK(get_pri(0,&pri)==E_OK && pri==2);
    mark((unsigned)arg);
    CHECK(rot_rdq(0)==E_OK);
    mark(3);
    CHECK(chg_pri(0,4)==E_OK);
    CHECK(get_pri(0,&pri)==E_OK && pri==4);
    CHECK(chg_pri(0,0)==E_OK && get_pri(0,&pri)==E_OK && pri==2);
    for(unsigned i=0;i<UI_MAX_WUP;i++) CHECK(wup_tsk(0)==E_OK);
    CHECK(wup_tsk(0)==E_QOVR);
    CHECK(can_wup(0)==UI_MAX_WUP); CHECK(can_wup(0)==0);
}
static void timeout_order(EXINF arg) {
    CHECK(tslp_tsk((TMO)arg)==E_TMOUT); mark((unsigned)arg);
}
static void reject_second_flag_wait(EXINF arg) {
    (void)arg; FLGPTN value=0xdead;
    CHECK(pol_flg(1,1,TWF_ORW,&value)==E_ILUSE && value==0xdead);
    CHECK(wai_flg(1,1,TWF_ORW,&value)==E_ILUSE);
}
static void suspended_wait(EXINF arg) {
    (void)arg; CHECK(twai_sem(1,7)==E_OK); mark(9);
    CHECK(dly_tsk(2)==E_OK); mark(10);
}
static void deletion_wait(EXINF arg) {
    (void)arg; FLGPTN out=0x1234;
    CHECK(wai_flg(1,1,TWF_ORW,&out)==E_DLT && out==0x1234); mark(11);
}
static void layout_suite(void) {
    ui_reset();
    uint32_t h=ui_rom_address(&ui_hios.ready[2]);
    CHECK(ui_hios.ready[2].next==h && ui_hios.ready[2].prev==h);
    CHECK(ui_hios.semattr[32]==0xff && ui_hios.flagattr[32]==0xff);
    CHECK(ui_hios.config.max_task==48 && ui_hios.config.static_task==1 && ui_hios.config.max_priority==16);
    CHECK(ui_hios.config.syscb==ui_rom_address(&ui_hios.sys));
    CHECK(ui_hios.sys.current_tcb==UINT32_MAX && ui_hios.sys.max_priority==0x100);
    T_CTSK bad={TA_NULL,0,once,17,UI_STACK_BYTES,0}; CHECK(cre_tsk(1,&bad)==E_PAR);
    CHECK(rot_rdq(17)==E_PAR);
    T_CSEM s={TA_TFIFO,0,1}; CHECK(cre_sem(1,&s)==E_OK);
    create(48,2,TA_ACT,suspended_wait,0); create(3,2,TA_ACT,once,8);
    uint32_t a=ui_rom_address(&ui_hios.tcb[48]), b=ui_rom_address(&ui_hios.tcb[3]);
    CHECK(ui_hios.ready[2].next==a && ui_hios.ready[2].prev==b);
    CHECK(ui_hios.tcb[48].next==b && ui_hios.tcb[3].prev==a);
    CHECK(ui_hios.priority.bits[0]==0x20000000u);
    CHECK(ui_hios.tcb[48].priority_bits==0x20000000u);
    CHECK(ui_hios.sys.next_tcb==a && ui_hios.sys.max_priority==2);
    CHECK(ui_run()==E_OK); expect(1,(unsigned[]){8});
    CHECK(ui_hios.priority.bits[0]==0);
    CHECK(ui_hios.sys.next_tcb==UINT32_MAX && ui_hios.sys.max_priority==0x100);
    CHECK(ui_hios.tcb[48].status==(UI_ROM_WAIT|UI_ROM_SEM|UI_ROM_TIMER));
    CHECK(ui_hios.tcb[48].wait_object==ui_rom_address(&ui_hios.sem[1]));
    CHECK(ui_hios.sem[1].next==a && ui_hios.sem[1].u.prev==a);
    CHECK(ui_hios.timer.next==ui_rom_address(&ui_hios.tcb[48].timeout_next));
    CHECK(ui_hios.tcb[48].remaining==7);
    CHECK(sus_tsk(48)==E_OK && sus_tsk(48)==E_OK);
    T_RTSK t; CHECK(ref_tsk(48,&t)==E_OK && t.tskstat==TTS_WAS && t.suscnt==2);
    CHECK(sig_sem(1)==E_OK && ui_hios.sem[1].u.count==0);
    CHECK(ref_tsk(48,&t)==E_OK && t.tskstat==TTS_SUS && t.suscnt==2);
    CHECK(ui_hios.tcb[48].status==0x420);
    CHECK(rsm_tsk(48)==E_OK && ui_run()==E_OK && n==0);
    CHECK(frsm_tsk(48)==E_OK && ui_run()==E_OK);
    expect(1,(unsigned[]){9});
    CHECK(ref_tsk(48,&t)==E_OK && t.tskwait==TTW_DLY && t.lefttmo==2);
    CHECK(ui_tick(2)==E_OK && ui_run()==E_OK); expect(1,(unsigned[]){10});
    CHECK(del_tsk(48)==E_OK && ui_hios.tcb[48].status==0);
    T_CTSK c={TA_ACT,12,once,2,UI_STACK_BYTES,0};
    CHECK(acre_tsk(&c)==48 && ui_run()==E_OK); expect(1,(unsigned[]){12});
    CHECK(del_sem(1)==E_OK && ui_hios.semattr[1]==0xff);
    T_CFLG f={TA_CLR,0}; CHECK(cre_flg(1,&f)==E_OK);
    create(4,1,TA_ACT,deletion_wait,0); CHECK(ui_run()==E_OK);
    CHECK(del_flg(1)==E_OK && ui_run()==E_OK); expect(1,(unsigned[]){11});
    CHECK(ui_hios.flagattr[1]==0xff);
    ui_reset();
    create(1,2,TA_ACT,timeout_order,3); create(2,2,TA_ACT,timeout_order,1);
    CHECK(ui_run()==E_OK);
    CHECK(ui_hios.tcb[2].remaining==1 && ui_hios.tcb[1].remaining==2);
    CHECK(ui_hios.tcb[2].timeout_next==ui_rom_address(&ui_hios.tcb[1].timeout_next));
    CHECK(ui_tick(1)==E_OK && ui_run()==E_OK); expect(1,(unsigned[]){1});
    CHECK(ref_tsk(1,&t)==E_OK && t.lefttmo==2);
    CHECK(ui_tick(2)==E_OK && ui_run()==E_OK); expect(1,(unsigned[]){3});
    CHECK(ui_hios.timer.clock_low==3);
    logline("UITRON: PASS live HIOS queues delta timer suspend delete ABI");
    logline("UITRON: PASS binary-derived SYSMT limits and live SYSCB");
}
/* Leave a nontrivial, stable state for QMP memory capture. */
static void snapshot_sem(EXINF arg) {
    (void)arg; (void)twai_sem(1,7); fail("UITRON: FAIL snapshot semaphore resumed");
}
static void snapshot_flg(EXINF arg) {
    (void)arg; FLGPTN value=0; (void)twai_flg(1,1,TWF_ORW,&value,11);
    fail("UITRON: FAIL snapshot flag resumed");
}
static void snapshot_fixture(void) {
    ui_reset();
    T_CSEM s={TA_TPRI,0,3}; T_CFLG f={TA_WMUL,0x10};
    CHECK(cre_sem(1,&s)==E_OK && cre_flg(1,&f)==E_OK);
    create(2,3,TA_ACT,snapshot_sem,0);
    create(3,4,TA_ACT,snapshot_flg,0);
    CHECK(ui_run()==E_OK);
    CHECK(sus_tsk(2)==E_OK && ui_tick(2)==E_OK);
    create(4,2,TA_ACT,once,4); create(5,2,TA_ACT,once,5);
    CHECK(act_tsk(4)==E_OK && act_tsk(4)==E_OK && wup_tsk(4)==E_OK);
    logline("UITRON: SNAPSHOT READY");
}
static void suite(void) {
    const T_CSEM empty={TA_TFIFO,0,1};
    const T_CFLG clear={TA_CLR,0};
    T_RTSK t; T_RFLG f;
    ui_reset();
    CHECK(cre_sem(0,&empty)==E_ID); CHECK(cre_sem(1,&empty)==E_OK);
    CHECK(cre_sem(1,&empty)==E_OBJ); CHECK(cre_flg(1,&clear)==E_OK);
    CHECK(wai_sem(1)==E_CTX); CHECK(act_tsk(6)==E_NOEXS);
    create(2,5,TA_ACT,low,0); create(1,1,TA_ACT,high,1);
    CHECK(ui_run()==E_OK); expect(6,(unsigned[]){1,2,3,4,5,6});
    CHECK(ref_tsk(1,&t)==E_OK && t.tskstat==TTS_DMT);
    logline("UITRON: PASS dispatch semaphore flag context");
    ui_reset(); CHECK(cre_sem(1,&empty)==E_OK); CHECK(cre_flg(1,&clear)==E_OK);
    create(1,1,TA_ACT,timed,0); CHECK(ui_run()==E_OK);
    CHECK(ref_tsk(1,&t)==E_OK && t.tskstat==TTS_WAI && t.lefttmo==3 && t.wobjid==1);
    CHECK(ui_tick(2)==E_OK); CHECK(ui_run()==E_OK && n==1);
    CHECK(ui_tick(1)==E_OK); CHECK(ui_run()==E_OK && n==2);
    CHECK(rel_wai(1)==E_OK); CHECK(ui_run()==E_OK && n==3);
    CHECK(wup_tsk(1)==E_OK); CHECK(ui_run()==E_OK); expect(5,(unsigned[]){1,2,3,4,5});
    CHECK(wup_tsk(1)==E_OBJ);
    logline("UITRON: PASS timeout release sleep wake");
    ui_reset(); create(1,2,TA_NULL,once,1); create(2,2,TA_NULL,once,2);
    CHECK(act_tsk(2)==E_OK); CHECK(act_tsk(1)==E_OK);
    CHECK(act_tsk(2)==E_OK);
    for(unsigned i=1;i<UI_MAX_ACT;i++) CHECK(act_tsk(2)==E_OK);
    CHECK(act_tsk(2)==E_QOVR); CHECK(can_act(2)==UI_MAX_ACT); CHECK(act_tsk(2)==E_OK);
    CHECK(sta_tsk(1,4)==E_OBJ); CHECK(ui_run()==E_OK);
    expect(3,(unsigned[]){2,1,2});
    CHECK(sta_tsk(1,4)==E_OK); CHECK(ui_run()==E_OK); expect(1,(unsigned[]){4});
    logline("UITRON: PASS FIFO activation restart");
    for(unsigned priority=0;priority<2;priority++) {
        ui_reset(); T_CSEM c={priority,0,1}; CHECK(cre_sem(1,&c)==E_OK);
        create(1,5,TA_ACT,wait_sem,1); CHECK(ui_run()==E_OK);
        create(2,1,TA_ACT,wait_sem,2); CHECK(ui_run()==E_OK);
        CHECK(sig_sem(1)==E_OK); CHECK(ui_run()==E_OK);
        CHECK(sig_sem(1)==E_OK); CHECK(ui_run()==E_OK);
        expect(2,priority?(unsigned[]){2,1}:(unsigned[]){1,2});
    }
    ui_reset(); T_CFLG multi={TA_WMUL,0}; CHECK(cre_flg(1,&multi)==E_OK);
    create(1,1,TA_ACT,wait_flag,1); create(2,2,TA_ACT,wait_flag,2);
    CHECK(ui_run()==E_OK); CHECK(set_flg(1,1)==E_OK); CHECK(ui_run()==E_OK);
    expect(2,(unsigned[]){1,2}); CHECK(ref_flg(1,&f)==E_OK && f.flgptn==1);
    CHECK(clr_flg(1,~1u)==E_OK); CHECK(ref_flg(1,&f)==E_OK && f.flgptn==0);
    logline("UITRON: PASS waiter ordering multi flag");
    ui_reset(); create(1,2,TA_ACT,rotate,1); create(2,2,TA_ACT,once,2);
    CHECK(act_tsk(2)==E_OK && can_act(2)==1 && can_act(2)==0);
    CHECK(ui_run()==E_OK); expect(3,(unsigned[]){1,2,3});
    CHECK(chg_pri(1,1)==E_OBJ && get_pri(1,&t.tskpri)==E_OBJ);
    ui_reset(); create(1,2,TA_ACT,timeout_order,3); create(2,2,TA_ACT,timeout_order,1);
    CHECK(ui_run()==E_OK && ui_tick(3)==E_OK && ui_run()==E_OK);
    expect(2,(unsigned[]){1,3});
    ui_reset(); CHECK(cre_flg(1,&clear)==E_OK);
    create(1,1,TA_ACT,wait_flag,1); create(2,2,TA_ACT,reject_second_flag_wait,0);
    CHECK(ui_run()==E_OK && set_flg(1,1)==E_OK && ui_run()==E_OK);
    expect(1,(unsigned[]){1});
    CHECK(ref_tsk(1,&t)==E_OK && t.suscnt==0);
    logline("UITRON: PASS priority rotation queue cancellation deadline order");
    layout_suite();
    logline("UITRON: PASS ABI layout assertions");
    snapshot_fixture();
    logline("UITRON: ALL PASS");
}
#ifdef UI_HOST
int main(void) { suite(); return 0; }
#else
void firmware_main(void) {
    logline("UITRON: BOOT SH4BE");
    suite();
    for(;;) __asm__ volatile("sleep");
}
#endif
