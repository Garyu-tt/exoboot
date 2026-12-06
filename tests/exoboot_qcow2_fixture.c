/* SPDX-License-Identifier: GPL-2.0-only */
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <stdlib.h>
#include "../exoboot/storage/qcow2_ro.h"
static int rd(void *c,uint64_t off,void *p,size_t n)
{FILE *f=c;return fseeko(f,(off_t)off,SEEK_SET)||fread(p,1,n,f)!=n;}
int main(int argc,char **argv)
{
    if(argc!=2)return 1;
    FILE *f=fopen(argv[1],"rb");if(!f)return 1;
    if(fseeko(f,0,SEEK_END))return 1;
    off_t n=ftello(f);if(n<=0||n%512)return 1;
    const struct exo_block_ops ops={rd,0,0};
    struct exo_block src={&ops,f,(uint64_t)n/512,512,1},out={0};
    struct exo_qcow2 q={0};unsigned char scratch[512],buf[4096];
    if(exo_qcow2_attach(&q,&out,&src,scratch,sizeof scratch))return 1;
    for(uint64_t lba=0;lba<out.sectors;){
        size_t count=out.sectors-lba<8?(size_t)(out.sectors-lba):8;
        if(exo_block_read(&out,lba,count,buf,sizeof buf)||fwrite(buf,512,count,stdout)!=count)return 1;
        lba+=count;
    }
    return fclose(f)!=0;
}
