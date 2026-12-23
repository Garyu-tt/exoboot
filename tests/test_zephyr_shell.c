/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/registry/zephyr_builtins.h"
int main(void)
{
    struct exo_zs_registry r={0};struct exo_zs_nav n;
    exo_zs_reset(&n);assert(n.module==EXO_ZS_NONE&&n.section==EXO_ZS_NONE);
    assert(!exo_zs_register_native(&r)&&r.count==5);
    assert(exo_zs_register(&r,&zmedia)==-1);
    assert(exo_zs_folder(&r,&n,0)==-1);
    for(unsigned i=0;i<r.count;++i){
        assert(!exo_zs_select(&r,&n,i)&&n.section==EXO_ZS_NONE);
        for(unsigned j=0;j<EXO_ZS_SECTIONS;++j){
            assert(!exo_zs_folder(&r,&n,j)&&n.section==j);
            const struct exo_zs_section *s=&r.modules[i]->sections[j];
            assert(s->title&&*s->title);
            for(unsigned k=0;k<s->count;++k)assert(s->leaves[k].action<=EXO_ZA_NONE);
            exo_zs_back(&n);assert(n.module==i&&n.section==EXO_ZS_NONE);
        }
        assert(exo_zs_folder(&r,&n,5)==-1);
    }
    struct exo_zs_module incomplete={"bad","Bad",{{"only",NULL,0}}};
    assert(exo_zs_register(&r,&incomplete)==-1);
    struct exo_zs_module extra=zsystem;extra.key="sixth";
    assert(!exo_zs_register(&r,&extra)&&r.count==6);
    assert(exo_zs_select(&r,&n,6)==-1);
    exo_zs_back(&n);assert(n.module==EXO_ZS_NONE);
    assert(exo_zs_rail_width(1020)==340&&exo_zs_rail_width(1280)==426);
    for(unsigned w=1;w<=4096;++w){
        struct exo_zs_rect g=exo_zs_overlay_rect(w,720);
        assert(g.width==w/3&&g.x+g.width==w&&g.y==0&&g.height==720);
    }
    struct exo_zs_rect g=exo_zs_overlay_rect(1280,720);
    assert(g.x==854&&g.width==426);
    puts("ZEPHYR shell: PASS");return 0;
}
