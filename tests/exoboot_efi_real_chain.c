/* SPDX-License-Identifier: GPL-2.0-only */
#define _FILE_OFFSET_BITS 64
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include "../exoboot/storage/efi_image.h"
#include "../exoboot/storage/fat_boot.h"
#include "../exoboot/core/efi_map.h"
static unsigned char isobuf[2048],fatbuf[512],file[65536],expected[65536],image[65536];
static int rd(void *ctx,uint64_t off,void *p,size_t n)
{return off>INT64_MAX||fseeko(ctx,(off_t)off,SEEK_SET)||fread(p,1,n,ctx)!=n;}
int main(int argc,char **argv)
{
    if(argc!=5)return 1;
    FILE *source=fopen(argv[2],"rb"),*reference=fopen(argv[3],"rb");
    assert(source&&reference&&!fseeko(source,0,SEEK_END));
    off_t size=ftello(source);unsigned optical=!strcmp(argv[1],"iso"),sector=optical?2048:512;
    assert(size>0&&size%sector==0);
    const struct exo_block_ops ops={rd,0,0};
    struct exo_block src={&ops,source,(uint64_t)size/sector,sector,1},boot;
    struct exo_efi_image v;
    if(optical){
        struct exo_et_catalog c;assert(!exo_et_inspect(&src,isobuf,sizeof isobuf,&c));
        unsigned index=0;while(index<c.count&&c.entries[index].platform!=EXO_ET_EFI)index++;
        assert(index<c.count&&!exo_efi_image_attach(&v,&boot,&src,index,isobuf,sizeof isobuf));
    }else boot=src;
    struct exo_fat fat;assert(!exo_fat_open(&fat,&boot,fatbuf,sizeof fatbuf));
    assert(fat.bits==(unsigned)strtoul(argv[4],NULL,10));
    struct exo_fat_entry e;size_t used;
    assert(!exo_fat_boot_entry(&fat,0,&e)&&!exo_fat_read_file(&fat,&e,file,sizeof file,&used));
    size_t n=fread(expected,1,sizeof expected,reference);
    assert(n<sizeof expected&&feof(reference)&&used==n&&!memcmp(file,expected,n));
    struct exo_efi_pe_info info;uint64_t entry;
    assert(!exo_efi_pe_inspect(file,used,EXO_PE_X64,&info));
    assert(!exo_efi_map(file,used,EXO_PE_X64,info.preferred_base,image,sizeof image,&entry));
    assert(entry==info.preferred_base+info.entry_rva&&image[info.entry_rva]==0x31);
    assert(!fclose(source)&&!fclose(reference));
    printf("FAT%u %s EFI extraction and PE staging PASS\n",fat.bits,argv[1]);return 0;
}
