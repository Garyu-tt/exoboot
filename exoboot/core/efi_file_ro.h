/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_FILE_RO_H
#define EXO_EFI_FILE_RO_H
#include "efi_pool_protocol.h"
#include "../storage/fat_range.h"
#define EXO_EFI_SFS_BYTES 16u
#define EXO_EFI_FILE_BYTES 88u
#define EXO_EFI_FILE_READ_MAX 65536u
#define EXO_EFI_FILE_DEVICE EXO_EFI_ERROR(7)
#define EXO_EFI_FILE_RO EXO_EFI_ERROR(8)
static const unsigned char exo_efi_sfs_guid[16]={
    0x22,0x5b,0x4e,0x96,0x59,0x64,0xd2,0x11,0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b};
enum exo_efi_file_method { EXO_FILE_OPEN,EXO_FILE_CLOSE,EXO_FILE_DELETE,
    EXO_FILE_READ,EXO_FILE_WRITE,EXO_FILE_GET_POSITION,EXO_FILE_SET_POSITION,
    EXO_FILE_GET_INFO,EXO_FILE_SET_INFO,EXO_FILE_FLUSH };
struct exo_efi_file_ro {
    const struct exo_fat *fat;
    struct exo_efi_services *services;
    uint64_t sfs,root,file,position;
    struct exo_fat_entry entry;
    unsigned char *bounce;
    size_t capacity;
    unsigned root_open,file_open;
};
/* Minimal single-root/single-file boot filesystem, not a general FAT
 * filesystem. Trusted setup reserves distinct interface objects and
 * nonaliasing bounce storage; source stays immutable. */
