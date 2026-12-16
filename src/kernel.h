#pragma once
/* Polling micro-C profile. Return the reason directly, omit errpt_t. */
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
int CRE_TSK(int name, void (*entry)(void), unsigned level, unsigned priority,
            int *id);
int STA_TSK(int id);
int SLP_TSK(void);
int WUP_TSK(int id);
int GET_TID(int name, int *id);
void dispatch(void);
void yield_task(void);
