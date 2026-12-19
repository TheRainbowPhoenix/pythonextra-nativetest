#include "kernel.h"
#include "lock.h"
#include "wait.h"

enum { BOXES = 4, DEPTH = 8, BYTES = 16 };

typedef struct {
    int size;
    void *address;
    unsigned char bytes[BYTES];
} Message;

typedef struct {
    int name, max, depth, mode, head, count, waiter;
    Message queue[DEPTH];
} Box;

static Box boxes[BOXES];

static Box *lookup(int id) {
    return id > 0 && id <= BOXES && boxes[id - 1].name ? &boxes[id - 1] : 0;
}

int GET_BID(int name, int *id) {
    LOCK;
    if (!id)
        return BAD_PTR;
    for (int i = 0; i < BOXES; i++)
        if (name && boxes[i].name == name) {
            *id = i + 1;
            return 0;
        }
    return ABSENT;
}

int CRE_MBX(int name, int max, int depth, int mode, int *id) {
    LOCK;
    int old;
    if (!id)
        return BAD_PTR;
    if (name <= 0)
        return ABSENT;
    if (!GET_BID(name, &old))
        return DUPLICATE;
    if (max < 1 || max > BYTES)
        return 61;
    if (depth < 1 || depth > DEPTH)
        return 62;
    if (mode != MOVE && mode != LOCATE)
        return WRONG_MODE;
    for (int i = 0; i < BOXES; i++) {
        Box *b = boxes + i;
        if (b->name || b->waiter)
            continue;
        b->name = name;
        b->max = max;
        b->depth = depth;
        b->mode = mode;
        b->head = b->count = 0;
        *id = i + 1;
        return 0;
    }
    return FULL;
}

int DEL_MBX(int id) {
    LOCK;
    Box *b = lookup(id);
    if (!b)
        return BAD_ID;
    if (b->count)
        return BUSY_BOX;
    signal_slot(&b->waiter, 5);
    b->name = 0;
    return 0;
}

int REF_MBX(int id, int *count, int *mode) {
    LOCK;
    Box *b = lookup(id);
    if (!b)
        return BAD_ID;
    if (!count || !mode)
        return BAD_PTR;
    *count = b->count;
    *mode = b->mode;
    return 0;
}

int SND_MSG(int id, int size, void *data) {
    LOCK;
    Box *b = lookup(id);
    if (!b)
        return BAD_ID;
    if (!data)
        return BAD_PTR;
    if (size < 1 || size > b->max)
        return BAD_SIZE;
    if (b->count == b->depth)
        return FULL;
    int slot = b->head + b->count;
    if (slot >= b->depth)
        slot -= b->depth;
    Message *m = b->queue + slot;
    m->size = size;
    if (b->mode == LOCATE)
        m->address = data;
    else
        for (int i = 0; i < size; i++)
            m->bytes[i] = ((unsigned char *)data)[i];
    b->count++;
    signal_slot(&b->waiter, 0);
    return 0;
}

static int receive(int id, int mode, int limit, int *size, void *dst, int capacity) {
    Box *b = lookup(id);
    if (!b)
        return BAD_ID;
    if (!dst || !size)
        return BAD_PTR;
    if (limit < NOLIMIT)
        return BAD_TIME;
    if (mode != b->mode)
        return WRONG_MODE;
    if (b->waiter)
        return 18;
    if (!b->count) {
        int rc = block(&b->waiter, limit);
        if (rc)
            return rc;
        if (!b->name)
            return 5;
    }
    Message *m = b->queue + b->head;
    if (mode == LOCATE)
        *(void **)dst = m->address;
    else {
        if (capacity < m->size)
            return SHORT;
        for (int i = 0; i < m->size; i++)
            ((unsigned char *)dst)[i] = m->bytes[i];
    }
    *size = m->size;
    if (++b->head == b->depth)
        b->head = 0;
    b->count--;
    return 0;
}

int REM_MSG(int id, int capacity, void *dst, int limit, int *size) {
    LOCK;
    return receive(id, MOVE, limit, size, dst, capacity);
}

int REL_MSG(int id, int limit, int *size, void **ptr) {
    LOCK;
    return receive(id, LOCATE, limit, size, ptr, 0);
}
