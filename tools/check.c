#include "kernel.h"
#include <assert.h>
int main(void) {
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
