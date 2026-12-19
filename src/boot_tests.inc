/* Run from the device task while the console waits for its online flag. */
static int masked_tick(void) {
    unsigned sr = lock_cpu();
    unsigned start = GET_TIM();
    // Wait for the peripheral underflow flag without depending on the ISR.
    unsigned guard = 2000000;
    while (!(R16(0xa4490010) & 0x100) && guard)
        --guard;
    int pending = guard && GET_TIM() == start;
    restore_cpu(sr);
    guard = 2000000;
    while (GET_TIM() == start && guard)
        --guard;
    return pending && guard;
}

static int test_flag, test_mail;
static volatile unsigned progress;

static void receiver(void) {
    unsigned pattern;
    if (WAI_EVF(test_flag, ALL_BITS, 3, NOLIMIT, &pattern) || pattern != 3)
        return;
    progress = 1;
    void *p;
    int length;
    if (REL_MSG(test_mail, NOLIMIT, &length, &p) || length != sizeof(unsigned))
        return;
    // A locate receiver can write through the sender's pointer.
    *(unsigned *)p += 1;
    progress = 2;
    if (WAI_EVF(test_flag, 0, 4, NOLIMIT, &pattern) == 17)
        progress = 3;
}

static int boot_tests(void) {
    if (!masked_tick())
        return 0;
    trace("IRQ MASK OK\n");
    int id;
    unsigned old, word = 41;
    if (CRE_EVF(8, &test_flag) || CRE_MBX(8, sizeof word, 1, LOCATE, &test_mail) ||
        CRE_TSK(8, receiver, 0, 1, &id) || STA_TSK(id))
        return 0;
    if (SET_EVF(test_flag, OR_SET, 1, &old) || old || progress ||
        SET_EVF(test_flag, OR_SET, 2, &old) || old != 1 || progress != 1)
        return 0;
    trace("AND WAIT OK\n");
    if (SND_MSG(test_mail, sizeof word, &word) || word != 42 || progress != 2)
        return 0;
    trace("LOCATE HANDOFF OK\n");
    if (DEL_EVF(test_flag) || progress != 3 || DEL_TSK(id) || DEL_MBX(test_mail))
        return 0;
    trace("FLAG DELETE OK\n");
    return 1;
}
