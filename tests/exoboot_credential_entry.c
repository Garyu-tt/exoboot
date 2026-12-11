/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/widgets/credential_entry.h"
static unsigned calls,accept;
static int sink(void *ctx,enum ce_kind kind,const unsigned char *b,unsigned n)
{
    (void)ctx;calls++;
    assert(kind==CE_IPMI_PASSWORD&&n==12);
    for(unsigned i=0;i<n;i++)assert(b[i]=='x');
    return (int)accept;
}
static void wiped(const struct ce_entry *e)
{
    assert(e->phase==CE_IDLE&&!e->kind&&!e->length&&!e->confirmation_length);
    for(unsigned i=0;i<CE_MAX;i++)assert(!e->secret[i]&&!e->confirmation[i]);
}
static void fill(struct ce_entry *e,unsigned n,unsigned char c)
{for(unsigned i=0;i<n;i++)assert(ce_append(e,e->generation,CE_ALL,c));}
static void ready(struct ce_entry *e,uint32_t g)
{
    assert(ce_begin(e,g,CE_IPMI_PASSWORD,CE_ALL));fill(e,12,'x');
    assert(ce_next(e,g,CE_ALL));fill(e,12,'x');assert(ce_next(e,g,CE_ALL));
    assert(e->phase==CE_READY&&!e->confirmation_length);
    for(unsigned i=0;i<CE_MAX;i++)assert(!e->confirmation[i]);
}
int main(void)
{
    unsigned cases=0;
    struct ce_entry e={0};char mask[CE_MAX+1];
    for(unsigned kind=1;kind<=2;kind++){
        for(unsigned g=0;g<64;g++){
            e=(struct ce_entry){0};assert(ce_begin(&e,1,kind,g)==(g==CE_ALL));
            ce_cancel(&e);wiped(&e);cases++;
        }
        for(unsigned c=0;c<256;c++){
            e=(struct ce_entry){0};assert(ce_begin(&e,1,kind,CE_ALL));
            assert(ce_append(&e,1,CE_ALL,c)==(c>=32&&c<=126));
            ce_cancel(&e);wiped(&e);cases++;
        }
        for(unsigned n=0;n<=CE_MAX+1;n++){
            e=(struct ce_entry){0};assert(ce_begin(&e,1,kind,CE_ALL));
            unsigned limit=ce_limit(kind),len=n<limit?n:limit;
            for(unsigned i=0;i<n;i++)assert(ce_append(&e,1,CE_ALL,'x')==(i<limit));
            assert(ce_mask(&e,1,CE_ALL,mask)&&strlen(mask)==len);
            for(unsigned i=0;i<len;i++)assert(mask[i]=='*');
            assert(ce_next(&e,1,CE_ALL)==(len>=ce_minimum(kind)));
            ce_cancel(&e);wiped(&e);cases++;
        }
    }
    for(unsigned phase=CE_ENTRY;phase<=CE_READY;phase++)for(unsigned gates=0;gates<32;gates++){
        e=(struct ce_entry){0};assert(ce_begin(&e,1,CE_IPMI_PASSWORD,CE_ALL));fill(&e,12,'x');
        if(phase>=CE_CONFIRM){assert(ce_next(&e,1,CE_ALL));fill(&e,12,'x');}
        if(phase==CE_READY)assert(ce_next(&e,1,CE_ALL));
        assert(ce_guard(&e,1,gates)==(gates==CE_ALL));
        if(gates!=CE_ALL)wiped(&e);
        ce_cancel(&e);wiped(&e);cases++;
    }
    for(unsigned i=0;i<12;i++){
        e=(struct ce_entry){0};assert(ce_begin(&e,1,CE_IPMI_PASSWORD,CE_ALL));
        fill(&e,12,'x');assert(ce_next(&e,1,CE_ALL));
        for(unsigned j=0;j<12;j++)fill(&e,1,i==j?'y':'x');
        assert(!ce_next(&e,1,CE_ALL));wiped(&e);cases++;
    }
    e=(struct ce_entry){0};assert(ce_begin(&e,1,CE_IPMI_PASSWORD,CE_ALL));fill(&e,12,'x');
    assert(ce_next(&e,1,CE_ALL));fill(&e,11,'x');assert(!ce_next(&e,1,CE_ALL));wiped(&e);cases++;
    assert(ce_begin(&e,2,CE_WLAN_PASSPHRASE,CE_ALL));fill(&e,9,'x');
    assert(ce_backspace(&e,2,CE_ALL)&&e.length==8&&!e.secret[8]);
    assert(ce_clear(&e,2,CE_ALL)&&!e.length);for(unsigned i=0;i<CE_MAX;i++)assert(!e.secret[i]);
    ce_cancel(&e);wiped(&e);cases++;
    for(unsigned i=0;i<2;i++){
        ready(&e,3+i);accept=i;assert(!ce_deliver(&e,2,CE_ALL,sink,NULL));
        assert(e.phase==CE_READY&&!ce_begin(&e,10,CE_IPMI_PASSWORD,CE_ALL));
        assert(ce_deliver(&e,3+i,CE_ALL,sink,NULL)==(int)i);wiped(&e);
        assert(!ce_deliver(&e,3+i,CE_ALL,sink,NULL)&&!ce_begin(&e,3+i,CE_IPMI_PASSWORD,CE_ALL));cases++;
    }
    assert(calls==2);ready(&e,5);assert(!ce_deliver(&e,5,CE_ALL,NULL,NULL));wiped(&e);cases++;
    ready(&e,6);assert(!ce_deliver(&e,6,CE_ALL&~CE_CAPTURE_QUIESCED,sink,NULL));wiped(&e);assert(calls==2);cases++;
    for(unsigned action=0;action<7;action++){
        e=(struct ce_entry){0};assert(ce_begin(&e,1,CE_IPMI_PASSWORD,CE_ALL));fill(&e,12,'x');
        unsigned gates=CE_ALL&~CE_REMOTE_INPUT_QUIESCED;
        switch(action){
        case 0:assert(!ce_append(&e,1,gates,'x'));break;
        case 1:assert(!ce_backspace(&e,1,gates));break;
        case 2:assert(!ce_clear(&e,1,gates));break;
        case 3:assert(!ce_mask(&e,1,gates,mask)&&!mask[0]);break;
        case 4:assert(!ce_next(&e,1,gates));break;
        case 5:assert(!ce_deliver(&e,1,gates,sink,NULL));break;
        default:assert(!ce_guard(&e,1,gates));break;
        }
        wiped(&e);cases++;
    }
    e=(struct ce_entry){0};assert(ce_begin(&e,1,CE_IPMI_PASSWORD,CE_ALL));
    fill(&e,64,'x');assert(ce_next(&e,1,CE_ALL));fill(&e,64,'x');
    assert(ce_backspace(&e,1,CE_ALL)&&!e.confirmation[63]);
    assert(ce_clear(&e,1,CE_ALL)&&!e.confirmation_length);
    for(unsigned i=0;i<CE_MAX;i++)assert(!e.confirmation[i]);
    fill(&e,64,'x');assert(ce_next(&e,1,CE_ALL));
    ce_cancel(&e);wiped(&e);cases++;
    assert(!ce_begin(&e,1,CE_IPMI_PASSWORD,CE_ALL));
    assert(ce_begin(&e,UINT32_MAX,CE_WLAN_PASSPHRASE,CE_ALL));ce_cancel(&e);
    assert(!ce_begin(&e,1,CE_WLAN_PASSPHRASE,CE_ALL));cases++;
    printf("Credential entry model: %u cases PASS\n",cases);
}