static inline int exo_efi_file_init(struct exo_efi_file_ro *d,const struct exo_fat *fat,
    struct exo_efi_services *s,uint64_t sfs,uint64_t root,uint64_t file,
    void *bounce,size_t cap)
{
    if(!d||!fat||!s||!s->memory.memory||s->memory.memory->exited||!bounce||
       !cap||cap>EXO_EFI_FILE_READ_MAX||
       exo_efi_call_span(&s->memory,sfs,16,8,EXO_GMEM_READ)||
       exo_efi_call_span(&s->memory,root,88,8,EXO_GMEM_READ)||
       exo_efi_call_span(&s->memory,file,88,8,EXO_GMEM_READ)||
       exo_efi_call_overlap(sfs,16,root,88)||exo_efi_call_overlap(sfs,16,file,88)||
       exo_efi_call_overlap(root,88,file,88))return -1;
    *d=(struct exo_efi_file_ro){.fat=fat,.services=s,.sfs=sfs,.root=root,.file=file,
        .bounce=bounce,.capacity=cap};return 0;
}
static inline int exo_efi_file_tables(uint64_t open_volume,const uint64_t methods[10],
    void *sfs,size_t sc,void *file,size_t fc)
{
    if(!open_volume||!methods||!sfs||!file||sc<16||fc<88)return -1;
    for(unsigned i=0;i<10;i++)if(!methods[i])return -1;
    unsigned char a[16]={0},b[88]={0};
    exo_efi_mem_put(a,0x10000,8);exo_efi_mem_put(a+8,open_volume,8);
    exo_efi_mem_put(b,0x10000,8);
    for(unsigned i=0;i<10;i++)exo_efi_mem_put(b+8+8*i,methods[i],8);
    memcpy(sfs,a,16);memcpy(file,b,88);return 0;
}
static inline uint64_t exo_efi_open_volume(struct exo_efi_file_ro *d,const uint64_t a[5])
{
    if(!d||!a||d->services->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    if(a[0]!=d->sfs||exo_efi_call_span(&d->services->memory,a[1],8,8,EXO_GMEM_WRITE))
        return EXO_EFI_INVALID;
    if(d->root_open)return EXO_EFI_NO_RESOURCES;
    if(exo_efi_call_put(&d->services->memory,a[1],d->root,8))return EXO_EFI_INVALID;
    d->root_open=1;return 0;
}
/* Accept only the two standard fallback names, absolute or relative
 * to root; ASCII case-insensitive UTF-16LE, bounded to 32 code units. */
static inline int exo_efi_file_name(const struct exo_efi_memory_call *c,uint64_t addr)
{
    if(!addr||addr%2||addr>UINT64_MAX-64)return -1;
    char p[32];unsigned n=0;
    for(;n<sizeof p;n++){
        unsigned char w[2];if(exo_gmem_read(c->ram,addr+2*n,w,2)||w[1]||w[0]>127)return -1;
        unsigned ch=w[0];if(ch>='a'&&ch<='z')ch-=32;
        p[n]=(char)ch;if(!ch)break;
    }
    if(n==sizeof p)return -1;
    const char *q=p;if(*q=='\\')q++;
    if(!strcmp(q,"EFI\\BOOT\\BOOTX64.EFI"))return 0;
    if(!strcmp(q,"EFI\\BOOT\\BOOTAA64.EFI"))return 1;
    return -1;
}
static inline uint64_t exo_efi_file_dispatch(struct exo_efi_file_ro *d,unsigned method,const uint64_t a[5])
{
    if(!d||!a||d->services->memory.memory->exited)return EXO_EFI_UNSUPPORTED;
    struct exo_efi_memory_call *c=&d->services->memory;
    unsigned root=a[0]==d->root&&d->root_open,regular=a[0]==d->file&&d->file_open;
    if(!root&&!regular)return EXO_EFI_INVALID;
    if(method==EXO_FILE_CLOSE){if(root)d->root_open=0;else d->file_open=0;return 0;}
    if(method==EXO_FILE_WRITE||method==EXO_FILE_DELETE||method==EXO_FILE_SET_INFO)return EXO_EFI_FILE_RO;
    if(method==EXO_FILE_FLUSH)return 0;
    if(method==EXO_FILE_OPEN){
        if(!root)return EXO_EFI_UNSUPPORTED;
        if(a[3]!=1||a[4])return EXO_EFI_FILE_RO;
        if(d->file_open)return EXO_EFI_NO_RESOURCES;
        if(exo_efi_call_span(c,a[1],8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
        int arch=exo_efi_file_name(c,a[2]);struct exo_fat_entry e;
        if(arch<0||exo_fat_boot_entry(d->fat,arch,&e))return EXO_EFI_NOT_FOUND;
        if(exo_fat_validate_file(d->fat,&e))return EXO_EFI_FILE_DEVICE;
        if(exo_efi_call_put(c,a[1],d->file,8))return EXO_EFI_INVALID;
        d->entry=e;d->position=0;d->file_open=1;return 0;
    }
    if(!regular)return EXO_EFI_UNSUPPORTED;
    if(method==EXO_FILE_GET_POSITION){
        if(exo_efi_call_span(c,a[1],8,8,EXO_GMEM_WRITE))return EXO_EFI_INVALID;
        return exo_efi_call_put(c,a[1],d->position,8)?EXO_EFI_INVALID:0;
    }
    if(method==EXO_FILE_SET_POSITION){
        uint64_t pos=a[1]==UINT64_MAX?d->entry.size:a[1];
        if(pos>d->entry.size)return EXO_EFI_INVALID;
        d->position=pos;return 0;
    }
    if(method==EXO_FILE_READ){
        uint64_t n;
        if(exo_efi_call_read64(c,a[1],&n)||exo_efi_call_span(c,a[1],8,8,EXO_GMEM_WRITE))
            return EXO_EFI_INVALID;
        if(n>d->entry.size-d->position)n=d->entry.size-d->position;
        if(n>d->capacity)n=d->capacity; /* bounded short reads */
        if(n&&(!a[2]||exo_gmem_span(c->ram,a[2],(size_t)n,EXO_GMEM_WRITE)||
           exo_efi_call_overlap(a[1],8,a[2],(size_t)n)))return EXO_EFI_INVALID;
        if(n&&(exo_fat_read_range(d->fat,&d->entry,d->position,d->bounce,(size_t)n)||
           exo_gmem_write(c->ram,a[2],d->bounce,(size_t)n)))return EXO_EFI_FILE_DEVICE;
        if(exo_efi_call_put(c,a[1],n,8))return EXO_EFI_INVALID;
        d->position+=n;return 0;
    }
    return EXO_EFI_UNSUPPORTED;
}
#endif
