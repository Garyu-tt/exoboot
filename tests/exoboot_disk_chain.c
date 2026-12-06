/* SPDX-License-Identifier: GPL-2.0-only */
#define _FILE_OFFSET_BITS 64
#include <stdio.h>
#include <sys/types.h>
#include "../exoboot/storage/qcow2_ro.h"
#include "../exoboot/storage/partition_inspect.h"
static int rd(void *c,uint64_t off,void *p,size_t n)
{
    FILE *f=c;
    return off>INT64_MAX||fseeko(f,(off_t)off,SEEK_SET)||fread(p,1,n,f)!=n;
}
int main(int argc,char **argv)
{
    if(argc!=3)return 1;
    FILE *f=fopen(argv[2],"rb");if(!f)return 1;
    if(fseeko(f,0,SEEK_END)){fclose(f);return 1;}
    off_t n=ftello(f);if(n<=0||n%512){fclose(f);return 1;}
    const struct exo_block_ops ops={rd,0,0};
    struct exo_block src={&ops,f,(uint64_t)n/512,512,1},guest={0};
    struct exo_qcow2 q={0};
    unsigned char scratch[512],sector[512];
    const struct exo_block *disk=&src;
    int rc=0;
    if(!strcmp(argv[1],"qcow2")){
        rc=exo_qcow2_attach(&q,&guest,&src,scratch,sizeof scratch);
        disk=&guest;
    }else if(strcmp(argv[1],"raw"))rc=-1;
    struct exo_partition_info info={0};
    if(!rc)rc=exo_partition_inspect(disk,sector,sizeof sector,&info);
    if(fclose(f))return 1;
    if(rc)return 2;
    printf("%u %u\n",(unsigned)info.kind,info.entries);
    return 0;
}
