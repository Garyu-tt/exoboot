/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_SHELL_H
#define EXO_ZEPHYR_SHELL_H
#include <stddef.h>
#include <string.h>

enum { EXO_ZS_SECTIONS=5, EXO_ZS_MAX_MODULES=16, EXO_ZS_MAX_LEAVES=32 };
/* The shell knows neither hardware nor provider capabilities. A native
 * adapter resolves opaque action IDs. Each folder owns its leaf list.
 * Registered descriptors have static lifetime; no dynamic loading. */
struct exo_zs_leaf { const char *title; unsigned action; };
struct exo_zs_section {
    const char *title;
    const struct exo_zs_leaf *leaves;
    unsigned count;
};
struct exo_zs_module {
    const char *key,*title;
    struct exo_zs_section sections[EXO_ZS_SECTIONS];
};
struct exo_zs_registry {
    const struct exo_zs_module *modules[EXO_ZS_MAX_MODULES];
    unsigned count;
};
struct exo_zs_nav { unsigned module,section; };
#define EXO_ZS_NONE (~0u)
static inline int exo_zs_register(struct exo_zs_registry *r,const struct exo_zs_module *m)
{
    if(!r||!m||r->count>=EXO_ZS_MAX_MODULES||!m->key||!*m->key||
       !m->title||!*m->title)return -1;
    for(unsigned i=0;i<r->count;++i)
        if(!strcmp(r->modules[i]->key,m->key))return -1;
    for(unsigned i=0;i<EXO_ZS_SECTIONS;++i){
        const struct exo_zs_section *s=&m->sections[i];
        if(!s->title||!*s->title||s->count>EXO_ZS_MAX_LEAVES||
           (s->count&&!s->leaves))return -1;
        for(unsigned j=0;j<i;++j)
            if(!strcmp(s->title,m->sections[j].title))return -1;
        for(unsigned j=0;j<s->count;++j)
            if(!s->leaves[j].title||!*s->leaves[j].title)return -1;
    }
    r->modules[r->count++]=m;return 0;
}
static inline void exo_zs_reset(struct exo_zs_nav *n)
{*n=(struct exo_zs_nav){EXO_ZS_NONE,EXO_ZS_NONE};}
static inline int exo_zs_select(const struct exo_zs_registry *r,struct exo_zs_nav *n,unsigned id)
{
    if(!r||!n||id>=r->count)return -1;
    n->module=id;n->section=EXO_ZS_NONE;return 0;
}
static inline int exo_zs_folder(const struct exo_zs_registry *r,struct exo_zs_nav *n,unsigned id)
{
    if(!r||!n||n->module>=r->count||id>=EXO_ZS_SECTIONS)return -1;
    n->section=id;return 0;
}
static inline void exo_zs_back(struct exo_zs_nav *n)
{
    if(n->section!=EXO_ZS_NONE)n->section=EXO_ZS_NONE;
    else exo_zs_reset(n);
}
/* Physical display coordinates, no change to the underlying viewport. */
struct exo_zs_rect { unsigned x,y,width,height; };
static inline unsigned exo_zs_rail_width(unsigned width){return width/3;}
static inline struct exo_zs_rect exo_zs_overlay_rect(unsigned width,unsigned height)
{
    unsigned drawer=exo_zs_rail_width(width);
    return (struct exo_zs_rect){width-drawer,0,drawer,height};
}
#endif
