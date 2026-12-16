// ExQlem SPU core ABI. This host test exercises the DSP interrupt controller,
// separately from the ClassPad SH INTEVT tests. Based on ExQlem's FSI fixture.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct SpuCore Core;
extern Core *spu_new(void);
extern void spu_free(Core *);
extern int spu_program(Core *, const uint32_t *, unsigned);
extern void spu_start_pc(Core *, unsigned);
extern void spu_setcell(Core *, unsigned, unsigned);
extern void spu_set(Core *, unsigned, unsigned, unsigned);
extern unsigned spu_get(Core *, unsigned, unsigned);
extern unsigned spu_run(Core *, unsigned);
extern int spu_fsi_config(Core *, unsigned, unsigned, unsigned);
extern int spu_fsi_frame_words(Core *, unsigned, unsigned);
extern int spu_fsi_clock(Core *, unsigned, unsigned, unsigned);
extern int spu_fsi_register_irq(Core *, unsigned, unsigned, unsigned);
extern int spu_fsi_enable(Core *, unsigned, int);
extern uint64_t spu_irq_entries(Core *);
extern uint64_t spu_fsi_stat(Core *, unsigned, unsigned);

#define REQUIRE(c)                                                                             \
    do {                                                                                       \
        if (!(c)) {                                                                            \
            fprintf(stderr, "FSI check failed: %s\n", #c);                                     \
            exit(1);                                                                           \
        }                                                                                      \
    } while (0)

enum { IO = 2, STATUS = 0x80, ENABLE = 0x81, MASK = 0x82 };

static void exercise(unsigned first) {
    Core *d = spu_new();
    REQUIRE(d);
    // Four writes fill two stereo frames. Vector 1 points to an ISR that
    // clears INT_ST, increments X[32] and returns from interrupt.
    uint32_t code[24];
    for (int i = 0; i < 24; i++) {
        code[i] = 0x7f4e7e9c;
    }
    code[1] = 0x3b200010;
    for (int i = 8; i < 12; i++) {
        code[i] = (i & 1) ? 0x37220009 : 0x37110009;
    }
    code[12] = 0x3c40000c;
    code[16] = 0x37000080;
    code[17] = 0x34010020;
    code[18] = 0x3cd80400;
    REQUIRE(spu_program(d, code, 24) == 0);
    spu_start_pc(d, 8);
    spu_setcell(d, 50, 0x804);
    REQUIRE(spu_fsi_config(d, 0, 4, 0) == 0);
    REQUIRE(spu_fsi_frame_words(d, 0, 2) == 0);
    REQUIRE(spu_fsi_clock(d, 0, 1000, 10) == 0);
    REQUIRE(spu_fsi_register_irq(d, 0, 1, 1) == 0);
    spu_run(d, 32);
    REQUIRE(spu_fsi_stat(d, 0, 0) == 4);
    REQUIRE(spu_fsi_enable(d, 0, 1) == 0);
    spu_run(d, 100);
    REQUIRE(spu_get(d, IO, STATUS) == 1 && spu_irq_entries(d) == 0);
    spu_set(d, IO, first, 1);
    spu_run(d, 2);
    REQUIRE(spu_irq_entries(d) == 0 && spu_get(d, IO, STATUS) == 1);
    spu_set(d, IO, first == MASK ? ENABLE : MASK, 1);
    spu_run(d, 20);
    REQUIRE(spu_irq_entries(d) == 1 && spu_get(d, 0, 32) == 1);
    REQUIRE(spu_get(d, IO, STATUS) == 0 && spu_get(d, IO, 0xff4c) == 0);
    spu_run(d, 20);
    REQUIRE(spu_irq_entries(d) == 1);
    spu_free(d);
}

int main(void) {
    exercise(MASK);
    exercise(ENABLE);
    puts("PASS FSI-A DSP: FIFO threshold, both mask orders, ISR acknowledgement, no retrigger");
    return 0;
}
