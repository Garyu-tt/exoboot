/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_EFI_BLOCK_IO_H
#define EXO_EFI_BLOCK_IO_H
#include "efi_memory_call.h"
#include "virtual_media.h"
#define EXO_EFI_BLOCK_BAD_SIZE EXO_EFI_ERROR(4)
#define EXO_EFI_BLOCK_DEVICE_ERROR EXO_EFI_ERROR(7)
#define EXO_EFI_BLOCK_WRITE_PROTECTED EXO_EFI_ERROR(8)
#define EXO_EFI_BLOCK_NO_MEDIA EXO_EFI_ERROR(12)
#define EXO_EFI_BLOCK_CHANGED EXO_EFI_ERROR(13)
#define EXO_EFI_BLOCK_MAX (1024u*1024u)
#define EXO_EFI_BLOCK_INTERFACE_BYTES 48u
#define EXO_EFI_BLOCK_MEDIA_BYTES 32u
static const unsigned char exo_efi_block_guid[16]={
    0x21,0x5b,0x4e,0x96,0x59,0x64,0xd2,0x11,0x8e,0x39,0x00,0xa0,0xc9,0x69,0x72,0x3b};
enum exo_efi_block_method {EXO_EFI_BLOCK_RESET,EXO_EFI_BLOCK_READ,
    EXO_EFI_BLOCK_WRITE,EXO_EFI_BLOCK_FLUSH};
struct exo_efi_block_io {
    const struct exo_media_bus *bus;
    const struct exo_block *attached;
    const struct exo_gmem *ram;
    const struct exo_efi_memory *memory;
    void *scratch;
    size_t capacity;
    uint64_t interface;
    uint32_t id;
    unsigned slot,write_enabled;
};
/* Fixed attachment, no hotplug or concurrency. Caller owns stable RAM,
 * reserved protocol memory, media and aligned nonaliasing scratch.
 * Writable media is exposed read-only unless explicitly enabled. */
static inline int exo_efi_block_init(struct exo_efi_block_io *d,
    const struct exo_media_bus *bus,unsigned slot,const struct exo_gmem *ram,
    const struct exo_efi_memory *memory,uint64_t interface,uint32_t id,
    void *scratch,size_t cap,unsigned write_enabled)
{
    struct exo_media_geometry g;
    if(!d||!memory||memory->exited||!exo_gmem_valid(ram)||!interface||interface%8||
       exo_gmem_span(ram,interface,EXO_EFI_BLOCK_INTERFACE_BYTES,EXO_GMEM_READ)||
       exo_media_geometry(bus,slot,&g)||!scratch||cap<g.sector_size||
       cap>EXO_EFI_BLOCK_MAX||write_enabled>1)return -1;
    *d=(struct exo_efi_block_io){bus,bus->slots[slot],ram,memory,scratch,cap,
        interface,id,slot,write_enabled&&!g.readonly};return 0;
}
/* UEFI Block I/O revision 1: guest addresses only. No direct host calls.
 * Media descriptor is the revision-1 prefix (32 bytes). */
static inline int exo_efi_block_tables(const struct exo_efi_block_io *d,
    uint64_t media,const uint64_t methods[4],void *iface,size_t icap,void *desc,size_t dcap)
{
    struct exo_media_geometry g;
    if(!d||!media||media%8||!methods||!iface||!desc||
       icap<48||dcap<32||d->bus->slots[d->slot]!=d->attached||
       exo_media_geometry(d->bus,d->slot,&g))return -1;
    for(unsigned i=0;i<4;i++)if(!methods[i])return -1;
    unsigned char a[48]={0},b[32]={0};
    exo_efi_mem_put(a,0x10000,8);exo_efi_mem_put(a+8,media,8);
    for(unsigned i=0;i<4;i++)exo_efi_mem_put(a+16+8*i,methods[i],8);
    exo_efi_mem_put(b,d->id,4);b[4]=d->slot==EXO_MEDIA_OPTICAL;
    b[5]=1;b[7]=!d->write_enabled;
    exo_efi_mem_put(b+12,g.sector_size,4);
    exo_efi_mem_put(b+16,1,4); /* bounce removes alignment requirement */
    exo_efi_mem_put(b+24,g.sectors-1,8);
    memcpy(iface,a,sizeof a);memcpy(desc,b,sizeof b);return 0;
}
/* Marshaled protocol methods: This, MediaId, LBA, BufferSize, Buffer.
 * Reset is a synchronous no-op, Flush delegates to media when writable.
 * No guest DMA pointers are given to backing devices. Read failure
 * leaves guest output unchanged; failed writes can partially alter media. */
static inline uint64_t exo_efi_block_dispatch(struct exo_efi_block_io *d,
    unsigned method,const uint64_t a[5])
{
    if(!d||!a||!d->memory||d->memory->exited)return EXO_EFI_UNSUPPORTED;
    if(a[0]!=d->interface)return EXO_EFI_INVALID;
    if(!d->bus->slots[d->slot])return EXO_EFI_BLOCK_NO_MEDIA;
    if(d->bus->slots[d->slot]!=d->attached)return EXO_EFI_BLOCK_CHANGED;
    struct exo_media_geometry g;
    if(exo_media_geometry(d->bus,d->slot,&g))return EXO_EFI_BLOCK_NO_MEDIA;
    if(method==EXO_EFI_BLOCK_RESET)return a[1]>1?EXO_EFI_INVALID:0;
    if(method==EXO_EFI_BLOCK_FLUSH)
        return d->write_enabled&&exo_media_io(d->bus,d->slot,EXO_MEDIA_FLUSH,0,0,NULL,0)?
            EXO_EFI_BLOCK_DEVICE_ERROR:0;
    if(method!=EXO_EFI_BLOCK_READ&&method!=EXO_EFI_BLOCK_WRITE)return EXO_EFI_UNSUPPORTED;
    if(a[1]!=d->id)return EXO_EFI_BLOCK_CHANGED;
    if(method==EXO_EFI_BLOCK_WRITE&&!d->write_enabled)return EXO_EFI_BLOCK_WRITE_PROTECTED;
    if(a[3]%g.sector_size)return EXO_EFI_BLOCK_BAD_SIZE;
    if(!a[3])return 0;
    if(a[3]>d->capacity)return EXO_EFI_BLOCK_BAD_SIZE;
    size_t n=(size_t)a[3],count=n/g.sector_size;
    if(a[2]>=g.sectors||count>g.sectors-a[2]||!a[4]||
       exo_gmem_span(d->ram,a[4],n,method==EXO_EFI_BLOCK_READ?EXO_GMEM_WRITE:EXO_GMEM_READ))
        return EXO_EFI_INVALID;
    if(method==EXO_EFI_BLOCK_WRITE){
        if(exo_gmem_read(d->ram,a[4],d->scratch,n))return EXO_EFI_INVALID;
        return exo_media_io(d->bus,d->slot,EXO_MEDIA_WRITE,a[2],count,d->scratch,n)?
            EXO_EFI_BLOCK_DEVICE_ERROR:0;
    }
    if(exo_media_io(d->bus,d->slot,EXO_MEDIA_READ,a[2],count,d->scratch,n))
        return EXO_EFI_BLOCK_DEVICE_ERROR;
    return exo_gmem_write(d->ram,a[4],d->scratch,n)?EXO_EFI_INVALID:0;
}
#endif
