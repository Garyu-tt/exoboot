/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bdk/storage/sd_identity.h"
#include "../bdk/storage/storage_owner.h"
int main(void)
{
    unsigned cases=0;
    const uint8_t cid[16]={1,2,3,4};
    for(unsigned bit=0;bit<128;bit++){
        struct sd_identity_state s={0};struct sd_identity id={0};
        uint8_t changed[16];memcpy(changed,cid,16);
        changed[bit/8]^=(uint8_t)(1u<<(bit%8));
        assert(sdi_init(&s,cid,1024)&&sdi_snapshot(&s,&id));
        assert(!sdi_observe(&s,1,1,changed,1024));
        assert(!sdi_matches(&s,&id)&&!sdi_observe(&s,1,1,cid,1024));
        assert(sdi_init(&s,cid,1024)&&!sdi_matches(&s,&id));cases++;
    }
    for(int p=-1;p<=2;p++)for(int i=-1;i<=2;i++)
    for(unsigned c=0;c<3;c++)for(unsigned n=0;n<3;n++){
        struct sd_identity_state s={0};struct sd_identity id={0};
        uint8_t other[16]={99};
        assert(sdi_init(&s,cid,1024)&&sdi_snapshot(&s,&id));
        int ok=p==1&&i==1&&c==0&&n==0;
        assert(sdi_observe(&s,p,i,c==0?cid:c==1?other:NULL,n==0?1024:n==1?0:2048)==ok);
        assert(sdi_matches(&s,&id)==ok);cases++;
    }
    struct sd_identity_state s={0};
    struct sd_identity id={0},out={.epoch=99};
    uint8_t zero[16]={0};
    assert(!sdi_snapshot(&s,&out)&&out.epoch==99);
    assert(!sdi_init(&s,zero,1024)&&!sdi_init(&s,cid,0)&&!sdi_init(&s,NULL,1024));cases++;
    for(unsigned k=0;k<1024;k++){
        assert(sdi_init(&s,cid,1024)&&sdi_snapshot(&s,&out));
        assert(!sdi_matches(&s,&id)&&out.epoch==k+1);
        id=out;sdi_invalidate(&s);assert(!sdi_snapshot(&s,&out)&&!sdi_matches(&s,&id));cases++;
    }
    s.current.epoch=UINT64_MAX-1;
    assert(sdi_init(&s,cid,1024)&&sdi_snapshot(&s,&id)&&id.epoch==UINT64_MAX);
    assert(!sdi_init(&s,cid,1024)&&!sdi_matches(&s,&id));cases++;
    /* Supervisor can quarantine the ownership model when identity is lost. */
    struct so_medium m={0};struct so_ticket t={0};
    assert(so_claim(&m,SO_FAT,3,SO_READY,&t));
    assert(!sdi_matches(&s,&id));so_removed(&m);
    assert(!so_begin(&m,&t,SO_READ)&&!so_claim(&m,SO_USB,1,SO_READY,&t));cases++;
    printf("SD session identity: %u cases PASS\n",cases);
}
