/* SPDX-License-Identifier: GPL-2.0-only
 * Compile the actual GUI detail stack, admission hook and sidebar handler
 * against an LVGL lifecycle model; no real rendering or device I/O.
 * The shared presenter is a recording boundary mock, not a second router. */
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
#include "../exoboot/interface/core.h"
typedef enum { LV_RES_OK, LV_RES_INV } lv_res_t;
typedef enum { LV_SIGNAL_TEST, LV_SIGNAL_CLEANUP } lv_signal_t;
typedef struct obj lv_obj_t;
typedef lv_res_t (*lv_signal_func_t)(lv_obj_t *,lv_signal_t,void *);
typedef lv_res_t (*lv_action_t)(lv_obj_t *);
typedef struct { unsigned idx; } lv_btn_ext_t;
typedef struct { int x1,x2,y1,y2; } lv_area_t;
struct obj {
    unsigned live,enabled;
    int width,height,x,y,scroll_width;
    bool fit_x,fit_y;
    lv_obj_t *back,*content,*owner;
    lv_signal_func_t signal;
    lv_action_t action;
    lv_btn_ext_t ext;
};
static lv_obj_t pool[64],tabs,*close_btn,*exo_tabview;
static unsigned used,signals,cleanups,theme_cleanups,geometry_writes;
static unsigned tab,tab_changes,occluded,shared_calls;
static unsigned shared_pages[32],shared_completed;
static bool shared_active,shared_reject,do_auto_reload;
static exui_rect shared_bounds;
#include "../nyx/nyx_gui/frontend/registry/root_routes.h"
#include "../nyx/nyx_gui/frontend/widgets/viewport.h"
#define LV_BTN_ACTION_CLICK 0
static bool _exo_shared_navigation_admit(void);
static void exo_theme_editor_cleanup(lv_obj_t *obj);
static lv_res_t normal_signal(lv_obj_t *obj,lv_signal_t sign,void *p)
{
    (void)p;assert(obj->live);signals++;
    if(sign==LV_SIGNAL_CLEANUP){
        assert(!obj->back->live&&!obj->content->live);
        cleanups++;
    }
    return LV_RES_OK;
}
static void destroy_window(lv_obj_t *w)
{
    assert(w->live&&w->back->live&&w->content->live);
    /* LVGL retires children before delivering parent CLEANUP. */
    w->back->live=w->content->live=0;
    assert(w->signal(w,LV_SIGNAL_CLEANUP,NULL)==LV_RES_OK);
    w->live=0;
}
static lv_res_t close_window(lv_obj_t *btn)
{
    assert(btn&&btn->live);
    close_btn=NULL;
    destroy_window(btn->owner);
    return LV_RES_INV;
}
static lv_obj_t *nyx_create_standard_window(const char *title,lv_action_t action)
{
    (void)title;assert(used+3<=64);
    lv_obj_t *w=&pool[used++],*b=&pool[used++],*content=&pool[used++];
    *w=(lv_obj_t){.live=1,.width=1280,.height=720,.back=b,.content=content,.signal=normal_signal};
    *b=(lv_obj_t){.live=1,.enabled=1,.owner=w,.action=action?action:close_window};
    *content=(lv_obj_t){.live=1,.owner=w,.fit_x=true,.fit_y=true};
    close_btn=b;return w;
}
static void lv_obj_set_size(lv_obj_t *w,int x,int y)
{assert(w&&w->live);geometry_writes++;w->width=x;w->height=y;}
static void lv_obj_set_pos(lv_obj_t *w,int x,int y)
{assert(w&&w->live);geometry_writes++;w->x=x;w->y=y;}
static lv_signal_func_t lv_obj_get_signal_func(lv_obj_t *w)
{assert(w&&w->live);return w->signal;}
static void lv_obj_set_signal_func(lv_obj_t *w,lv_signal_func_t s)
{assert(w&&w->live);w->signal=s;}
static void *lv_obj_get_ext_attr(lv_obj_t *w){return &w->ext;}
static lv_obj_t *lv_win_get_content(lv_obj_t *w)
{assert(w&&w->live&&w->content&&w->content->live);return w->content;}
static void lv_page_set_scrl_fit(lv_obj_t *p,bool x,bool y)
{assert(p&&p->live);p->fit_x=x;p->fit_y=y;}
static void lv_page_set_scrl_width(lv_obj_t *p,int width)
{assert(p&&p->live);p->scroll_width=width;}
static lv_obj_t *_exo_find_live(lv_obj_t *w,lv_obj_t *b)
{return w&&w->live&&b&&w->back==b&&b->live?b:NULL;}
static bool _exo_selectable(lv_obj_t *b){return b&&b->live&&b->enabled&&b->action;}
static void lv_obj_get_coords(lv_obj_t *w,lv_area_t *a)
{assert(w&&w->live);*a=(lv_area_t){0};}
static lv_obj_t *_exo_live_hit(int x,int y);
static lv_action_t lv_btn_get_action(lv_obj_t *b,int a)
{(void)a;assert(b&&b->live);return b->action;}
static void lv_tabview_set_tab_act(lv_obj_t *w,unsigned p,bool a)
{(void)a;assert(w==exo_tabview&&w->live&&p<EXO_PAGE_COUNT);tab=p;tab_changes++;}
static bool exo_shared_nav_active(void){return shared_active;}
static exui_rect exo_shared_nav_detail_bounds(void){return shared_bounds;}
static bool exo_shared_nav_open_legacy(unsigned page)
{
    shared_calls++;
    /* Model the presenter's admission/delegation boundary, not its rendering.
     * Both active and fallback paths must run the actual GUI admission hook. */
    if(shared_reject||!_exo_shared_navigation_admit())return false;
    assert(page<EXO_PAGE_COUNT&&shared_completed<32);
    shared_pages[shared_completed++]=page;
    lv_tabview_set_tab_act(exo_tabview,page,false);
    return true;
}
#include "exo_detail_under_test.inc"
static lv_obj_t *_exo_live_hit(int x,int y)
{
    (void)x;(void)y;
    return occluded?NULL:_exo_detail_back_target();
}
static void exo_theme_editor_cleanup(lv_obj_t *obj)
{
    assert(obj->live&&!obj->back->live&&!obj->content->live);
    assert(close_btn!=obj->back);
    theme_cleanups++;
    for(unsigned i=0;i<exo_detail_count;i++)assert(exo_details[i].win!=obj);
    /* A synchronous theme cancellation may enumerate/resize surviving views.
     * The dying view must already be absent, including from restore lookup. */
    unsigned before=geometry_writes;
    exo_detail_restore_viewport(obj);
    assert(geometry_writes==before);
    for(unsigned i=0;i<exo_detail_count;i++){
        assert(lv_win_get_content(exo_details[i].win)->live);
        exo_detail_restore_viewport(exo_details[i].win);
    }
}
static lv_res_t refresh(lv_obj_t *btn)
{
    close_window(btn);
    exo_create_detail_window("refresh",NULL);
    return LV_RES_INV;
}
static lv_res_t stalled(lv_obj_t *btn){assert(btn->live);return LV_RES_OK;}
static void reset(bool active)
{
    assert(!exo_detail_count);
    for(unsigned i=0;i<used;i++)assert(!pool[i].live);
    for(unsigned i=0;i<EXO_DETAIL_LIMIT;i++)
        assert(!exo_details[i].win&&!exo_details[i].back&&!exo_details[i].signal);
    used=signals=cleanups=theme_cleanups=geometry_writes=0;
    tab=tab_changes=occluded=shared_calls=shared_completed=0;close_btn=NULL;
    memset(shared_pages,0,sizeof shared_pages);
    tabs=(lv_obj_t){.live=1};exo_tabview=&tabs;
    shared_active=active;shared_reject=do_auto_reload=false;
    /* Contract supplied by the shared presenter for its three-column view. */
    shared_bounds=(exui_rect){384,32,896,688};
}
static void assert_viewport(lv_obj_t *w)
{
    exui_rect area=shared_active?shared_bounds:
        (exui_rect){EXO_RAIL_W,EXO_HEADER_H,EXO_VIEW_W,EXO_VIEW_H};
    assert(w->width==(int)area.width&&w->height==(int)area.height);
    assert(w->x==(int)area.x&&w->y==(int)area.y);
}
static unsigned cleanup_permutations(bool active)
{
    unsigned permutations=0;
    for(unsigned a=0;a<4;a++)for(unsigned b=0;b<4;b++)
    for(unsigned c=0;c<4;c++)for(unsigned d=0;d<4;d++){
        if(a==b||a==c||a==d||b==c||b==d||c==d)continue;
        reset(active);
        lv_obj_t *w[4];bool live[4]={true,true,true,true};
        for(unsigned i=0;i<4;i++){
            w[i]=exo_create_detail_window("detail",NULL);assert_viewport(w[i]);
            assert(w[i]->signal(w[i],LV_SIGNAL_TEST,NULL)==LV_RES_OK);
        }
        unsigned order[4]={a,b,c,d};
        for(unsigned i=0;i<4;i++){
            live[order[i]]=false;destroy_window(w[order[i]]);
            int top=3;while(top>=0&&!live[top])top--;
            assert(_exo_detail_window_target()==(top>=0?w[top]:NULL));
            assert(_exo_detail_back_target()==(top>=0?w[top]->back:NULL));
            assert(exo_detail_count==3-i);
        }
        assert(signals==8&&cleanups==4&&theme_cleanups==4);permutations++;
    }
    return permutations;
}
static void routing_guards(bool active)
{
    reset(active);
    lv_obj_t route={.ext={EXO_PAGE_HARDWARE}};
    lv_obj_t *parent=exo_create_detail_window("parent",NULL);
    lv_obj_t *child=exo_create_detail_window("child",NULL);
    lv_obj_set_size(child,1280,720);lv_obj_set_pos(child,0,0);
    child->back->enabled=0;
    _exo_sidebar_route(&route);assert(exo_detail_count==2&&!tab_changes);
    exo_detail_restore_viewport(child);assert_viewport(child);
    assert(_exo_detail_window_target()==child&&exo_detail_count==2);
    child->back->enabled=1;occluded=1;
    _exo_sidebar_route(&route);assert(exo_detail_count==2&&!tab_changes);
    occluded=0;child->back->live=0;
    _exo_sidebar_route(&route);assert(exo_detail_count==2&&!tab_changes);
    child->back->live=1;
    if(active){
        shared_reject=true;
        _exo_sidebar_route(&route);assert(exo_detail_count==2&&!tab_changes);
        assert(!shared_completed);shared_reject=false;
    }
    _exo_sidebar_route(&route);
    assert(!exo_detail_count&&tab==EXO_PAGE_HARDWARE&&tab_changes==1);
    assert(!parent->live&&!child->live&&theme_cleanups==2);
    assert(active?(shared_calls>0&&shared_completed==1):!shared_calls);

    reset(active);
    parent=exo_create_detail_window("blocked parent",NULL);
    child=exo_create_detail_window("child",NULL);parent->back->enabled=0;
    _exo_sidebar_route(&route);
    assert(exo_detail_count==1&&parent->live&&!child->live&&!tab_changes);
    parent->back->enabled=1;
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab_changes==1);

    reset(active);
    child=exo_create_detail_window("refresh",refresh);
    _exo_sidebar_route(&route);assert(exo_detail_count==1&&!tab_changes&&!child->live);
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab_changes==1);
    reset(active);
    child=exo_create_detail_window("stalled",stalled);
    _exo_sidebar_route(&route);assert(exo_detail_count==1&&!tab_changes&&child->live);
    child->back->action=close_window;
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab_changes==1);

    reset(active);
    for(unsigned i=0;i<EXO_DETAIL_LIMIT;i++)exo_create_detail_window("depth",NULL);
    lv_obj_t *overflow=exo_create_detail_window("overflow",NULL);
    assert(overflow->width==1280&&overflow->signal==normal_signal&&exo_detail_count==EXO_DETAIL_LIMIT);
    exo_detail_restore_viewport(overflow);
    assert(overflow->width==1280&&overflow->height==720&&exo_detail_count==EXO_DETAIL_LIMIT);
    occluded=1;_exo_sidebar_route(&route);
    assert(exo_detail_count==EXO_DETAIL_LIMIT&&!tab_changes);
    close_window(overflow->back);occluded=0;
    _exo_sidebar_route(&route);assert(!exo_detail_count&&tab_changes==1);

    reset(active);
    child=exo_create_detail_window("reload",NULL);do_auto_reload=true;
    _exo_sidebar_route(&route);
    assert(!exo_detail_count&&!child->live&&!tab_changes&&!shared_completed);
    do_auto_reload=false;_exo_sidebar_route(&route);assert(tab_changes==1);
    reset(active);
    route.ext.idx=EXO_PAGE_COUNT;_exo_sidebar_route(&route);
    route.ext.idx=~0u;_exo_sidebar_route(&route);
    assert(!tab_changes&&!shared_calls&&!shared_completed);
    for(unsigned root=EXO_ROOT_HOME;root<EXO_PAGE_COUNT;root++){
        route.ext.idx=root;_exo_sidebar_route(&route);
        assert(tab==root&&tab_changes==root-EXO_ROOT_HOME+1);
    }
}
int main(void)
{
    unsigned permutations=cleanup_permutations(false)+cleanup_permutations(true);
    routing_guards(false);routing_guards(true);
    reset(false);
    lv_obj_t *child=exo_create_detail_window("draft",NULL);wlan_draft_win=child;
    struct wp_list list={0};assert(wd_begin(&wlan_draft,&list));
    wlan_draft_title=wlan_draft_meta=wlan_draft_status=child;wlan_draft_buttons[0]=child;
    destroy_window(child);
    assert(!wlan_draft_win&&!wlan_draft.active&&!wlan_draft_title&&!wlan_draft_buttons[0]);

    reset(true);
    child=exo_create_detail_window("three columns",NULL);assert_viewport(child);
    assert(!child->content->fit_x&&child->content->fit_y&&child->content->scroll_width==EXO_VIEW_W);
    /* Home combines hierarchy and detail; consume the presenter's new bounds
     * without changing its original native scroll-content width contract. */
    shared_bounds=(exui_rect){128,32,1152,688};
    exo_detail_restore_viewport(child);assert_viewport(child);
    destroy_window(child);
    child=exo_create_detail_window("Home detail",NULL);assert_viewport(child);
    assert(!child->content->fit_x&&child->content->fit_y&&child->content->scroll_width==EXO_VIEW_W);
    destroy_window(child);

    reset(true);
    lv_obj_t route={.ext={EXO_PAGE_HARDWARE}};
    _exo_sidebar_route(&route);
    route.ext.idx=EXO_ROOT_BOOT;_exo_sidebar_route(&route);
    route.ext.idx=EXO_PAGE_HARDWARE;_exo_sidebar_route(&route);
    assert(shared_completed==3&&shared_pages[0]==EXO_PAGE_HARDWARE);
    assert(shared_pages[1]==EXO_ROOT_BOOT&&shared_pages[2]==EXO_PAGE_HARDWARE);
    assert(tab==EXO_PAGE_HARDWARE&&tab_changes==3);
    reset(false);
    printf("Detail navigation: %u cleanup permutations; legacy/shared admission, child lifetime, refresh/stall/overflow/reload, Home bounds and delegation history PASS\n",permutations);
}
