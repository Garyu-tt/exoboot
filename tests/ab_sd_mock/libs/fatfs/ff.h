#ifndef MOCK_AB_FF_H
#define MOCK_AB_FF_H
typedef unsigned UINT;
typedef struct { unsigned slot,mode,size; } FIL;
#define FA_READ 1u
#define FA_WRITE 2u
#define FA_CREATE_ALWAYS 8u
#define f_size(f) ((f)->size)
typedef enum { FR_OK, FR_DISK_ERR, FR_NO_FILE, FR_NO_PATH, FR_INVALID_PARAMETER } FRESULT;
FRESULT f_open(FIL *,const char *,unsigned);
FRESULT f_read(FIL *,void *,UINT,UINT *);
FRESULT f_write(FIL *,const void *,UINT,UINT *);
FRESULT f_sync(FIL *);
FRESULT f_close(FIL *);
#endif
