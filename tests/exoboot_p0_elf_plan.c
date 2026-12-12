/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../exoboot/core/p0_elf_plan.h"
#define CHECK(x) do {if(!(x)){fprintf(stderr,"line %d\n",__LINE__);return 1;}}while(0)
static unsigned char b[0x4000];
static void w32(unsigned at,uint32_t x){exo_p0_return_write32(b+at,x);}
static void w64(unsigned at,uint64_t x){exo_p0_return_write64(b+at,x);}
static void fixture(void){
    memset(b,0,sizeof b);memcpy(b,"\177ELF",4);b[4]=2;b[5]=1;b[6]=1;
    w32(16,0x00b70002);w32(20,1);w64(24,0x100000);w64(32,64);
    w32(52,0x00380040);b[56]=2;
    for(unsigned i=0;i<2;i++){
        unsigned p=64+56*i;uint64_t va=0x100000+0x2000*i;
        w32(p,1);w32(p+4,i?4:5);w64(p+8,0x1000+0x1000*i);
        w64(p+16,va);w64(p+24,va);w64(p+32,16);w64(p+40,16);w64(p+48,4096);
    }
}
static int real_file(const char *name){
    FILE *f=fopen(name,"rb");CHECK(f);
    CHECK(!fseek(f,0,SEEK_END));long size=ftell(f);CHECK(size>0&&size<=16*1024*1024);
    CHECK(!fseek(f,0,SEEK_SET));uint8_t *raw=malloc((size_t)size);CHECK(raw);
    CHECK(fread(raw,1,(size_t)size,f)==(size_t)size);CHECK(!fclose(f));
    struct exo_p0_elf_plan p;
    CHECK(exo_p0_elf_plan(raw,(size_t)size,(struct exo_p0_span){0x100000,0x100000},4096,&p));
    printf("Real A57 ELF: RX %llu bytes, R %llu bytes, entry 0x%llx PASS\n",
       (unsigned long long)p.segment[0].bytes,(unsigned long long)p.segment[1].bytes,
       (unsigned long long)p.entry);
    struct exo_p0_span win={0x100000,0x100000};
    uint8_t *dst=malloc((size_t)win.length);CHECK(dst);
    memset(dst,0xa5,(size_t)win.length);
    CHECK(exo_p0_elf_stage(raw,(size_t)size,win,4096,dst,(size_t)win.length));
    for(size_t i=0;i<(size_t)win.length;i++){
        uint8_t expected=0;
        for(unsigned j=0;j<2;j++){
            uint64_t at=p.segment[j].mapped.base-win.base;
            if(i>=at&&i-at<p.segment[j].bytes)expected=raw[p.segment[j].offset+i-at];
        }
        CHECK(dst[i]==expected);
    }
    puts("Real A57 ELF: byte-for-byte staging and zero-filled gaps PASS");
    free(dst);free(raw);return 0;
}
int main(int argc,char **argv){
    struct exo_p0_span win={0x100000,0x4000};
    struct exo_p0_elf_plan p;fixture();
    CHECK(exo_p0_elf_plan(b,sizeof b,win,4096,&p));
    CHECK(p.entry==0x100000&&p.segment[0].mapped.length==4096&&p.segment[1].flags==4);
    struct exo_p0_elf_plan saved=p;
    uint8_t dst[sizeof b];memset(dst,0xa5,sizeof dst);
    CHECK(!exo_p0_elf_stage(b,sizeof b,win,4096,dst,sizeof dst-1));
    for(size_t i=0;i<sizeof dst;i++)CHECK(dst[i]==0xa5);
    CHECK(!exo_p0_elf_stage(b,sizeof b,win,4096,b,sizeof b));
    CHECK(b[0]==0x7f);
    b[68]=7;CHECK(!exo_p0_elf_stage(b,sizeof b,win,4096,dst,sizeof dst));
    for(size_t i=0;i<sizeof dst;i++)CHECK(dst[i]==0xa5);
    fixture();CHECK(exo_p0_elf_stage(b,sizeof b,win,4096,dst,sizeof dst));
    unsigned cases=0;
    for(size_t n=0;n<0x2010;n++){
        CHECK(!exo_p0_elf_plan(b,n,win,4096,&p));++cases;
    }
    const unsigned fields[]={0,4,5,6,7,16,18,20,24,32,48,52,54,56,64,68,
        72,80,88,96,104,112,120,124,128,136,144,152,160,168};
    for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++){
        fixture();b[fields[i]]^=1;
        CHECK(!exo_p0_elf_plan(b,sizeof b,win,4096,&p));++cases;
    }
    fixture();w64(136,0x100000);w64(144,0x100000);
    CHECK(!exo_p0_elf_plan(b,sizeof b,win,4096,&p));
    fixture();w64(128,0x1000);
    CHECK(!exo_p0_elf_plan(b,sizeof b,win,4096,&p));
    fixture();w64(96,UINT64_MAX);w64(104,UINT64_MAX);
    CHECK(!exo_p0_elf_plan(b,sizeof b,win,4096,&p));
    fixture();CHECK(!exo_p0_elf_plan(b,sizeof b,(struct exo_p0_span){0x100000,0x2000},4096,&p));
    CHECK(!memcmp(&p,&saved,sizeof p));
    printf("P0 ELF plan: %u truncated/mutated inputs and 4 range/overlap cases PASS\n",cases);
    if(argc==2)return real_file(argv[1]);
    return argc!=1;
}
