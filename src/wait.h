#pragma once
/* One waiting receiver per object. A signalled slot stays reserved until
 * resumed. */
int block(int *slot, int limit);
void signal_slot(int *slot, int reason);
unsigned monotonic_ms(void);
