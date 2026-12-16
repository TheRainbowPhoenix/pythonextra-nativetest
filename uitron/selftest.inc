static volatile unsigned cycles;

enum { IRQ_NONE, IRQ_SEM, IRQ_WAKE, IRQ_RELEASE };

static volatile unsigned requested;

void cyclic(void) {
    cycles++;
    iset_flg(1, 1);
}

void device_irq(unsigned event) {
    (void)event;
    panic();
}

static Message key = {.priority = 1};

static volatile int timed_result;

static void wait_short(void) {
    CHECK(tslp_tsk(100 * TICK_UNITS) == E_RLWAI);
}

static void wait_long(void) {
    timed_result = tslp_tsk(200 * TICK_UNITS);
}

static volatile unsigned alarm_order;

static void record_alarm(unsigned n) {
    CHECK(sns_ctx() && syscb.irq_count == 1);
    alarm_order = alarm_order * 10 + n;
}

static void check_timer(void) {
    Timer7002 clock = {.clock_low = UINT32_MAX - 499, .clock_high = 0x7ffe};
    advance_clock(&clock, 500);
    CHECK(clock.clock_low == 0 && clock.clock_high == 0x7fff);
    clock.clock_low = UINT32_MAX;
    advance_clock(&clock, 500);
    CHECK(clock.clock_low == 499 && clock.clock_high == 0);
    CHECK(sta_alm(1, 1) == E_NOEXS);
    for (int i = 1; i <= 4; i++) {
        CHECK(cre_alm(i, record_alarm, i) == 0);
    }
    CHECK(cre_alm(1, record_alarm, 1) == E_OBJ && sta_alm(5, 0) == E_ID);
    CHECK(sta_alm(1, 30000) == 0 && sta_alm(2, 10000) == 0 && sta_alm(3, 20000) == 0);
    CHECK(stp_alm(2) == 0 && sta_alm(1, 5000) == 0 && sta_alm(4, 0) == 0);
    CHECK(dly_tsk(35000) == 0);
    CHECK(alarm_order == 413 && TIMCB.alarms.next == &TIMCB.alarms &&
          TIMCB.alarms.prev == &TIMCB.alarms);
    CHECK((TIMCB.status & 7) == 7 && syscb.irq_count == 0);
}

static void check_hios(void) {
    CHECK(syscb.max_priority == 3 && syscb.current_tcb == syscb.next_tcb &&
          !syscb.dispatch_request);
    CHECK(sysmt.timer == (uintptr_t)tasks + 32 && sysmt.tick_numerator == 500);
    CHECK(act_tsk(48) == E_NOEXS && twai_sem(32, 0) == E_NOEXS);
    CHECK(sysmt.tcb == (uintptr_t)tasks && syscb.current_tcb == (uintptr_t)&tasks[1]);
    for (int i = 0; i < 15; i++) {
        CHECK(act_tsk(2) == 0 && wup_tsk(1) == 0 && sus_tsk(2) == 0);
    }
    CHECK(act_tsk(2) == E_QOVR && wup_tsk(1) == E_QOVR && sus_tsk(2) == E_QOVR);
    CHECK(can_act(2) == 15 && rsm_tsk(2) == 0 && tasks[2].state == (UI_ROM_SUSPEND | 0xe0));
    CHECK(frsm_tsk(2) == 0 && rsm_tsk(2) == E_OBJ);
    for (int i = 0; i < 15; i++) {
        CHECK(tslp_tsk(0) == 0);
    }
}

