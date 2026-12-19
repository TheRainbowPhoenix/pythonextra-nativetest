#include "kernel.h"
#include "lock.h"
#include "wait.h"

enum { FLAGS = 4 };

typedef struct {
    int name, waiter, attr;
    unsigned bits, mask;
} Flag;

static Flag flags[FLAGS];

static Flag *flag(int id) {
    return id > 0 && id <= FLAGS && flags[id - 1].name ? flags + id - 1 : 0;
}

int GET_EID(int name, int *id) {
    LOCK;
    if (!id)
        return BAD_PTR;
    for (int i = 0; i < FLAGS; i++)
        if (name > 0 && flags[i].name == name) {
            *id = i + 1;
            return 0;
        }
    return 23;
}

int CRE_EVF(int name, int *id) {
    LOCK;
    int old;
    if (!id)
        return BAD_PTR;
    if (name <= 0)
        return 23;
    if (!GET_EID(name, &old))
        return DUPLICATE;
    for (int i = 0; i < FLAGS; i++)
        if (!flags[i].name && !flags[i].waiter) {
            flags[i].name = name;
            flags[i].bits = 0;
            *id = i + 1;
            return 0;
        }
    return FULL;
}

int DEL_EVF(int id) {
    LOCK;
    Flag *f = flag(id);
    if (!f)
        return 16;
    signal_slot(&f->waiter, 17);
    f->name = 0;
    return 0;
}

static int match(Flag *f) {
    unsigned hit = f->bits & f->mask;
    return (f->attr & ALL_BITS) ? hit == f->mask : hit != 0;
}

int SET_EVF(int id, int op, unsigned bits, unsigned *previous) {
    LOCK;
    Flag *f = flag(id);
    if (!f)
        return 16;
    if (!previous)
        return BAD_PTR;
    *previous = f->bits;
    bits &= 65535;
    switch (op) {
    case OR_SET:
        f->bits |= bits;
        break;
    case AND_SET:
        f->bits &= bits;
        break;
    case REPLACE:
        f->bits = bits;
        break;
    case XOR_SET:
        f->bits ^= bits;
        break;
    default:
        return 22;
    }
    if (f->waiter && match(f))
        signal_slot(&f->waiter, 0);
    return 0;
}

int WAI_EVF(int id, int attr, unsigned mask, int limit, unsigned *previous) {
    LOCK;
    Flag *f = flag(id);
    if (!f)
        return 16;
    if (!previous)
        return BAD_PTR;
    if (!mask || mask > 65535 || (attr & ~3))
        return 26;
    if (limit < NOLIMIT)
        return BAD_TIME;
    if (f->waiter)
        return 18;
    f->mask = mask;
    f->attr = attr;
    int rc = match(f) ? 0 : block(&f->waiter, limit);
    if (!f->name)
        return 17;
    *previous = f->bits;
    if (!(attr & KEEP))
        f->bits = 0;
    return rc;
}
