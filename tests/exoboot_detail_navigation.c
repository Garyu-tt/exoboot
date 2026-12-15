/* SPDX-License-Identifier: GPL-2.0-only
 * Compile the actual GUI detail stack and sidebar handler against a
 * minimal LVGL lifecycle model; no real rendering or device I/O. */
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/widgets/wlan_keyboard.h"
#include "../nyx/nyx_gui/frontend/widgets/ipmi_settings.h"
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft.h"
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_add.h"
#include "../nyx/nyx_gui/frontend/widgets/wlan_draft_scan.h"
typedef enum { LV_RES_OK, LV_RES_INV } lv_res_t;
typedef enum { LV_SIGNAL_TEST, LV_SIGNAL_CLEANUP } lv_signal_t;
typedef struct obj lv_obj_t;
typedef lv_res_t (*lv_signal_func_t)(lv_obj_t *,lv_signal_t,void *);
typedef lv_res_t (*lv_action_t)(lv_obj_t *);
typedef struct { unsigned idx; } lv_btn_ext_t;
typedef struct { int x1,x2,y1,y2; } lv_area_t;
struct obj {
    unsigned live,enabled;
    int width,height,x,y;
    lv_obj_t *back,*owner;
    lv_signal_func_t signal;
    lv_action_t action;
    lv_btn_ext_t ext;
};
static lv_obj_t pool[64],*close_btn,*exo_tabview;
static unsigned used,signals,cleanups,tab,tab_changes,occluded;
#include "../nyx/nyx_gui/frontend/registry/root_routes.h"
#include "../nyx/nyx_gui/frontend/widgets/viewport.h"
#define LV_BTN_ACTION_CLICK 0
static lv_res_t normal_signal(lv_obj_t *obj,lv_signal_t sign,void *p)
{
    (void)obj;(void)p;signals++;
    if(sign==LV_SIGNAL_CLEANUP)cleanups++;
    return LV_RES_OK;
}
static lv_res_t close_window(lv_obj_t *btn)
{
    lv_obj_t *w=btn->owner;
    assert(w->live&&btn->live);
    close_btn=NULL;
    w->signal(w,LV_SIGNAL_CLEANUP,NULL);
    w->live=btn->live=0;
    return LV_RES_INV;
}
static lv_obj_t *nyx_create_standard_window(const char *title,lv_action_t action)
{
    (void)title;assert(used+2<=64);
    lv_obj_t *w=&pool[used++],*b=&pool[used++];
    *w=(lv_obj_t){.live=1,.width=1280,.height=720,.back=b,.signal=normal_signal};
    *b=(lv_obj_t){.live=1,.enabled=1,.owner=w,.action=action?action:close_window};
    close_btn=b;return w;
}
static void lv_obj_set_size(lv_obj_t *w,int x,int y){w->width=x;w->height=y;}
static void lv_obj_set_pos(lv_obj_t *w,int x,int y){w->x=x;w->y=y;}
static lv_signal_func_t lv_obj_get_signal_func(lv_obj_t *w){return w->signal;}
static void lv_obj_set_signal_func(lv_obj_t *w,lv_signal_func_t s){w->signal=s;}
static void *lv_obj_get_ext_attr(lv_obj_t *w){return &w->ext;}
static lv_obj_t *_exo_find_live(lv_obj_t *w,lv_obj_t *b){return w->live&&w->back==b&&b->live?b:NULL;}
static bool _exo_selectable(lv_obj_t *b){return b&&b->enabled&&b->action;}
static void lv_obj_get_coords(lv_obj_t *w,lv_area_t *a){(void)w;*a=(lv_area_t){0};}
static lv_obj_t *_exo_live_hit(int x,int y);
static lv_action_t lv_btn_get_action(lv_obj_t *b,int a){(void)a;return b->action;}
static void lv_tabview_set_tab_act(lv_obj_t *w,unsigned p,bool a){(void)w;(void)a;tab=p;tab_changes++;}
#include "exo_detail_under_test.inc"
static lv_obj_t *_exo_live_hit(int x,int y)
{
    (void)x;(void)y;
    return occluded?NULL:_exo_detail_back_target();
}
static lv_res_t refresh(lv_obj_t *btn)
{
    close_window(btn);
    exo_create_detail_window("refresh",NULL);
    return LV_RES_INV;
}
static void reset(void)
{
    assert(!exo_detail_count);
    used=signals=cleanups=tab=tab_changes=occluded=0;close_btn=NULL;
}
static void remove_direct(lv_obj_t *w)
{
    assert(w->live);
    assert(w->signal(w,LV_SIGNAL_CLEANUP,NULL)==LV_RES_OK);
    w->live=w->back->live=0;
}
int main(void)
{
    unsigned permutations=0;
    for(unsigned a=0;a<4;a++)for(unsigned b=0;b<4;b++)
    for(unsigned c=0;c<4;c++)for(unsigned d=0;d<4;d++){
        if(a==b||a==c||a==d||b==c||b==d||c==d)continue;
        reset();
        lv_obj_t *w[4];bool live[4]={true,true,true,true};
        for(unsigned i=0;i<4;i++){
            w[i]=exo_create_detail_window("detail",NULL);
            assert(w[i]->width==EXO_VIEW_W&&w[i]->height==EXO_VIEW_H&&w[i]->x==EXO_RAIL_W&&w[i]->y==EXO_HEADER_H);
            assert(w[i]->signal(w[i],LV_SIGNAL_TEST,NULL)==LV_RES_OK);
        }
        unsigned order[4]={a,b,c,d};
        for(unsigned i=0;i<4;i++){
            live[order[i]]=false;remove_direct(w[order[i]]);
            int top=3;while(top>=0&&!live[top])top--;
            assert(_exo_detail_window_target()==(top>=0?w[top]:NULL));
            assert(_exo_detail_back_target()==(top>=0?w[top]->back:NULL));
            assert(exo_detail_count==3-i);
        }
        assert(signals==8&&cleanups==4);permutations++;
    }
    reset();
    lv_obj_t route={.ext={3}};
    lv_obj_t *parent=exo_create_detail_window("parent",NULL);
    lv_obj_t *child=exo_create_detail_window("child",NULL);
    lv_obj_set_size(child,1280,720);
    lv_obj_set_pos(child,0,0);
    child->back->enabled=0;
    _exo_sidebar_route(&route);assert(exo_detail_count==2&&!tab_changes);
    exo_detail_restore_viewport(child);
    assert(child->width==EXO_VIEW_W&&child->height==EXO_VIEW_H&&child->x==EXO_RAIL_W&&child->y==EXO_HEADER_H);
    assert(_exo_detail_window_target()==child&&exo_detail_count==2);
    child->back->enabled=1;occluded=1;
    _exo_sidebar_route(&route);assert(exo_detail_count==2&&!tab_changes);
    occluded=0;
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab==3&&tab_changes==1);
    assert(!parent->live&&!child->live);
    reset();
    child=exo_create_detail_window("refresh",refresh);
    _exo_sidebar_route(&route);assert(exo_detail_count==1&&!tab_changes&&!child->live);
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab_changes==1);
    reset();
    for(unsigned i=0;i<EXO_DETAIL_LIMIT;i++)exo_create_detail_window("depth",NULL);
    lv_obj_t *overflow=exo_create_detail_window("overflow",NULL);
    assert(overflow->width==1280&&overflow->signal==normal_signal&&exo_detail_count==EXO_DETAIL_LIMIT);
    exo_detail_restore_viewport(overflow);
    assert(overflow->width==1280&&overflow->height==720&&exo_detail_count==EXO_DETAIL_LIMIT);
    close_window(overflow->back);
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab_changes==1);
    reset();
    child=exo_create_detail_window("draft",NULL);wlan_draft_win=child;
    struct wp_list list={0};assert(wd_begin(&wlan_draft,&list));
    wlan_draft_title=wlan_draft_meta=wlan_draft_status=child;
    wlan_draft_buttons[0]=child;
    remove_direct(child);
    assert(!wlan_draft_win&&!wlan_draft.active&&!wlan_draft_title&&!wlan_draft_buttons[0]);
    reset();
    route.ext.idx=EXO_PAGE_COUNT;
    _exo_sidebar_route(&route);assert(!tab_changes);
    route.ext.idx=~0u;
    _exo_sidebar_route(&route);assert(!tab_changes);
    for(unsigned root=EXO_ROOT_HOME;root<EXO_PAGE_COUNT;root++){
        route.ext.idx=root;
        _exo_sidebar_route(&route);
        assert(tab==root&&tab_changes==root-EXO_ROOT_HOME+1);
    }
    printf("Detail navigation: %u cleanup permutations, modal/disabled/refresh/overflow/viewport/invalid route PASS\n",permutations);
}
