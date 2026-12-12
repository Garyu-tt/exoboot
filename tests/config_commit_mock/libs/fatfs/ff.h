/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef MOCK_FF_H
#define MOCK_FF_H
#include <stddef.h>
typedef char TCHAR;
typedef struct { int unused; } FILINFO;
typedef enum { FR_OK, FR_DISK_ERR, FR_NO_FILE, FR_NO_PATH, FR_EXIST } FRESULT;
FRESULT f_stat(const TCHAR *, FILINFO *);
FRESULT f_unlink(const TCHAR *);
FRESULT f_rename(const TCHAR *, const TCHAR *);
#endif
