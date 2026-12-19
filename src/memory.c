#include "kernel.h"
#include "lock.h"

/* Ohkubo system pools. A head holds its span, continuation units hold -1. */
enum { UNIT = 256, UNITS = 4, POOLS = 2 };

typedef struct {
    int name, units, span[UNITS];
    unsigned char data[UNITS][UNIT] __attribute__((aligned(8)));
} Pool;

static Pool pools[POOLS];

static Pool *pool(int id) {
    return id > 0 && id <= POOLS && pools[id - 1].name ? pools + id - 1 : 0;
}

int GET_MID(int name, int *id) {
    LOCK;
    if (!id)
        return 9;
    for (int i = 0; i < POOLS; i++)
        if (name > 0 && pools[i].name == name) {
            *id = i + 1;
            return 0;
        }
    return 23;
}

int CRE_MPL(int name, int bytes, int attr, int unit, int *id) {
    LOCK;
    int old;
    if (!id)
        return 9;
    if (name <= 0)
        return 23;
    if (!GET_MID(name, &old))
        return 22;
    if (attr)
        return 12;
    if (unit != UNIT)
        return 5;
    if (bytes < UNIT || bytes > UNITS * UNIT || bytes % UNIT)
        return 1;
    for (int i = 0; i < POOLS; i++)
        if (!pools[i].name) {
            Pool *p = pools + i;
            p->name = name;
            p->units = bytes / UNIT;
            for (int j = 0; j < UNITS; j++)
                p->span[j] = 0;
            *id = i + 1;
            return 0;
        }
    return 2;
}

int DEL_MPL(int id) {
    LOCK;
    Pool *p = pool(id);
    if (!p)
        return 3;
    p->name = 0;
    return 0;
}

int REF_MRA(int id, int *largest, int *total) {
    LOCK;
    Pool *p = pool(id);
    if (!p)
        return 3;
    if (!largest || !total)
        return 9;
    int run = 0;
    *largest = *total = 0;
    for (int i = 0; i < p->units; i++) {
        if (p->span[i])
            run = 0;
        else {
            run += UNIT;
            *total += UNIT;
            if (run > *largest)
                *largest = run;
        }
    }
    return 0;
}

int ALC_MEM(int bytes, int id, int limit, int *block, void **ptr) {
    LOCK;
    (void)limit;
    Pool *p = pool(id);
    if (!p)
        return 3;
    if (!block || !ptr)
        return 9;
    if (bytes < 1 || bytes > UNITS * UNIT)
        return 1;
    int need = (bytes + UNIT - 1) / UNIT, run = 0;
    for (int i = 0; i < p->units; i++) {
        run = p->span[i] ? 0 : run + 1;
        if (run != need)
            continue;
        int first = i + 1 - need;
        p->span[first] = need;
        for (int j = first + 1; j <= i; j++)
            p->span[j] = -1;
        *block = (id - 1) * UNITS + first + 1;
        *ptr = p->data[first];
        return 0;
    }
    return 2;
}

int GET_MBS(int block, void *ptr, int *bytes) {
    LOCK;
    if (block < 1 || block > POOLS * UNITS)
        return 4;
    Pool *p = pool((block - 1) / UNITS + 1);
    int i = (block - 1) % UNITS;
    if (!p || p->span[i] <= 0)
        return 4;
    if (!bytes || ptr != p->data[i])
        return 9;
    *bytes = p->span[i] * UNIT;
    return 0;
}

int FRE_MEM(int block, void *ptr) {
    LOCK;
    int bytes, rc = GET_MBS(block, ptr, &bytes);
    if (rc)
        return rc;
    Pool *p = &pools[(block - 1) / UNITS];
    int i = (block - 1) % UNITS;
    for (int j = 0; j < bytes / UNIT; j++)
        p->span[i + j] = 0;
    return 0;
}
