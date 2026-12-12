#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/nyx_ab_select.h"
static struct ab_state records[2];
static unsigned valid_images,reads,releases,commits,fail_commit,commit_unknown;
static unsigned handles[2];
static int load(struct ab_state out[2]){
    memcpy(out,records,sizeof records);return ab_latest(&out[0],&out[1]);
}
static void *read_image(unsigned slot,const uint8_t *digest){
    assert(slot<2);++reads;
    return (valid_images&(1u<<slot))&&digest[0]==slot+1?&handles[slot]:NULL;
}
static void release(void *p){assert(p==&handles[0]||p==&handles[1]);++releases;}
static int commit(unsigned i,const struct ab_state *before,const struct ab_state *next){
    assert(i<2&&!memcmp(before,&records[i],sizeof *before));++commits;
    if(!fail_commit||commit_unknown)records[1-i]=*next;
    return !fail_commit;
}
static const struct ab_boot_ops ops={load,read_image,release,commit};
static void setup(unsigned good){
    memset(records,0,sizeof records);
    struct ab_state *s=&records[0];s->magic=AB_MAGIC;s->seq=1;s->good=good;s->trial=AB_NONE;
    s->digest[good][0]=good+1;s->checksum=ab_checksum(s);
    uint8_t digest[32]={0};digest[0]=2-good;
    assert(ab_arm(&records[1],s,digest));
    valid_images=3;reads=releases=commits=fail_commit=commit_unknown=0;
}
static unsigned boot(struct ab_state *h){
    unsigned slot=77;void *p=ab_boot_select(&ops,h,&slot);
    if(!p){assert(slot==AB_NONE&&!ab_valid(h));return AB_NONE;}
    assert(slot<2&&p==&handles[slot]);return slot;
}
int main(void){
    struct ab_state h,next;
    for(unsigned good=0;good<2;good++){
        setup(good);
        assert(boot(&h)==1-good&&h.tries==1&&h.seq==3);
        assert(boot(&h)==1-good&&h.tries==0&&h.seq==4);
        assert(boot(&h)==good&&!ab_valid(&h)&&commits==3);
        int j=ab_latest(&records[0],&records[1]);
        assert(records[j].seq==5&&records[j].trial==AB_NONE);
        assert(boot(&h)==good&&commits==3);
        setup(good);assert(boot(&h)==1-good);
        j=ab_latest(&records[0],&records[1]);assert(ab_confirm(&next,&records[j],&h));
        assert(commit(j,&records[j],&next));assert(boot(&h)==1-good&&!ab_valid(&h));
        setup(good);valid_images=1u<<good;
        assert(boot(&h)==good&&commits==1&&reads==2);
        setup(good);valid_images=1u<<(1-good);
        assert(boot(&h)==AB_NONE&&commits==0&&reads==1);
        for(unsigned unknown=0;unknown<2;unknown++){
            setup(good);fail_commit=1;commit_unknown=unknown;
            assert(boot(&h)==good&&!ab_valid(&h)&&commits==1&&releases==1);
            fail_commit=0;
            assert(boot(&h)==1-good&&h.tries==1-unknown);
        }
        setup(good);records[0]=records[1];
        assert(boot(&h)==AB_NONE&&!commits&&!reads);
    }
    puts("A/B actual boot selector: both directions, two unconfirmed boots, rollback, corrupt images, ambiguous commit PASS");
}