static void check_delta(void) {
    CHECK(cre_tsk(9, 1, wait_short) == 0 && cre_tsk(10, 1, wait_long) == 0);
    unsigned start = ticks;
    CHECK(dis_dsp() == 0 && act_tsk(10) == 0);
    CHECK(syscb.next_tcb == (uintptr_t)&tasks[10] && syscb.max_priority == 1 &&
          syscb.dispatch_request == 2);
    CHECK(ena_dsp() == 0 && act_tsk(9) == 0);
    CHECK(TIMCB.timeouts.next == &tasks[9].timeout &&
          tasks[9].timeout.next == &tasks[10].timeout);
    CHECK(sus_tsk(10) == 0 && rel_wai(9) == 0);
    CHECK(tasks[10].left > 100 && TIMCB.timeouts.next == &tasks[10].timeout);
    CHECK(dly_tsk(205 * TICK_UNITS) == 0 && ticks - start >= 205);
    CHECK(tasks[10].state == (UI_ROM_SUSPEND | 16) && timed_result == 0);
    CHECK(rsm_tsk(10) == 0 && timed_result == E_TMOUT);
}

static volatile unsigned handoff_stage;
static void wait_on_objects(void) {
    uint32_t data;
    void *p;
    char msg[8];
    CHECK(trcv_dtq(2, &data, TMO_FEVR) == E_OK && data == 0x12345678);
    handoff_stage = 1;
    CHECK(loc_mtx(1) == E_OK && mutexes[1].owner == 11);
    handoff_stage = 2;
    CHECK(unl_mtx(1) == E_OK);
    CHECK(tget_mpl(1, 240, &p, TMO_FEVR) == E_OK);
    handoff_stage = 3;
    CHECK(rel_mpl(1, p) == E_OK);
    CHECK(trcv_mbf(2, msg, TMO_FEVR) == 3 && msg[0] == 's' && msg[2] == '4');
    handoff_stage = 4;
    CHECK(trcv_dtq(2, &data, 2 * TICK_UNITS) == E_TMOUT);
    handoff_stage = 5;
    CHECK(loc_mtx(1) == E_OK);
    /* Returning with a mutex must release ownership. */
}
static volatile unsigned flag_handoff, overrun_fired;
static void wait_task_flag(void) {
    unsigned bits;
    CHECK(vwai_tfl(2, &bits) == E_OK && bits == 6);
    CHECK(vpol_tfl(2, &bits) == E_TMOUT);
    flag_handoff = 1;
}
static void on_overrun(int id, unsigned exinf) {
    CHECK(sns_ctx() && id == 1 && exinf == 0);
    ++overrun_fired;
}
static volatile unsigned tex_seen, tex_calls;
static void handle_tex(unsigned pattern, unsigned exinf) {
    int id;
    CHECK(!sns_ctx() && sns_tex() && get_tid(&id) == 0 && id == 1 && exinf == 0);
    CHECK(task_exceptions[1].action && task_exceptions[1].frame);
    tex_seen |= pattern;
    ++tex_calls;
    CHECK(dly_tsk(TICK_UNITS) == E_OK); /* preserve interrupted service frame */
    if (pattern == 3) CHECK(ras_tex(0, 4) == E_OK);
}
static void check_tex(void) {
    unsigned status, pending;
    CHECK(sns_tex() && ena_tex() == E_OBJ);
    CHECK(def_tex(0, 0, handle_tex) == E_OK && sns_tex());
    CHECK(ras_tex(0, 1) == E_OK && ras_tex(0, 2) == E_OK && !tex_seen);
    CHECK(ref_tex(0, &status, &pending) == E_OK && status == TTEX_DIS && pending == 3);
    CHECK(ena_tex() == E_OK && !sns_tex() && tex_seen == 7 && tex_calls == 2);
    CHECK(!task_exceptions[1].action && !task_exceptions[1].frame);
    CHECK(dis_tex() == E_OK && sns_tex() && ras_tex(0, 8) == E_OK && tex_seen == 7);
    CHECK(ena_tex() == E_OK && tex_seen == 15 && tex_calls == 3);
    CHECK(def_tex(0, 0, NULL) == E_OK && sns_tex());
}
static void check_extensions(void) {
    unsigned bits;
    OverrunCB o;
    CHECK(sysmt.init_sp == sysmt.init_blocks && sysmt.init_sp == (uintptr_t)boot_init_words);
    CHECK(boot_init_words[0] == BOOT_INI && boot_init_words[1] == BOOT_ENI &&
          boot_init_words[3] - boot_init_words[2] == 2048);
    CHECK(boot_debug_ready == KERNEL_READY && boot_trace_base == 0);
    CHECK(sysmt.task_flags == (uintptr_t)task_flags && sysmt.vector_table == (uintptr_t)&vector_cb);
    CHECK(vset_tfl(0, 7) == E_OK && vclr_tfl(0, 6) == E_OK);
    CHECK(vpol_tfl(2, &bits) == E_OK && bits == 6 && !task_flags[1]);
    CHECK(vpol_tfl(2, &bits) == E_TMOUT);
    CHECK(cre_tsk(12, 1, wait_task_flag) == E_OK && act_tsk(12) == E_OK);
    CHECK(tasks[12].state & UI_ROM_TFL);
    CHECK(vset_tfl(12, 4) == E_OK && !flag_handoff);
    CHECK(vset_tfl(12, 2) == E_OK && flag_handoff);
    CHECK(vset_tfl(12, 1) == E_OBJ);
    CHECK(vtwai_tfl(1, &bits, 2*TICK_UNITS) == E_TMOUT);
    CHECK(sta_ovr(0, 1000) == E_OBJ && def_ovr(on_overrun) == E_OK);
    CHECK(sta_ovr(0, 3*TICK_UNITS) == E_OK);
    while (!overrun_fired) __asm__ volatile("nop");
    CHECK(ref_ovr(0, &o) == E_OK && !o.status && !o.remaining);
    CHECK(sta_ovr(0, 1000) == E_OK && stp_ovr(0) == E_OK);
    CHECK(def_ovr(NULL) == E_OK && sta_ovr(0, 1000) == E_OBJ);
}
static void check_handoff(void) {
    void *p;
    CHECK(cre_mbf(2, 0, 8, 0) == E_OK);
    CHECK(loc_mtx(1) == E_OK && pget_mpl(1, 240, &p) == E_OK);
    CHECK(cre_tsk(11, 1, wait_on_objects) == E_OK && act_tsk(11) == E_OK);
    CHECK(tasks[11].state & UI_ROM_RDTQ);
    CHECK(psnd_dtq(2, 0x12345678) == E_OK && handoff_stage == 1);
    CHECK(tasks[11].state & UI_ROM_MTX);
    CHECK(unl_mtx(1) == E_OK && handoff_stage == 2);
    CHECK(tasks[11].state & UI_ROM_MPL);
    CHECK(rel_mpl(1, p) == E_OK && handoff_stage == 3);
    CHECK(tasks[11].state & UI_ROM_RMBF);
    CHECK(psnd_mbf(2, "sh4", 3) == E_OK); /* exact length, final byte checked below */
    CHECK(handoff_stage == 4);
    CHECK(dly_tsk(5 * TICK_UNITS) == E_OK && handoff_stage == 5);
    CHECK(tasks[11].state == UI_ROM_DORMANT && !mutexes[1].owner);
}
static void run_manager(void) {
    unsigned now_bits;
    trace("1 init\n");

    trace("2-6 active, cyclic started\n");
    static Message low = {.priority = 8}, high = {.priority = 1}, *out;
    CHECK(snd_mbx(3, &low) == 0 && snd_mbx(3, &high) == 0);
    CHECK(trcv_mbx(3, &out, 0) == 0 && out == &high);
    CHECK(trcv_mbx(3, &out, 0) == 0 && out == &low);
    CHECK(twai_sem(6, 0) == E_NOEXS);
    void *a, *b, *c;
    CHECK(tget_mpf(2, &a, 0) == 0 && tget_mpf(2, &b, 0) == 0 && a != b);
    CHECK(tget_mpf(2, &c, 0) == E_TMOUT);
    CHECK(rel_mpf(2, a) == 0 && tget_mpf(2, &c, 0) == 0 && c == a);
    CHECK(rel_mpf(2, b) == 0 && rel_mpf(2, c) == 0);
    CHECK(rel_mpf(2, c) == E_PAR && fixed_pools[2].free_count == 2);
    CHECK(sysmt.mailbox == (uintptr_t)mailboxes && sysmt.fixed_pool == (uintptr_t)fixed_pools);
    uint32_t word;
    CHECK(cre_dtq(1, 0, 2) == 0 && cre_dtq(2, 0, 0) == 0);
    CHECK(psnd_dtq(1, 11) == 0 && psnd_dtq(1, 22) == 0);
    CHECK(psnd_dtq(1, 33) == E_TMOUT && prcv_dtq(1, &word) == 0 && word == 11);
    CHECK(psnd_dtq(1, 33) == 0 && prcv_dtq(1, &word) == 0 && word == 22);
    CHECK(prcv_dtq(1, &word) == 0 && word == 33 && prcv_dtq(1, &word) == E_TMOUT);
    CHECK(psnd_dtq(2, 9) == E_TMOUT);
    CHECK(cre_mtx(1, 0) == 0 && ploc_mtx(1) == 0 && mutexes[1].owner == 1);
    CHECK(ploc_mtx(1) == E_OBJ && unl_mtx(1) == 0 && !mutexes[1].owner);
    CHECK(unl_mtx(1) == E_OBJ);
    CHECK(cre_mpl(1, 0, 256) == 0);
    void *p, *q;
    CHECK(pget_mpl(1, 48, &p) == 0 && pget_mpl(1, 48, &q) == 0 && p != q);
    CHECK(pget_mpl(1, 240, &a) == E_TMOUT);
    CHECK(rel_mpl(1, p) == 0 && rel_mpl(1, p) == E_PAR && rel_mpl(1, q) == 0);
    CHECK(pget_mpl(1, 240, &a) == 0 && a == p && rel_mpl(1, a) == 0);
    CHECK(cre_mbf(1, 0, 8, 16) == 0);
    char msg[8] = {0};
    CHECK(psnd_mbf(1, "abc", 3) == 0 && psnd_mbf(1, "defg", 4) == 0);
    CHECK(psnd_mbf(1, "h", 1) == E_TMOUT);
    CHECK(prcv_mbf(1, msg) == 3 && msg[0] == 'a' && msg[2] == 'c');
    CHECK(psnd_mbf(1, "h", 1) == 0 && prcv_mbf(1, msg) == 4 && msg[3] == 'g');
    CHECK(prcv_mbf(1, msg) == 1 && msg[0] == 'h' && prcv_mbf(1, msg) == E_TMOUT);
    CHECK(cre_mbx(16, 0, 0) == E_OK);
    CHECK(snd_mbx(16, &low) == E_OK && snd_mbx(16, &high) == E_OK);
    CHECK(snd_mbx(16, &low) == E_OBJ);
    CHECK(trcv_mbx(16, &out, 0) == E_OK && out == &low && !out->next);
    CHECK(del_mbx(16) == E_OK && !high.next && trcv_mbx(16, &out, 0) == E_NOEXS);
    CHECK(cre_mpf(16, 0, 2, 32) == E_OK && tget_mpf(16, &a, 0) == E_OK);
    CHECK(rel_mpf(16, a) == E_OK && del_mpf(16) == E_OK);
    CHECK(cre_mpf(16, 0, 2, 32) == E_OK && tget_mpf(16, &b, 0) == E_OK && b == a);
    CHECK(rel_mpf(16, b) == E_OK && del_mpf(16) == E_OK);
    check_hios();
    CHECK(act_tsk(2) == 0 && can_act(2) == 1);
    CHECK(dis_dsp() == 0 && tslp_tsk(1) == E_CTX && ena_dsp() == 0);
    CHECK(tslp_tsk(0) == E_TMOUT && tslp_tsk(-2) == E_PAR);
    CHECK(twai_sem(2, 0) == 0 && twai_sem(2, 0) == E_TMOUT);
    CHECK(tslp_tsk(-1) == 0);
    trace("1 resumed\n");
    CHECK(sig_sem(2) == 0);
    CHECK(tslp_tsk(-1) == 0);
    CHECK(twai_flg(1, 1, 1, &now_bits, -1) == 0);
    CHECK(cycles && (tasks[2].state & UI_ROM_WAIT));
    CHECK(iwup_tsk(1) == E_CTX && isig_sem(2) == E_CTX && irel_wai(1) == E_CTX);
    CHECK(rel_wai(1) == E_OBJ);
    CHECK(twai_sem(2, 0) == 0);
    requested = IRQ_SEM;
    CHECK(twai_sem(2, 100 * TICK_UNITS) == 0);
    requested = IRQ_WAKE;
    CHECK(tslp_tsk(100 * TICK_UNITS) == 0);
    requested = IRQ_RELEASE;
    CHECK(twai_sem(2, 100 * TICK_UNITS) == E_RLWAI);
    CHECK(sig_sem(2) == 0 && twai_sem(2, 0) == 0);
    trace("ISR semaphore, wake and forced release OK\n");
    check_delta();
    check_timer();
    check_handoff();
    check_extensions();
    check_tex();
    trace("PASS 7002\n");
    for (;;) {
        CHECK(tslp_tsk(-1) == 0);
    }
}

