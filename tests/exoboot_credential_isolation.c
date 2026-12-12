/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/credential_isolation.h"
static unsigned calls;
static int consume(void *ctx,enum ce_kind kind,const unsigned char *p,unsigned n)
{
    (void)ctx;assert(kind==CE_WLAN_PASSPHRASE&&n==8);
    for(unsigned i=0;i<n;i++)assert(p[i]=='x');
    calls++;return 1;
}
static void begin(struct ci_session *s)
{assert(ci_begin(s,1,1)&&!ci_public(s));}
static void enter(struct ci_session *s)
{begin(s);assert(ci_enter(s,1,CE_WLAN_PASSPHRASE,CI_DRAIN_ALL,1));}
static void wiped(struct ci_session *s)
{
    assert(s->editor.phase==CE_IDLE);
    for(unsigned i=0;i<CE_MAX;i++)assert(!s->editor.secret[i]&&!s->editor.confirmation[i]);
}
int main(void)
{
    unsigned cases=0;
    for(unsigned flags=0;flags<1024;flags++){
        struct ci_session s={0};begin(&s);
        assert(ci_enter(&s,1,CE_WLAN_PASSPHRASE,flags,1)==(flags==CI_DRAIN_ALL));
        assert(!ci_public(&s));ci_abort(&s,1);
        assert(ci_restore(&s,1,flags)==(flags==CI_RESTORE_ALL));wiped(&s);cases++;
    }
    for(unsigned flags=0;flags<256;flags++){
        struct ci_session s={0};enter(&s);
        assert(ci_key(&s,1,CI_DRAIN_ALL,1,'x'));
        assert(ci_check(&s,1,flags,1)==(flags==CI_DRAIN_ALL));
        if(flags!=CI_DRAIN_ALL){assert(s.phase==CI_RESTORE);wiped(&s);}
        assert(!ci_public(&s));cases++;
    }
    struct ci_session s={0};
    assert(!ci_begin(&s,1,0)&&ci_public(&s));enter(&s);
    assert(!ci_key(&s,2,CI_DRAIN_ALL,1,'x')&&!s.editor.length);
    assert(!ci_restore(&s,1,CI_RESTORE_ALL));
    for(unsigned pass=0;pass<2;pass++){
        for(unsigned i=0;i<8;i++)assert(ci_key(&s,1,CI_DRAIN_ALL,1,'x'));
        assert(ci_next(&s,1,CI_DRAIN_ALL,1));
    }
    assert(ci_submit(&s,1,CI_DRAIN_ALL,1,consume,NULL)&&calls==1);
    assert(s.phase==CI_RESTORE&&!ci_public(&s));wiped(&s);
    assert(!ci_submit(&s,1,CI_DRAIN_ALL,1,consume,NULL));
    assert(!ci_restore(&s,2,CI_RESTORE_ALL));
    assert(ci_restore(&s,1,CI_RESTORE_ALL)&&ci_public(&s));
    assert(!ci_begin(&s,1,1)&&ci_begin(&s,2,1));
    assert(!ci_enter(&s,2,CE_IPMI_PASSWORD,CI_DRAIN_ALL,0));
    assert(ci_enter(&s,2,CE_IPMI_PASSWORD,CI_DRAIN_ALL,1));
    assert(!ci_check(&s,2,CI_DRAIN_ALL,0)&&s.phase==CI_RESTORE);wiped(&s);
    assert(ci_restore(&s,2,CI_RESTORE_ALL));cases++;
    s=(struct ci_session){0};enter(&s);
    for(unsigned i=0;i<8;i++)assert(ci_key(&s,1,CI_DRAIN_ALL,1,'x'));
    assert(ci_next(&s,1,CI_DRAIN_ALL,1));
    for(unsigned i=0;i<8;i++)assert(ci_key(&s,1,CI_DRAIN_ALL,1,'y'));
    assert(!ci_next(&s,1,CI_DRAIN_ALL,1)&&s.phase==CI_RESTORE);
    wiped(&s);assert(!ci_public(&s));cases++;
    printf("Credential isolation model: %u cases PASS\n",cases);
}
