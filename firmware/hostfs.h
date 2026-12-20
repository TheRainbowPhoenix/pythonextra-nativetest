/* Synthetic ClassPad host fls0 backend (ExQlem CPF1 bridge). */
#pragma once
#include "abi.h"
extern int hostfs_mounted;
int hostfs_probe(void);
int hostfs_open(const char *,int);
int hostfs_close(int);
int hostfs_read(int,void*,int);
int hostfs_write(int,const void*,int);
int hostfs_seek(int,int,int);
int hostfs_stat(const char*,struct file_stat*);
int hostfs_fstat(int,struct file_stat*);
int hostfs_getaddr(int,int,const void**);
int hostfs_findfirst(const uint16_t*,int*,uint16_t*,struct find_info*);
int hostfs_findnext(int,uint16_t*,struct find_info*);
int hostfs_findclose(int);
int hostfs_mkdir(const char*);
int hostfs_remove(const char*);
int hostfs_flush(int);
int hostfs_rename(const char*,const char*);
