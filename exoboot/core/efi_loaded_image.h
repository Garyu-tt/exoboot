/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_LOADED_IMAGE_H
#define EXO_EFI_LOADED_IMAGE_H
#include "efi_pool_protocol.h"
#include "efi_pe.h"
#define EXO_EFI_LOADED_IMAGE_BYTES 96u
#define EXO_EFI_DEVICE_PATH_MAX 256u
static const unsigned char exo_efi_loaded_image_guid[16]={
    0xa1,0x31,0x1b,0x5b,0x62,0x95,0xd2,0x11,0x8e,0x3f,0x00,0xa0,0xc9,0x69,0x72,0x3b};
static const unsigned char exo_efi_device_path_guid[16]={
    0x91,0x6e,0x57,0x09,0x3f,0x6d,0xd2,0x11,0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b};
/* File-path media node and End Entire node. Only the standard removable
 * boot paths are produced, in UTF-16LE. No host path or pointer. */
static inline int exo_efi_boot_path(unsigned machine,void *out,size_t cap,size_t *used)
{
    if(!out||!used||(machine!=EXO_PE_X64&&machine!=EXO_PE_ARM64))return -1;
    const char *path=machine==EXO_PE_X64?"\\EFI\\BOOT\\BOOTX64.EFI":"\\EFI\\BOOT\\BOOTAA64.EFI";
    size_t n=strlen(path),node=4+2*(n+1);
    if(cap<node+4)return -1;
    unsigned char p[EXO_EFI_DEVICE_PATH_MAX]={0};
    p[0]=4;p[1]=4;exo_efi_mem_put(p+2,node,2);
    for(size_t i=0;i<n;i++)p[4+2*i]=(unsigned char)path[i];
    p[node]=0x7f;p[node+1]=0xff;p[node+2]=4;
    memcpy(out,p,node+4);*used=node+4;return 0;
}
/* Hardware vendor node identifying a caller-assigned virtual device.
 * The caller must supply a stable unique GUID for that device. */
static inline int exo_efi_vendor_path(const unsigned char guid[16],void *out,size_t cap)
{
    if(!guid||!out||cap<24)return -1;
    unsigned nonzero=0;for(unsigned i=0;i<16;i++)nonzero|=guid[i];
    if(!nonzero)return -1;
    unsigned char p[24]={1,4,20,0};memcpy(p+4,guid,16);
    p[20]=0x7f;p[21]=0xff;p[22]=4;
    memcpy(out,p,sizeof p);return 0;
}
struct exo_efi_loaded_image {
    uint64_t parent,system,device,path,options,base,size,unload;
    uint32_t options_size;
};
/* Loaded Image Protocol revision 1. Code/data types are LoaderCode/Data.
 * Addresses are guest addresses. No image execution/unload is provided. */
static inline int exo_efi_loaded_image_table(const struct exo_efi_loaded_image *c,
    void *out,size_t cap)
{
    if(!c||!out||cap<EXO_EFI_LOADED_IMAGE_BYTES||!c->system||c->system%8||
       !c->device||!c->path||!c->base||c->base%4096||!c->size||
       c->size%4096||c->size>EXO_PE_MAX_IMAGE||c->size>UINT64_MAX-c->base||
       (!!c->options!=!!c->options_size))return -1;
    unsigned char p[EXO_EFI_LOADED_IMAGE_BYTES]={0};
    exo_efi_mem_put(p,0x1000,4);
    exo_efi_mem_put(p+8,c->parent,8);exo_efi_mem_put(p+16,c->system,8);
    exo_efi_mem_put(p+24,c->device,8);exo_efi_mem_put(p+32,c->path,8);
    exo_efi_mem_put(p+48,c->options_size,4);exo_efi_mem_put(p+56,c->options,8);
    exo_efi_mem_put(p+64,c->base,8);exo_efi_mem_put(p+72,c->size,8);
    exo_efi_mem_put(p+80,EXO_EFI_LOADER_CODE,4);
    exo_efi_mem_put(p+84,EXO_EFI_LOADER_DATA,4);exo_efi_mem_put(p+88,c->unload,8);
    memcpy(out,p,sizeof p);return 0;
}
#endif
