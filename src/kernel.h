#pragma once

/* Preemptive micro-C profile. Return the reason directly, omit errpt_t. */
enum {
    MOVE = 0,
    LOCATE = 1,
    BAD_ID = 2,
    BUSY_BOX = 6,
    FULL = 8,
    SHORT = 11,
    BAD_TIME = 12,
    BAD_SIZE = 14,
    BAD_PTR = 15,
    TIMEOUT = 21,
    ABSENT = 25,
    DUPLICATE = 28,
    WRONG_MODE = 66
};

int CRE_MBX(int name, int max, int depth, int mode, int *id);
int GET_BID(int name, int *id);
int DEL_MBX(int id);
int SND_MSG(int id, int size, void *data);
int REM_MSG(int id, int capacity, void *dst, int limit, int *size);
int REL_MSG(int id, int limit, int *size, void **ptr);
int REF_MBX(int id, int *count, int *mode);
int CRE_TSK(int name, void (*entry)(void), unsigned level, unsigned priority, int *id);
int STA_TSK(int id);
int SLP_TSK(void);
int WUP_TSK(int id);
int GET_TID(int name, int *id);
void dispatch(void);
void yield_task(void);

enum {
    NOLIMIT = -1,
    OR_SET = 1,
    AND_SET = 2,
    REPLACE = 3,
    XOR_SET = 4,
    KEEP = 1,
    ALL_BITS = 2
};

int CRE_EVF(int name, int *id);
int GET_EID(int name, int *id);
int DEL_EVF(int id);
int SET_EVF(int id, int op, unsigned bits, unsigned *previous);
int WAI_EVF(int id, int attr, unsigned mask, int limit, unsigned *previous);
int WAI_TSK(int ms);
int DEL_TSK(int id);
void timer_init(void);
unsigned GET_TIM(void);
void SET_TIM(unsigned ms);
int CRE_MPL(int name, int bytes, int attr, int unit, int *id);
int DEL_MPL(int id);
int GET_MID(int name, int *id);
int REF_MRA(int id, int *largest, int *total);
int ALC_MEM(int bytes, int id, int limit, int *block, void **p);
int FRE_MEM(int block, void *p);
int GET_MBS(int block, void *p, int *bytes);