static void ini_tsk_02(void) {
    trace("2 mailbox\n");
    Message *m;
    for (;;) {
        CHECK(trcv_mbx(2, &m, -1) == 0 && m == &key);
        CHECK(set_flg(1, 3) == 0);
    }
}

static void ini_tsk_03(void) {
    trace("3 rotate\n");
    CHECK(rot_rdq(0) == 0);
    trace("3 send\n");
    CHECK(snd_mbx(2, &key) == 0);
    for (;;) {
        CHECK(tslp_tsk(-1) == 0);
    }
}

static void ini_tsk_04(void) {
    trace("4 flag\n");
    unsigned bits;
    CHECK(twai_flg(1, 3, 0, &bits, -1) == 0 && bits == 3);
    CHECK(twai_flg(1, 3, 1, &bits, 0) == E_TMOUT);
    CHECK(set_flg(5, 3) == 0 && clr_flg(5, 2) == 0 && twai_flg(5, 3, 1, &bits, 0) == 0 &&
          bits == 2);
    CHECK(wup_tsk(1) == 0);
    for (;;) {
        CHECK(tslp_tsk(-1) == 0);
    }
}

static void ini_tsk_05(void) {
    trace("5 semaphore\n");
    CHECK(twai_sem(2, -1) == 0);
    trace("5 resumed\n");
    CHECK(sig_sem(2) == 0 && sig_sem(2) == E_QOVR);
    for (;;) {
        CHECK(tslp_tsk(-1) == 0);
    }
}

static void ini_tsk_06(void) {
    trace("6 timer\n");
    unsigned now = ticks;
    CHECK(tslp_tsk(3 * TICK_UNITS) == E_TMOUT && ticks - now >= 3);
    CHECK(dly_tsk(8 * TICK_UNITS) == 0);
    CHECK(wup_tsk(1) == 0);
    for (;;) {
        CHECK(tslp_tsk(-1) == 0);
    }
}

void timer_tick(void) {
    if (!requested || !(tasks[1].state & UI_ROM_WAIT)) {
        return;
    }
    CHECK(sns_ctx() && sig_sem(2) == E_CTX && wup_tsk(1) == E_CTX && rel_wai(1) == E_CTX);
    switch (requested) {
    case IRQ_SEM:
        CHECK(isig_sem(2) == 0);
        break;
    case IRQ_WAKE:
        CHECK(iwup_tsk(1) == 0);
        break;
    case IRQ_RELEASE:
        CHECK(irel_wai(1) == 0);
        break;
    }
    requested = IRQ_NONE;
}
