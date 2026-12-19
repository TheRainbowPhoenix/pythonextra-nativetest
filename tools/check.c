#include "kernel.h"
#include <assert.h>

int block(int *slot, int limit) {
    assert(!limit);
    return TIMEOUT;
}

void signal_slot(int *slot, int reason) {
    assert(!*slot);
}

int main(void) {
    int mid, blocks[3], big, total;
    void *mem[3];
    assert(!CRE_MPL(1, 1024, 0, 256, &mid));
    for (int i = 0; i < 3; i++)
        assert(!ALC_MEM(4, mid, 0, blocks + i, mem + i));
    assert(!FRE_MEM(blocks[1], mem[1]));
    assert(FRE_MEM(blocks[1], mem[1]) == 4);
    assert(!REF_MRA(mid, &big, &total) && big == 256 && total == 512);
    assert(ALC_MEM(257, mid, 0, blocks + 1, mem + 1) == 2);
    assert(!DEL_MPL(mid));
    assert(GET_MBS(blocks[0], mem[0], &big) == 4);
    int f;
    unsigned prev;
    assert(!CRE_EVF(9, &f));
    assert(!SET_EVF(f, OR_SET, 5, &prev) && !prev);
    assert(WAI_EVF(f, KEEP | ALL_BITS, 7, 0, &prev) == TIMEOUT && prev == 5);
    assert(!WAI_EVF(f, 0, 1, 0, &prev) && prev == 5);
    assert(!SET_EVF(f, OR_SET, 0, &prev) && !prev);
    assert(!DEL_EVF(f));
    int b, id, n, m;
    char a = 'a', d;
    void *p;
    assert(!CRE_MBX(7, 1, 2, LOCATE, &b));
    assert(CRE_MBX(7, 1, 2, MOVE, &id) == DUPLICATE);
    assert(!GET_BID(7, &id) && id == b);
    assert(!SND_MSG(b, 1, &a) && DEL_MBX(b) == BUSY_BOX);
    assert(REM_MSG(b, 1, &d, 0, &n) == WRONG_MODE);
    assert(!REL_MSG(b, 0, &n, &p) && p == &a && n == 1);
    assert(!DEL_MBX(b) && GET_BID(7, &id) == ABSENT);
    assert(!CRE_MBX(1, 1, 2, MOVE, &b));
    for (int i = 0; i < 100; i++) {
        a = 'a';
        assert(!SND_MSG(b, 1, &a));
        a = 'b';
        assert(!SND_MSG(b, 1, &a));
        assert(SND_MSG(b, 1, &a) == FULL);
        assert(!REF_MBX(b, &n, &m) && n == 2 && m == MOVE);
        assert(REM_MSG(b, 0, &d, 0, &n) == SHORT);
        assert(!REM_MSG(b, 1, &d, 0, &n) && d == 'a');
        assert(!REM_MSG(b, 1, &d, 0, &n) && d == 'b');
        assert(REM_MSG(b, 1, &d, 0, &n) == TIMEOUT);
    }
}
