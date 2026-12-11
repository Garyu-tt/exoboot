/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MOCK_FF_H
#define MOCK_FF_H
#include <stddef.h>
typedef char TCHAR;
typedef unsigned UINT;
typedef struct { int slot; unsigned mode; } FIL;
#define FA_READ 1u
#define FA_WRITE 2u
#define FA_CREATE_ALWAYS 8u
typedef struct { int unused; } FILINFO;
typedef enum { FR_OK, FR_DISK_ERR, FR_NO_FILE, FR_NO_PATH, FR_EXIST } FRESULT;
FRESULT f_stat(const TCHAR *, FILINFO *);
FRESULT f_unlink(const TCHAR *);
FRESULT f_rename(const TCHAR *, const TCHAR *);
FRESULT f_open(FIL *,const TCHAR *,unsigned);
FRESULT f_read(FIL *,void *,UINT,UINT *);
FRESULT f_write(FIL *,const void *,UINT,UINT *);
FRESULT f_sync(FIL *);
FRESULT f_close(FIL *);
#endif
