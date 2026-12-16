#pragma once
#include <stdint.h>
#include <stddef.h>
using TCHAR = char16_t;
inline size_t tstrlen(const TCHAR *s) { size_t n=0; while(s[n]) ++n; return n; }
inline TCHAR *tstrcpy(TCHAR *d,const TCHAR *s) { TCHAR *p=d; while((*d++=*s++)); return p; }
inline TCHAR *tstrncpy(TCHAR *d,const TCHAR *s,size_t n) { TCHAR *p=d; while(n && *s) { *d++=*s++; --n; } while(n--) *d++=0; return p; }
inline TCHAR *tstrcat(TCHAR *d,const TCHAR *s) { tstrcpy(d+tstrlen(d),s); return d; }
