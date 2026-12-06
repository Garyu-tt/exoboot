/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_TABLES_H
#define EXO_EFI_TABLES_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* Serialized 64-bit UEFI tables, not native host structs or host pointers.
 * Caller supplies guest addresses of all service entrypoints. The caller
 * must implement the guest ABI and reserve/map the resulting tables.
 * No firmware functions are synthesized by this serializer. */
#define EXO_EFI_ST_BYTES 120u
#define EXO_EFI_BS_SLOTS 44u
#define EXO_EFI_BS_BYTES (24u+8u*EXO_EFI_BS_SLOTS)
#define EXO_EFI_SYSTEM_SIGNATURE UINT64_C(0x5453595320494249)
#define EXO_EFI_BOOT_SIGNATURE UINT64_C(0x56524553544f4f42)
#define EXO_EFI_REVISION UINT32_C(0x00020000)
enum exo_efi_bs_slot {
    EXO_EFI_BS_RAISE_TPL=0, EXO_EFI_BS_RESTORE_TPL=1,
    EXO_EFI_BS_ALLOCATE_PAGES=2, EXO_EFI_BS_FREE_PAGES=3,
    EXO_EFI_BS_GET_MEMORY_MAP=4, EXO_EFI_BS_ALLOCATE_POOL=5,
    EXO_EFI_BS_FREE_POOL=6, EXO_EFI_BS_HANDLE_PROTOCOL=16,
    EXO_EFI_BS_RESERVED=17, EXO_EFI_BS_LOCATE_HANDLE=19, EXO_EFI_BS_LOAD_IMAGE=22,
    EXO_EFI_BS_START_IMAGE=23, EXO_EFI_BS_EXIT=24,
    EXO_EFI_BS_UNLOAD_IMAGE=25, EXO_EFI_BS_EXIT_BOOT_SERVICES=26,
    EXO_EFI_BS_OPEN_PROTOCOL=32, EXO_EFI_BS_LOCATE_HANDLE_BUFFER=36, EXO_EFI_BS_LOCATE_PROTOCOL=37,
    EXO_EFI_BS_CALCULATE_CRC32=40, EXO_EFI_BS_COPY_MEM=41,
    EXO_EFI_BS_SET_MEM=42, EXO_EFI_BS_CREATE_EVENT_EX=43
};
struct exo_efi_st_config {
    uint64_t vendor,con_in_handle,con_in,con_out_handle,con_out;
    uint64_t stderr_handle,stderr_interface,runtime,boot,config_count,config;
    uint32_t vendor_revision;
};
static inline void exo_efi_table_put(unsigned char *p,uint64_t v,unsigned n)
{for(unsigned i=0;i<n;i++)p[i]=(unsigned char)(v>>(8*i));}
static inline uint32_t exo_efi_crc32(const void *data,size_t n)
{
    const unsigned char *p=data;uint32_t c=UINT32_MAX;
    for(size_t i=0;i<n;i++){
        c^=p[i];
        for(unsigned j=0;j<8;j++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
    }
    return ~c;
}
static inline void exo_efi_table_header(unsigned char *p,size_t n,uint64_t signature)
{
    exo_efi_table_put(p,signature,8);
    exo_efi_table_put(p+8,EXO_EFI_REVISION,4);
    exo_efi_table_put(p+12,n,4);
    exo_efi_table_put(p+16,0,8);
    exo_efi_table_put(p+16,exo_efi_crc32(p,n),4);
}
static inline int exo_efi_boot_table(void *out,size_t capacity,
    const uint64_t slots[EXO_EFI_BS_SLOTS])
{
    if(!out||capacity<EXO_EFI_BS_BYTES||!slots)return -1;
    for(unsigned i=0;i<EXO_EFI_BS_SLOTS;i++){
        if(i==EXO_EFI_BS_RESERVED){if(slots[i])return -1;}
        else if(!slots[i])return -1;
    }
    unsigned char p[EXO_EFI_BS_BYTES]={0};
    for(unsigned i=0;i<EXO_EFI_BS_SLOTS;i++)exo_efi_table_put(p+24+8*i,slots[i],8);
    exo_efi_table_header(p,sizeof p,EXO_EFI_BOOT_SIGNATURE);
    memcpy(out,p,sizeof p);return 0;
}
static inline int exo_efi_system_table(void *out,size_t capacity,
    const struct exo_efi_st_config *c)
{
    if(!out||capacity<EXO_EFI_ST_BYTES||!c||!c->vendor||!c->runtime||!c->boot||
       (!!c->config_count!=!!c->config)||
       (!!c->con_in_handle!=!!c->con_in)||
       (!!c->con_out_handle!=!!c->con_out)||
       (!!c->stderr_handle!=!!c->stderr_interface))return -1;
    unsigned char p[EXO_EFI_ST_BYTES]={0};
    exo_efi_table_put(p+24,c->vendor,8);
    exo_efi_table_put(p+32,c->vendor_revision,4);
    exo_efi_table_put(p+40,c->con_in_handle,8);
    exo_efi_table_put(p+48,c->con_in,8);
    exo_efi_table_put(p+56,c->con_out_handle,8);
    exo_efi_table_put(p+64,c->con_out,8);
    exo_efi_table_put(p+72,c->stderr_handle,8);
    exo_efi_table_put(p+80,c->stderr_interface,8);
    exo_efi_table_put(p+88,c->runtime,8);
    exo_efi_table_put(p+96,c->boot,8);
    exo_efi_table_put(p+104,c->config_count,8);
    exo_efi_table_put(p+112,c->config,8);
    exo_efi_table_header(p,sizeof p,EXO_EFI_SYSTEM_SIGNATURE);
    memcpy(out,p,sizeof p);return 0;
}
#endif
