/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../exoboot/storage/owned_block.h"
struct lab {
    uint8_t data[8192];
    struct so_medium *medium;
    struct exo_block *reentry;
    enum ob_completion result;
    unsigned calls,flushes;
};
static enum ob_completion read_bytes(void *ctx,uint64_t off,void *buf,size_t n)
{
    struct lab *l=ctx;assert(l->medium->inflight==1&&off+n<=sizeof l->data);
    l->calls++;
    if(l->reentry){
        uint8_t tmp[512];assert(exo_block_read(l->reentry,0,1,tmp,sizeof tmp)==EXO_BLK_IO);
    }
    if(l->result==OB_OK)memcpy(buf,l->data+off,n);
    return l->result;
}
static enum ob_completion write_bytes(void *ctx,uint64_t off,const void *buf,size_t n)
{
    struct lab *l=ctx;assert(l->medium->inflight==1&&off+n<=sizeof l->data);
    l->calls++;
    if(l->result==OB_OK)memcpy(l->data+off,buf,n);
    return l->result;
}
static enum ob_completion flush(void *ctx)
{
    struct lab *l=ctx;assert(l->medium->inflight==1);
    l->flushes++;return l->result;
}
static const struct ob_ops ops={read_bytes,write_bytes,flush};
int main(void)
{
    unsigned cases=0;
    for(unsigned owner=SO_FAT;owner<=SO_MAINTENANCE;owner++)
    for(unsigned writable=0;writable<2;writable++)
    for(unsigned sector=512;sector<=4096;sector*=2){
        struct so_medium m={0};struct so_ticket t={0};
        struct ob_context c={0};struct exo_block b={0};
        struct lab l={.medium=&m};uint8_t buf[4096],out[4096];
        memset(buf,0x5a,sizeof buf);
        assert(so_claim(&m,(enum so_owner)owner,writable?3:1,SO_READY,&t));
        int valid=sector!=1024;
        assert(ob_attach(&c,&b,&m,&t,&ops,&l,sizeof l.data/sector,sector,writable)==
            (valid?EXO_BLK_OK:EXO_BLK_INVALID));
        if(valid){
            assert(exo_block_write(&b,0,1,buf,sizeof buf)==(writable?EXO_BLK_OK:EXO_BLK_READONLY));
            l.reentry=&b;
            /* Recursion check uses 512-byte blocks. */
            if(sector!=512)l.reentry=NULL;
            assert(exo_block_read(&b,0,1,out,sizeof out)==EXO_BLK_OK);
            assert(!memcmp(out,l.data,sector));
            unsigned calls=l.calls;
            assert(exo_block_read(&b,b.sectors,1,out,sizeof out)==EXO_BLK_RANGE);
            assert(ob_read(&c,1,out,sector)!=0&&ob_read(&c,0,out,sector-1)!=0);
            assert(l.calls==calls);
            assert(exo_block_flush(&b)==EXO_BLK_OK&&l.flushes==writable);
            assert(so_drain(&m,&t)&&so_release(&m,&t,SO_READY));
            assert(exo_block_read(&b,0,1,out,sizeof out)==EXO_BLK_IO);
            struct so_ticket next={0};
            assert(so_claim(&m,SO_USB,3,SO_READY,&next));
            assert(exo_block_read(&b,0,1,out,sizeof out)==EXO_BLK_IO&&l.calls==calls);
        }
        cases++;
    }
    for(unsigned op=0;op<3;op++)for(unsigned result=0;result<4;result++){
        struct so_medium m={0};struct so_ticket t={0};
        struct ob_context c={0};struct exo_block b={0};
        struct lab l={.medium=&m,.result=(enum ob_completion)result};uint8_t buf[512]={0};
        assert(so_claim(&m,SO_FAT,3,SO_READY,&t));
        assert(!ob_attach(&c,&b,&m,&t,&ops,&l,16,512,1));
        int rc=op==0?exo_block_read(&b,0,1,buf,sizeof buf):
            op==1?exo_block_write(&b,0,1,buf,sizeof buf):exo_block_flush(&b);
        assert(rc==(result==OB_OK?EXO_BLK_OK:EXO_BLK_IO));
        if(result>=OB_UNCERTAIN){
            assert(m.state==SO_FAULT&&m.inflight==1);
            assert(exo_block_read(&b,0,1,buf,sizeof buf)==EXO_BLK_IO);
            assert(!so_drain(&m,&t));
        }else assert(m.state==SO_HELD&&!m.inflight);
        cases++;
    }
    struct so_medium m={0};struct so_ticket t={0};
    struct ob_context c={0};struct exo_block b={0};struct lab l={.medium=&m};
    assert(so_claim(&m,SO_FAT,1,SO_READY,&t));
    assert(ob_attach(&c,&b,&m,&t,&ops,&l,16,512,1)==EXO_BLK_READONLY&&!b.ops);
    assert(ob_attach(&c,&b,&m,&t,&ops,&l,UINT64_MAX,512,0)==EXO_BLK_INVALID&&!b.ops);
    assert(!l.calls);cases++;
    /* Same synthetic backing store handed from FAT to guest to USB. */
    struct so_medium shared={0};struct lab disk={.medium=&shared};
    struct so_ticket lease[3]={{0}};struct ob_context contexts[3]={{0}};
    struct exo_block blocks[3]={{0}};uint8_t data[512],readback[512];
    const enum so_owner owners[]={SO_FAT,SO_GUEST,SO_USB};
    memset(data,0x42,sizeof data);
    for(unsigned i=0;i<3;i++){
        unsigned writable=i!=2;
        assert(so_claim(&shared,owners[i],writable?3:1,SO_READY,&lease[i]));
        assert(ob_attach(&contexts[i],&blocks[i],&shared,&lease[i],&ops,&disk,16,512,writable)==EXO_BLK_OK);
        if(i)assert(exo_block_read(&blocks[i-1],0,1,readback,sizeof readback)==EXO_BLK_IO);
        if(i)assert(exo_block_read(&blocks[i],0,1,readback,sizeof readback)==EXO_BLK_OK&&
            !memcmp(readback,data,sizeof data));
        if(writable){
            memset(data,(int)(0x42+i),sizeof data);
            assert(exo_block_write(&blocks[i],0,1,data,sizeof data)==EXO_BLK_OK);
            assert(exo_block_flush(&blocks[i])==EXO_BLK_OK);
        }else assert(exo_block_write(&blocks[i],0,1,data,sizeof data)==EXO_BLK_READONLY);
        assert(so_drain(&shared,&lease[i])&&so_release(&shared,&lease[i],SO_READY));cases++;
    }
    printf("Owned block adapter: %u cases PASS\n",cases);
}
