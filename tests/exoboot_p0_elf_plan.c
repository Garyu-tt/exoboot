/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../exoboot/core/p0_prepared_image.h"
#include "../exoboot/core/p0_mmu_transaction.h"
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
static struct p0_pt_image tables,ready_tables;
static uint64_t walk(uint64_t va,uint64_t base){
    unsigned index=0;
    const unsigned shifts[]={30,21,12};
    for(unsigned level=0;level<3;level++){
        uint64_t d=tables.page[index][(va>>shifts[level])&511];
        if(!d)return 0;
        if((d&3)!=3)return UINT64_MAX;
        if(level==2)return d;
        uint64_t addr=d&UINT64_C(0x000000fffffff000);
        if(addr<base||(addr-base)/4096>=tables.used)return UINT64_MAX;
        index=(unsigned)((addr-base)/4096);
    }
    return UINT64_MAX;
}
static int check_transaction(const struct p0_image_layout *p,struct exo_p0_span pool,
    unsigned from,unsigned to,const struct p0_pt_image *old,const struct p0_pt_image *next){
    struct p0_mmu_transaction initial={0};
    CHECK(!p0_mt_begin(&initial,0,p,pool,from,to,old,next));
    CHECK(initial.state==P0_MT_IDLE);
    CHECK(p0_mt_begin(&initial,42,p,pool,from,to,old,next));
    CHECK(!p0_mt_begin(&initial,43,p,pool,from,to,old,next));
    struct p0_mmu_transaction t=initial;
    unsigned cases=0;
    for(unsigned event=0;event<P0_MT_EVENT_COUNT;event++){
        struct p0_mt_receipt r={42,t.delta.descriptor_pa,
            event==P0_MT_QUIESCENT?t.delta.before:event<=P0_MT_SYNCED?0:t.delta.after,event};
        for(unsigned kind=0;kind<5;kind++){
            struct p0_mmu_transaction bad=t;struct p0_mt_receipt q=r;
            switch(kind){case 0:q.epoch++;break;case 1:q.descriptor_pa+=8;break;
                case 2:q.event=(event+1)%P0_MT_EVENT_COUNT;break;
                case 3:q.value^=1;break;default:break;}
            CHECK(p0_mt_accept(&bad,kind==4?NULL:&q)==P0_MT_UNCERTAIN);
            CHECK(p0_mt_accept(&bad,&r)==P0_MT_UNCERTAIN);
            CHECK(!p0_mt_begin(&bad,43,p,pool,from,to,old,next));++cases;
        }
        CHECK(p0_mt_accept(&t,&r)==(event+1==P0_MT_EVENT_COUNT?P0_MT_DONE:P0_MT_PENDING));
    }
    CHECK(t.state==P0_MT_DONE&&t.next==P0_MT_EVENT_COUNT);
    CHECK(!p0_mt_begin(&t,43,p,pool,from,to,old,next));
    printf("MMU transaction: ordered acknowledgements and %u terminal faults PASS\n",cases);
    return 0;
}
static int check_tables(struct p0_image_layout p){
    const struct exo_p0_span pool={0x30000000,16*4096};
    unsigned count=0;
    for(unsigned final=0;final<3;final++){
        CHECK(p0_pt_build(&p,pool,final,&tables));
        CHECK(tables.used==3);
        CHECK(p0_pt_verify(&p,pool,final,&tables));
        /* Every single-bit mutation in each used descriptor must be
         * rejected, including previously zero entries outside the image. */
        unsigned mutations=0;
        for(unsigned page=0;page<tables.used;page++)
            for(unsigned slot=0;slot<512;slot++)
                for(unsigned bit=0;bit<64;bit++){
                    uint64_t *d=&tables.page[page][slot];
                    *d^=UINT64_C(1)<<bit;
                    CHECK(!p0_pt_verify(&p,pool,final,&tables));
                    *d^=UINT64_C(1)<<bit;++mutations;
                }
        CHECK(p0_pt_verify(&p,pool,final,&tables));
        tables.used++;CHECK(!p0_pt_verify(&p,pool,final,&tables));tables.used--;
        for(unsigned other=0;other<3;other++)if(other!=final)CHECK(!p0_pt_verify(&p,pool,other,&tables));
        printf("MMU audit phase %u: %u bit mutations and orphan/phase refusal PASS\n",final,mutations);
        for(uint64_t va=0x100000;va<0x200000;va+=4096){
            uint64_t d=walk(va,pool.base);
            const struct p0_region_plan *r=NULL;
            for(unsigned i=0;i<P0_REGION_COUNT;i++)
                if(va>=p.region[i].va.base&&va-p.region[i].va.base<p.region[i].va.length)
                    r=&p.region[i];
            if(!r||!r->backing.length){CHECK(!d);++count;continue;}
            CHECK(d!=UINT64_MAX&&(d&3)==3);
            CHECK((d&UINT64_C(0x000000fffffff000))==r->backing.base+va-r->va.base);
            unsigned perm=(final==0||(final==2&&r==&p.region[P0_GENERATED]))?r->initial:r->final;
            CHECK(!!(d&(UINT64_C(1)<<7))==(perm!=P0_RW));
            CHECK(!!(d&(UINT64_C(1)<<53))==(perm!=P0_RX));
            CHECK(d&(UINT64_C(1)<<54));CHECK((d&0x703)==0x703);
            ++count;
        }
    }
    CHECK(p0_pt_build(&p,pool,P0_PT_READY,&ready_tables));
    CHECK(p0_pt_build(&p,pool,P0_PT_EXECUTING,&tables));
    CHECK(ready_tables.used==tables.used);
    unsigned changed=0;
    for(unsigned i=0;i<tables.used;i++)for(unsigned j=0;j<512;j++){
        uint64_t before=ready_tables.page[i][j],after=tables.page[i][j];
        if(before==after)continue;
        CHECK((before^after)==((UINT64_C(1)<<53)|UINT64_C(0x80)));
        CHECK((after&P0_PT_ADDR_MASK)==p.region[P0_GENERATED].backing.base);
        ++changed;
    }
    CHECK(changed==1);
    struct p0_pt_delta d,rev;
    CHECK(p0_pt_plan_delta(&p,pool,P0_PT_READY,P0_PT_EXECUTING,&ready_tables,&tables,&d));
    CHECK(p0_pt_plan_delta(&p,pool,P0_PT_EXECUTING,P0_PT_READY,&tables,&ready_tables,&rev));
    CHECK(d.va==p.region[P0_GENERATED].va.base&&d.before==rev.after&&d.after==rev.before);
    CHECK(d.descriptor_pa==rev.descriptor_pa&&d.descriptor_pa==pool.base+d.page*4096+d.slot*8);
    CHECK(d.before==ready_tables.page[d.page][d.slot]&&d.after==tables.page[d.page][d.slot]);
    struct p0_pt_delta saved=d;
    CHECK(!p0_pt_plan_delta(&p,pool,P0_PT_READY,P0_PT_READY,&ready_tables,&tables,&d));
    CHECK(!p0_pt_plan_delta(&p,pool,P0_PT_STAGING,P0_PT_EXECUTING,&ready_tables,&tables,&d));
    CHECK(!p0_pt_plan_delta(&p,pool,P0_PT_READY,P0_PT_EXECUTING,&tables,&ready_tables,&d));
    CHECK(!p0_pt_plan_delta(&p,pool,P0_PT_READY,P0_PT_EXECUTING,&ready_tables,&tables,NULL));
    for(unsigned bit=0;bit<64;bit++){
        tables.page[saved.page][saved.slot]^=UINT64_C(1)<<bit;
        CHECK(!p0_pt_plan_delta(&p,pool,P0_PT_READY,P0_PT_EXECUTING,&ready_tables,&tables,&d));
        tables.page[saved.page][saved.slot]^=UINT64_C(1)<<bit;
    }
    CHECK(!memcmp(&d,&saved,sizeof d));
    puts("MMU delta: forward/reverse exact leaf, 68 refusals, unchanged output PASS");
    CHECK(!check_transaction(&p,pool,P0_PT_READY,P0_PT_EXECUTING,&ready_tables,&tables));
    CHECK(!check_transaction(&p,pool,P0_PT_EXECUTING,P0_PT_READY,&tables,&ready_tables));
    CHECK(!p0_pt_build(&p,(struct exo_p0_span){pool.base,8192},0,&tables)&&!tables.used);
    CHECK(!p0_pt_build(&p,(struct exo_p0_span){p.region[0].backing.base,4096},0,&tables)&&!tables.used);
    struct p0_image_layout bad=p;bad.region[P0_RODATA].backing.base=p.region[0].backing.base;
    CHECK(!p0_pt_build(&bad,pool,1,&tables)&&!tables.used);
    bad=p;bad.region[P0_GUARD].backing.length=4096;
    CHECK(!p0_pt_build(&bad,pool,1,&tables)&&!tables.used);
    bad=p;bad.region[P0_CODE].final=(enum p0_permission)7;
    CHECK(!p0_pt_build(&bad,pool,1,&tables)&&!tables.used);
    bad=p;bad.region[P0_RODATA].va.base=p.region[0].va.base;
    CHECK(!p0_pt_build(&bad,pool,1,&tables)&&!tables.used);
    printf("MMU offline: %u page-walk checks, 3 tables, 6 invalid plans refused PASS\n",count);
    return 0;
}
static struct p0_prepared_image prepared;
static uint8_t compact[1024*1024];
static int check_preparation(const uint8_t *raw,size_t size){
    struct exo_p0_span va={0x100000,0x100000},back={0x20000000,sizeof compact};
    struct exo_p0_span pool={0x30000000,16*4096};
    struct exo_p0_rw_request ctx={128,16};
    struct exo_p0_elf_plan e;
    CHECK(exo_p0_elf_plan(raw,size,va,4096,&e));
    /* Independent upstream fixed-image geometry must agree with parsed ELF. */
    const struct exo_p0_fixed_image_claim claim={
        {e.segment[0].mapped.base,e.segment[0].bytes,e.segment[0].bytes,e.segment[0].mapped,{0,0}},
        {e.segment[1].mapped.base,e.segment[1].bytes,e.segment[1].bytes,e.segment[1].mapped,{0,0}},
        e.entry};
    CHECK(exo_p0_check_fixed_image_claim(va,4096,claim));
    struct exo_p0_fixed_image_claim bad_claim=claim;
    bad_claim.linked_entry=claim.readonly.linked_address;
    CHECK(!exo_p0_check_fixed_image_claim(va,4096,bad_claim));

    memset(compact,0xa5,sizeof compact);
    CHECK(p0_prepare_image(raw,size,va,back,pool,ctx,8192,compact,sizeof compact,&prepared));
    CHECK(prepared.ready&&p0_pt_verify(&prepared.layout,pool,0,&prepared.tables));
    size_t used=(size_t)prepared.layout.backing_used;
    struct p0_image_layout large,small;
    CHECK(p0_plan_image(raw,size,va,back,4096,ctx,65536,&large));
    CHECK(p0_plan_image(raw,size,va,back,4096,ctx,16384,&small));
    CHECK(large.backing_used-small.backing_used==49152);
    for(unsigned i=0;i<P0_STACK;i++){
        CHECK(large.region[i].va.base==small.region[i].va.base);
        CHECK(large.region[i].va.length==small.region[i].va.length);
        CHECK(large.region[i].backing.base==small.region[i].backing.base);
        CHECK(large.region[i].backing.length==small.region[i].backing.length);
    }
    CHECK(large.region[P0_STACK].va.base==small.region[P0_STACK].va.base);
    CHECK(large.region[P0_STACK].backing.base==small.region[P0_STACK].backing.base);
    CHECK(small.region[P0_STACK].va.length==16384);
    printf("Stack profile geometry: 64KiB=%llu, 16KiB=%llu backing bytes; 49152 saved PASS\n",
        (unsigned long long)large.backing_used,(unsigned long long)small.backing_used);
    for(size_t i=0;i<sizeof compact;i++){
        uint8_t expected=i<used?0:0xa5;
        for(unsigned j=0;j<2;j++){
            uint64_t at=prepared.layout.region[j].backing.base-back.base;
            if(i>=at&&i-at<e.segment[j].bytes)expected=raw[e.segment[j].offset+i-at];
        }
        CHECK(compact[i]==expected);
    }
    memset(compact,0xa5,sizeof compact);
    CHECK(!p0_prepare_image(raw,size,va,back,pool,ctx,8192,compact,used-1,&prepared));
    CHECK(!prepared.ready);
    CHECK(!p0_prepare_image(raw,size,va,back,(struct exo_p0_span){pool.base,4096},ctx,8192,compact,sizeof compact,&prepared));
    CHECK(!prepared.ready);
    CHECK(!p0_prepare_image(raw,size,va,back,(struct exo_p0_span){back.base,4096},ctx,8192,compact,sizeof compact,&prepared));
    CHECK(!prepared.ready);
    CHECK(!p0_prepare_image(raw,size,va,back,pool,ctx,8192,(uint8_t *)raw,size,&prepared));
    for(size_t i=0;i<sizeof compact;i++)CHECK(compact[i]==0xa5);
    printf("Prepared image: %llu compact bytes, verified tables, 4 refusals PASS\n",(unsigned long long)used);
    return 0;
}
static int check_image(const uint8_t *raw,size_t size,uint64_t g){
    struct exo_p0_span va={0x100000,0x100000},back={0x20000000,0x100000};
    struct p0_image_layout p;
    struct exo_p0_rw_request ctx={128,16};
    CHECK(p0_plan_image(raw,size,va,back,g,ctx,8192,&p));
    if(g==4096)CHECK(!check_tables(p));
    if(g==4096)CHECK(!check_preparation(raw,size));
    struct exo_p0_elf_plan elf;
    CHECK(exo_p0_elf_plan(raw,size,va,g,&elf));
    CHECK(p.entry==elf.entry);
    CHECK(p.region[P0_CODE].va.base==elf.segment[0].mapped.base);
    CHECK(p.region[P0_RODATA].va.base==elf.segment[1].mapped.base);
    uint64_t next=back.base;
    for(unsigned i=0;i<P0_REGION_COUNT;i++){
        struct p0_region_plan *r=&p.region[i];
        if(i)CHECK(r->va.base>=p.region[i-1].va.base+p.region[i-1].va.length);
        CHECK(!(r->va.base&(g-1))&&!(r->va.length&(g-1)));
        if(i==P0_GUARD){
            CHECK(r->va.length==g&&!r->backing.length&&!r->initial&&!r->final);continue;
        }
        CHECK(r->backing.base==next&&r->backing.length==r->va.length);
        CHECK(r->initial==P0_RW&&r->final==(i==P0_CODE||i==P0_GENERATED?P0_RX:i==P0_RODATA?P0_R:P0_RW));
        next+=r->backing.length;
    }
    CHECK(next-back.base==p.backing_used);
    CHECK(p.call.workspace.base==p.region[P0_WRITABLE].va.base);
    CHECK(p.call.context.base+ctx.bytes<=p.region[P0_GUARD].va.base);
    struct p0_image_layout saved=p;
    back.length=p.backing_used-g;
    CHECK(!p0_plan_image(raw,size,va,back,g,ctx,8192,&p));
    CHECK(!memcmp(&saved,&p,sizeof p));
    back.length=saved.backing_used;
    va.length=saved.region[P0_STACK].va.base+saved.region[P0_STACK].va.length-va.base-g;
    CHECK(!p0_plan_image(raw,size,va,back,g,ctx,8192,&p));
    CHECK(!memcmp(&saved,&p,sizeof p));
    printf("Image layout granule %llu: %llu backing bytes, fixed VA and unmapped guard PASS\n",
        (unsigned long long)g,(unsigned long long)saved.backing_used);
    return 0;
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
    for(uint64_t g=4096;g<=65536;g*=4)CHECK(!check_image(raw,(size_t)size,g));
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
    fixture();CHECK(!check_image(b,sizeof b,4096));
    if(argc==2)return real_file(argv[1]);
    return argc!=1;
}
