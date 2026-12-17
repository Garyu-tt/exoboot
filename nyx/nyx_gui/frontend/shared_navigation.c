/* SPDX-License-Identifier: GPL-2.0-only */
#include "shared_navigation.h"
#include "theme/shared_palette.h"
#include "registry/root_routes.h"
#include "widgets/viewport.h"
#include <soc/timer.h>
#include <utils/sprintf.h>
#include <string.h>

/* One set of reusable LVGL views. Canonical identity, selected child, focus,
 * history and scroll belong to exo_interface_router(), not this presenter. */
static struct {
    bool active,rendering,list_updating,home;
    exo_shared_nav_hooks hooks;
    lv_obj_t *screen,*tabs,*legacy[EXO_PAGE_COUNT],*generic;
    lv_obj_t *rail,*middle,*list,*back,*heading,*range,*empty;
    lv_signal_func_t list_signal;
    lv_obj_t *roots[EXUI_VISIBLE_ITEMS],*root_labels[EXUI_VISIBLE_ITEMS],*root_icons[EXUI_VISIBLE_ITEMS];
    lv_obj_t *rows[EXUI_VISIBLE_ITEMS],*row_labels[EXUI_VISIBLE_ITEMS],*row_icons[EXUI_VISIBLE_ITEMS];
    lv_obj_t *title,*description,*observation,*native_action;
    const exui_route *root_routes[EXUI_VISIBLE_ITEMS],*row_routes[EXUI_VISIBLE_ITEMS];
    const exui_route *presented,*anchor;
    unsigned root_count,root_selected,row_count,row_first,total,shown_page,generic_index;
    uint32_t registry_generation,polled_at;
    exui_layout layout;
} shell;
static lv_style_t chrome,base,normal,selected,text,accent,muted,rule;

static exui_registry *registry(void) { return exo_interface_registry(); }
static exui_router *router(void) { return exo_interface_router(); }
static const exui_route *current(void) { return exui_current(router(),registry()); }
static exui_view_state *view(void) { return exui_current_view(router()); }
static void render(bool activate);
static void refresh_rows(void);

static void integer_text(int64_t number,char out[24])
{
    char reversed[20];unsigned count=0,at=0;
    uint64_t magnitude=number<0?(uint64_t)(-(number+1))+1u:(uint64_t)number;
    do {reversed[count++]=(char)('0'+magnitude%10u);magnitude/=10u;} while (magnitude);
    if (number<0) out[at++]='-';
    while (count) out[at++]=reversed[--count];out[at]=0;
}

static void unit_text(const char *source,char out[32])
{
    unsigned i=0;
    if (source) while (i<31&&source[i]) {out[i]=source[i];i++;}
    out[i]=0;
}

static bool label(lv_obj_t *object,const char *value)
{
    if (!object) return false;
    if (!value) value="";
    if (strcmp(lv_label_get_text(object),value)) lv_label_set_text(object,value);
    return true;
}

static lv_obj_t *make_label(lv_obj_t *parent,lv_style_t *style,int x,int y,int width,int height)
{
    lv_obj_t *object=lv_label_create(parent,NULL);
    if (!object) return NULL;
    lv_obj_set_style(object,style);lv_label_set_long_mode(object,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(object,width);lv_obj_set_pos(object,x,y);
    if (height) {lv_label_set_long_mode(object,LV_LABEL_LONG_CROP);lv_obj_set_height(object,height);}
    lv_obj_set_click(object,false);lv_label_set_text(object,"");
    return object;
}

static lv_obj_t *button(lv_obj_t *parent,int x,int y,int width,int height,lv_action_t action)
{
    lv_obj_t *object=lv_btn_create(parent,NULL);
    if (!object) return NULL;
    lv_btn_set_fit(object,false,false);lv_btn_set_layout(object,LV_LAYOUT_OFF);
    lv_btn_set_style(object,LV_BTN_STYLE_REL,&normal);lv_btn_set_style(object,LV_BTN_STYLE_PR,&selected);
    lv_btn_set_style(object,LV_BTN_STYLE_TGL_REL,&selected);lv_btn_set_style(object,LV_BTN_STYLE_TGL_PR,&selected);
    lv_obj_set_size(object,width,height);lv_obj_set_pos(object,x,y);
    lv_btn_set_action(object,LV_BTN_ACTION_CLICK,action);
    return object;
}

static void line(lv_obj_t *parent,int x,int y,int width,int height)
{
    lv_obj_t *object=lv_obj_create(parent,NULL);if (!object) return;
    lv_obj_set_style(object,&rule);lv_obj_set_pos(object,x,y);lv_obj_set_size(object,width,height);
    lv_obj_set_click(object,false);
}

static const exui_route *legacy_route(unsigned page)
{
    const exui_registry *r=registry();if (!r) return NULL;
    for (unsigned i=0;i<r->route_count;i++) if (r->routes[i]->legacy_page==(int)page) return r->routes[i];
    return NULL;
}

static void save_scroll(void)
{
    exui_view_state *v=view();if (!v||!shell.presented) return;
    lv_obj_t *page=shell.shown_page<EXO_PAGE_COUNT?shell.legacy[shell.shown_page]:shell.generic;
    if (!page) return;
    lv_obj_t *scroll=lv_page_get_scrl(page);
    const int x=-lv_obj_get_x(scroll),y=-lv_obj_get_y(scroll);
    v->scroll_x=x>0?x:0;v->scroll_y=y>0?y:0;
}

static void restore_scroll(lv_obj_t *page)
{
    exui_view_state *v=view();if (!v||!page) return;
    lv_obj_t *scroll=lv_page_get_scrl(page);
    int max_x=lv_obj_get_width(scroll)-lv_obj_get_width(page),max_y=lv_obj_get_height(scroll)-lv_obj_get_height(page);
    int x=v->scroll_x,y=v->scroll_y;
    if (max_x<0) max_x=0;if (max_y<0) max_y=0;
    if (x<0) x=0;if (x>max_x) x=max_x;
    if (y<0) y=0;if (y>max_y) y=max_y;
    lv_obj_set_pos(scroll,-x,-y);
}

static bool admit(void)
{
    return shell.active&&!shell.rendering&&shell.hooks.admit&&shell.hooks.admit();
}

static bool open_route(const exui_route *route,bool activate)
{
    if (!route||!admit()) return false;
    save_scroll();
    if (exui_open(router(),registry(),route->id)!=EXUI_OK) return false;
    render(activate);return true;
}

static lv_res_t root_click(lv_obj_t *object)
{
    for (unsigned i=0;i<shell.root_count;i++) if (object==shell.roots[i]) {
        (void)open_route(shell.root_routes[i],true);break;
    }
    return LV_RES_OK;
}

static lv_res_t row_click(lv_obj_t *object)
{
    for (unsigned i=0;i<shell.row_count;i++) if (object==shell.rows[i]) {
        (void)open_route(shell.row_routes[i],true);break;
    }
    return LV_RES_OK;
}

static lv_res_t back_click(lv_obj_t *object)
{
    (void)object;if (!admit()) return LV_RES_OK;
    save_scroll();
    if (exui_navigate(router(),registry(),EXUI_INPUT_BACK)==EXUI_OK) render(false);
    return LV_RES_OK;
}

static lv_res_t native_click(lv_obj_t *object)
{
    const exui_route *route=current();
    if (route&&route->renderer_view==EXUI_VIEW_THEME&&admit()&&shell.hooks.open_theme)
        return shell.hooks.open_theme(object);
    return LV_RES_OK;
}

static void style_init(void)
{
    const lv_theme_t *theme=lv_theme_get_current();
    lv_style_copy(&chrome,&lv_style_plain_color);lv_style_copy(&base,&chrome);
    lv_style_copy(&normal,theme->btn.rel);normal.body.opa=LV_OPA_TRANSP;
    normal.body.radius=0;normal.body.border.width=0;normal.body.shadow.width=0;
    lv_style_copy(&selected,&normal);selected.body.opa=LV_OPA_COVER;
    selected.body.border.part=LV_BORDER_LEFT;selected.body.border.width=4;
    lv_style_copy(&text,theme->label.prim);text.text.font=&interui_20;text.text.letter_space=0;
    lv_style_copy(&accent,&text);lv_style_copy(&muted,&text);
    lv_style_copy(&rule,&chrome);rule.body.border.width=0;rule.body.shadow.width=0;
    chrome.body.border.width=base.body.border.width=0;chrome.body.shadow.width=base.body.shadow.width=0;
    chrome.body.padding.hor=chrome.body.padding.ver=0;base.body.padding.hor=base.body.padding.ver=0;
    exo_interface_style_bind(&chrome,EXUI_THEME_CHROME,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
    exo_interface_style_bind(&base,EXUI_THEME_BASE,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
    exo_interface_style_bind(&normal,EXUI_THEME_SURFACE,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
    exo_interface_style_bind(&selected,EXUI_THEME_ACTIVE,EXUI_THEME_ACCENT,EXUI_THEME_ACCENT);
    exo_interface_style_bind(&text,EXUI_THEME_FIELD_COUNT,EXUI_THEME_TEXT,EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&accent,EXUI_THEME_FIELD_COUNT,EXUI_THEME_ACCENT,EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&muted,EXUI_THEME_FIELD_COUNT,EXUI_THEME_MUTED,EXUI_THEME_FIELD_COUNT);
    exo_interface_style_bind(&rule,EXUI_THEME_BORDER,EXUI_THEME_FIELD_COUNT,EXUI_THEME_FIELD_COUNT);
}

static void generic_observation(const char *value)
{
    label(shell.observation,value);
    int y=24;
    lv_obj_set_y(shell.title,y);y+=lv_obj_get_height(shell.title)+20;
    lv_obj_set_y(shell.description,y);y+=lv_obj_get_height(shell.description)+28;
    lv_obj_set_y(shell.observation,y);y+=lv_obj_get_height(shell.observation)+28;
    lv_obj_set_y(shell.native_action,y);
    if (!lv_obj_get_hidden(shell.native_action)) y+=lv_obj_get_height(shell.native_action)+24;
    if (y<(int)shell.layout.detail.height) y=(int)shell.layout.detail.height;
    lv_page_set_scrl_height(shell.generic,y);
}

static void observe_generic(void)
{
    const exui_route *route=current();if (!route||shell.shown_page!=shell.generic_index) return;
    const exui_feature *feature=route->feature_id?exui_find_feature(registry(),route->feature_id):NULL;
    char observation[256];
    if (feature) {
        exui_value value;exui_version version;
        exui_result result=exui_read(registry(),feature->id,exo_interface_access(),&value,&version);
        if (result==EXUI_OK) {
            if (feature->type==EXUI_BOOL) {generic_observation(value.number?"On":"Off");return;}
            else if (feature->type==EXUI_ENUM&&value.number>=0&&value.number<feature->validation.choice_count)
                {generic_observation(feature->validation.choices[value.number]);return;}
            else if (feature->type==EXUI_TEXT) {generic_observation(value.text);return;}
            else {char number[24],unit[32];integer_text(value.number,number);unit_text(feature->view.unit,unit);
                s_printf(observation,"Value: %s %s",number,unit);}
        } else if (result==EXUI_OS_REQUIRED) s_printf(observation,"Unavailable before the operating system and its provider start.");
        else s_printf(observation,"Provider unavailable: %s. No value is inferred from this menu.",exui_result_text(result));
    } else if (!strcmp(route->context,"zephyr")) {
        exui_value value;exui_version version;
        const exui_result result=exui_read(registry(),"zephyr.runtime.running",exo_interface_access(),&value,&version);
        s_printf(observation,result==EXUI_OK&&value.type==EXUI_BOOL&&value.number?
            "A running Zephyr provider is present. Functions still require their own registered providers.":
            "Zephyr has not supplied a running OS provider in this boot context. Opening its sections does not start or emulate the OS.");
    } else if (route->renderer_view==EXUI_VIEW_THEME) {
        s_printf(observation,"Uses the original console editor and the single versioned theme owner. Preview, save and cancel keep their native behavior.");
    } else if (route->flags&EXUI_ROUTE_FOLDER) {
        s_printf(observation,"Choose a folder or function in the middle column. Original native tools keep their existing controls and confirmation dialogs.");
    } else {
        s_printf(observation,"This renderer has no registered native view for this function. No command is simulated. The original console tools remain in their sections.");
    }
    generic_observation(observation);
}

static void refresh_roots(const exui_route *route)
{
    shell.root_count=0;shell.root_selected=0;
    const exui_registry *r=registry();
    for (unsigned i=0;i<r->route_count&&shell.root_count<EXUI_VISIBLE_ITEMS;i++) {
        const exui_route *candidate=r->routes[i];
        if ((candidate->flags&EXUI_ROUTE_SECTION)&&!strcmp(candidate->context,route->context))
            shell.root_routes[shell.root_count++]=candidate;
    }
    const exui_route *ancestor=route;
    for (unsigned guard=0;ancestor&&guard<r->route_count;guard++) {
        for (unsigned i=0;i<shell.root_count;i++) if (ancestor==shell.root_routes[i]) shell.root_selected=i;
        if (ancestor->flags&EXUI_ROUTE_SECTION) break;
        ancestor=ancestor->parent?exui_find_route(r,ancestor->parent):NULL;
    }
    for (unsigned i=0;i<EXUI_VISIBLE_ITEMS;i++) {
        const bool present=i<shell.root_count;
        lv_obj_set_hidden(shell.roots[i],!present);
        if (!present) continue;
        label(shell.root_labels[i],shell.root_routes[i]->label_en);
        lv_obj_set_style(shell.root_labels[i],i==shell.root_selected?&accent:&text);
        lv_btn_set_state(shell.roots[i],i==shell.root_selected?LV_BTN_STATE_TGL_REL:LV_BTN_STATE_REL);
        if (shell.root_icons[i]) {
            shell.hooks.icon_update(shell.root_icons[i],shell.root_routes[i]->icon);
            lv_obj_set_style(shell.root_icons[i],i==shell.root_selected?&accent:&text);
            lv_obj_invalidate(shell.root_icons[i]);
        }
    }
}

static void refresh_rows(void)
{
    const exui_route *anchor=exui_hierarchy(router(),registry());
    const exui_route *items[EXUI_VISIBLE_ITEMS];size_t total=0;
    exui_view_state *v=view();
    shell.row_count=shell.total=0;
    if (!anchor||!v) return;
    const bool previous_update=shell.list_updating;shell.list_updating=true;
    size_t count=exui_children(registry(),anchor->id,0,items,EXUI_VISIBLE_ITEMS,&total);
    shell.total=(unsigned)total;
    if (total&&v->selected_child>=total) v->selected_child=0;
    /* Five reusable native rows, with Back in the status strip. Native touch
     * scrolling and D-pad selection expose the same canonical ordinals. */
    if (shell.anchor!=anchor||v->selected_child<shell.row_first||v->selected_child>=shell.row_first+EXUI_VISIBLE_ITEMS)
        shell.row_first=total?(v->selected_child/EXUI_VISIBLE_ITEMS)*EXUI_VISIBLE_ITEMS:0;
    const unsigned last_first=total>EXUI_VISIBLE_ITEMS?(unsigned)total-EXUI_VISIBLE_ITEMS:0;
    if (shell.row_first>last_first) shell.row_first=last_first;
    shell.anchor=anchor;
    lv_page_set_scrl_height(shell.list,(total>EXUI_VISIBLE_ITEMS?total:EXUI_VISIBLE_ITEMS)*94u);
    for (unsigned ordinal=shell.row_first;ordinal<total&&shell.row_count<EXUI_VISIBLE_ITEMS;ordinal++) {
        if (ordinal/EXUI_VISIBLE_ITEMS!=(shell.row_first/EXUI_VISIBLE_ITEMS)||ordinal==shell.row_first)
            count=exui_children(registry(),anchor->id,ordinal/EXUI_VISIBLE_ITEMS,items,EXUI_VISIBLE_ITEMS,&total);
        const unsigned index=ordinal%EXUI_VISIBLE_ITEMS;
        if (index<count) shell.row_routes[shell.row_count++]=items[index];
    }
    label(shell.heading,anchor->label_en);
    for (unsigned i=0;i<EXUI_VISIBLE_ITEMS;i++) {
        const bool present=i<shell.row_count;lv_obj_set_hidden(shell.rows[i],!present);
        if (!present) continue;
        lv_obj_set_y(shell.rows[i],(shell.row_first+i)*94);
        label(shell.row_labels[i],shell.row_routes[i]->label_en);
        lv_btn_set_state(shell.rows[i],shell.row_first+i==v->selected_child?LV_BTN_STATE_TGL_REL:LV_BTN_STATE_REL);
        if (shell.row_icons[i]) shell.hooks.icon_update(shell.row_icons[i],shell.row_routes[i]->icon);
    }
    lv_obj_set_y(lv_page_get_scrl(shell.list),-(int)(shell.row_first*94u));
    char range[80];if (total) s_printf(range,"%u-%u / %u\nSwipe or D-pad to browse",shell.row_first+1,shell.row_first+shell.row_count,(unsigned)total);
    else s_printf(range,"No child functions");label(shell.range,range);
    lv_obj_set_hidden(shell.empty,total!=0);
    const bool can_back=router()->history_position>0||(current()->parent&&!(current()->flags&EXUI_ROUTE_SECTION));
    lv_obj_set_click(shell.back,can_back);lv_obj_set_opa_scale_enable(shell.back,true);
    lv_obj_set_opa_scale(shell.back,can_back?LV_OPA_COVER:LV_OPA_40);
    shell.list_updating=previous_update;
}

static lv_res_t hierarchy_signal(lv_obj_t *scroll,lv_signal_t sign,void *param)
{
    const bool updating=shell.list_updating;shell.list_updating=true;
    lv_res_t result=shell.list_signal?shell.list_signal(scroll,sign,param):LV_RES_OK;
    shell.list_updating=updating;
    if (sign==LV_SIGNAL_CLEANUP) {shell.active=false;return result;}
    if (result!=LV_RES_OK||!shell.active||shell.home||updating||shell.rendering||sign!=LV_SIGNAL_CORD_CHG) return result;
    const int offset=-lv_obj_get_y(scroll);
    unsigned first=offset>0?(unsigned)offset/94u:0;
    const unsigned last=shell.total>EXUI_VISIBLE_ITEMS?shell.total-EXUI_VISIBLE_ITEMS:0;
    if (first>last) first=last;
    if (first!=shell.row_first) {
        /* A row object is about to acquire another canonical identity. Retire
         * the active drag so its release cannot click the replacement row. */
        lv_indev_t *input=lv_indev_get_act();
        if (input&&lv_indev_is_dragging(input)) {lv_indev_wait_release(input);lv_indev_reset(input);}
        shell.row_first=first;
        exui_view_state *v=view();if (v) {v->selected_child=first;v->focus_region=1;}
        refresh_rows();
    }
    return result;
}

static void render(bool activate)
{
    const exui_route *route=current();if (!shell.active||shell.rendering||!route) return;
    shell.rendering=true;
    const bool changed=route!=shell.presented;
    /* Only canonical Home combines hierarchy and detail. Other Dashboard
     * routes retain their hierarchy; the registry and legacy content stay put. */
    const bool home=!strcmp(route->id,"exoboot/home");
    if (home!=shell.home) {
        shell.home=home;
        shell.layout=exui_arrange(EXUI_LAYOUT_FULL,EXO_SCREEN_W,EXO_SCREEN_H);
        if (home) {
            shell.layout.detail.x=shell.layout.hierarchy.x;
            shell.layout.detail.width+=shell.layout.hierarchy.width;
        }
        lv_obj_set_hidden(shell.middle,home);
        lv_obj_set_pos(shell.tabs,shell.layout.detail.x,shell.layout.detail.y);
        lv_obj_set_size(shell.tabs,shell.layout.detail.width,shell.layout.detail.height);
        /* Tab resize constrains every native scrollable to its viewport.
         * Restore measured content width, then restore the selected route's
         * saved/clamped scroll below. Home now fits without a horizontal pan. */
        for (unsigned i=0;i<EXO_PAGE_COUNT;i++) lv_page_set_scrl_width(shell.legacy[i],EXO_VIEW_W);
    }
    if (home&&view()&&view()->focus_region==1) view()->focus_region=0;
    refresh_roots(route);refresh_rows();
    unsigned native=EXO_PAGE_COUNT;
    if (route->legacy_page>=0&&route->legacy_page<EXO_PAGE_COUNT&&
        (!(route->flags&EXUI_ROUTE_SECTION)||route->legacy_page==EXO_ROOT_HOME)) native=(unsigned)route->legacy_page;
    const exui_feature *feature=route->feature_id?exui_find_feature(registry(),route->feature_id):NULL;
    if (feature&&!strcmp(feature->owner,"exoboot.setup")) native=EXO_PAGE_SETUP;
    shell.shown_page=native<EXO_PAGE_COUNT?native:shell.generic_index;
    /* Keep the original tab IDs and objects unchanged. The reusable generic
     * detail is a sibling viewport, never an extra native/MEAPI tab ID. */
    const unsigned backing=native<EXO_PAGE_COUNT?native:
        route->renderer_view==EXUI_VIEW_THEME?EXO_PAGE_SETUP:
        route->legacy_page>=0?(unsigned)route->legacy_page:EXO_ROOT_HOME;
    if (shell.hooks.show_legacy) shell.hooks.show_legacy(backing);
    lv_obj_set_hidden(shell.tabs,native>=EXO_PAGE_COUNT);
    lv_obj_set_hidden(shell.generic,native<EXO_PAGE_COUNT);
    if (native<EXO_PAGE_COUNT) {
        if (changed) restore_scroll(shell.legacy[native]);
        if (changed&&feature&&shell.hooks.reveal_feature) shell.hooks.reveal_feature(feature->id);
    } else {
        label(shell.title,route->label_en);
        label(shell.description,feature?feature->view.description_en:route->id);
        lv_obj_set_hidden(shell.native_action,route->renderer_view!=EXUI_VIEW_THEME);
    }
    shell.presented=route;shell.registry_generation=registry()->generation;
    observe_generic();shell.polled_at=get_tmr_ms();
    if (changed&&native>=EXO_PAGE_COUNT) restore_scroll(shell.generic);
    shell.rendering=false;
    if (activate&&route->renderer_view==EXUI_VIEW_THEME&&shell.hooks.open_theme)
        shell.hooks.open_theme(NULL);
}

bool exo_shared_nav_attach(lv_obj_t *screen,lv_obj_t *tabs,lv_obj_t *const *pages,unsigned count,
                           const exo_shared_nav_hooks *hooks)
{
    if (shell.active||!screen||!tabs||!pages||count!=EXO_PAGE_COUNT||!hooks||!hooks->admit||!hooks->live||
        !hooks->icon||!hooks->icon_update||!hooks->show_legacy||!registry()||!router()||!current()) return false;
    for (unsigned i=0;i<count;i++) if (!pages[i]) return false;
    memset(&shell,0,sizeof(shell));shell.screen=screen;shell.tabs=tabs;shell.hooks=*hooks;
    for (unsigned i=0;i<count;i++) shell.legacy[i]=pages[i];
    shell.layout=exui_arrange(EXUI_LAYOUT_FULL,EXO_SCREEN_W,EXO_SCREEN_H);
    style_init();
    shell.rail=lv_obj_create(screen,NULL);shell.middle=lv_obj_create(screen,NULL);
    if (!shell.rail||!shell.middle) goto failed;
    lv_obj_set_style(shell.rail,&chrome);lv_obj_set_style(shell.middle,&base);
    lv_obj_set_pos(shell.rail,shell.layout.sections.x,shell.layout.sections.y);
    lv_obj_set_size(shell.rail,shell.layout.sections.width,shell.layout.sections.height);lv_obj_set_click(shell.rail,false);
    lv_obj_set_pos(shell.middle,shell.layout.hierarchy.x,shell.layout.hierarchy.y);
    lv_obj_set_size(shell.middle,shell.layout.hierarchy.width,shell.layout.hierarchy.height);lv_obj_set_click(shell.middle,false);
    const int rail_w=(int)shell.layout.sections.width,middle_w=(int)shell.layout.hierarchy.width;
    const int row_h=(int)shell.layout.sections.height/EXUI_VISIBLE_ITEMS;
    shell.list=lv_page_create(shell.middle,NULL);if (!shell.list) goto failed;
    lv_obj_set_pos(shell.list,0,64);lv_obj_set_size(shell.list,middle_w,94*EXUI_VISIBLE_ITEMS);
    lv_page_set_style(shell.list,LV_PAGE_STYLE_BG,&base);lv_page_set_style(shell.list,LV_PAGE_STYLE_SCRL,&base);
    lv_page_set_scrl_fit(shell.list,false,false);lv_page_set_scrl_layout(shell.list,LV_LAYOUT_OFF);
    lv_page_set_scrl_width(shell.list,middle_w);lv_page_set_scrl_height(shell.list,94*EXUI_VISIBLE_ITEMS);
    lv_page_set_sb_mode(shell.list,LV_SB_MODE_AUTO);lv_page_enable_sb_drag(shell.list);
    lv_obj_set_drag(lv_page_get_scrl(shell.list),true);lv_obj_set_drag_throw(lv_page_get_scrl(shell.list),false);
    shell.list_signal=lv_obj_get_signal_func(lv_page_get_scrl(shell.list));
    lv_obj_set_signal_func(lv_page_get_scrl(shell.list),hierarchy_signal);
    for (unsigned i=0;i<EXUI_VISIBLE_ITEMS;i++) {
        shell.roots[i]=button(shell.rail,4,i*row_h,rail_w-8,row_h,root_click);
        shell.rows[i]=button(shell.list,8,i*94,middle_w-16,84,row_click);
        if (!shell.roots[i]||!shell.rows[i]) goto failed;
        lv_page_glue_obj(shell.rows[i],true);
        shell.root_icons[i]=hooks->icon(shell.roots[i],EXO_ROOT_HOME,(rail_w-8-24)/2,row_h/2-32);
        shell.root_labels[i]=make_label(shell.roots[i],&text,4,row_h/2+6,rail_w-16,48);
        shell.row_icons[i]=hooks->icon(shell.rows[i],EXO_ROOT_HOME,8,30);
        shell.row_labels[i]=make_label(shell.rows[i],&text,40,17,middle_w-64,52);
        if (!shell.root_labels[i]||!shell.row_labels[i]) goto failed;
        lv_label_set_align(shell.root_labels[i],LV_LABEL_ALIGN_CENTER);
    }
    /* Keep the global Zephyr, save and telemetry header owned by its original
     * presenter. Hierarchy navigation belongs to the hierarchy column. */
    shell.back=button(shell.middle,12,10,40,32,back_click);
    if (!shell.back) goto failed;
    lv_obj_t *back_label=make_label(shell.back,&text,4,2,32,24);if (!back_label) goto failed;
    label(back_label,SYMBOL_LEFT);lv_label_set_align(back_label,LV_LABEL_ALIGN_CENTER);
    shell.heading=make_label(shell.middle,&accent,60,12,middle_w-72,44);
    shell.range=make_label(shell.middle,&muted,12,554,middle_w-24,74);
    shell.empty=make_label(shell.middle,&muted,12,128,middle_w-24,0);
    if (!shell.heading||!shell.range||!shell.empty) goto failed;
    label(shell.empty,"Use the detail panel.\n\nFive global sections always remain available.");
    line(shell.rail,rail_w-1,0,1,shell.layout.sections.height);
    line(shell.middle,middle_w-1,0,1,shell.layout.hierarchy.height);
    shell.generic_index=count;shell.generic=lv_page_create(screen,NULL);
    if (!shell.generic) goto failed;
    lv_obj_set_pos(shell.generic,shell.layout.detail.x,shell.layout.detail.y);
    lv_obj_set_size(shell.generic,shell.layout.detail.width,shell.layout.detail.height);
    lv_page_set_scrl_layout(shell.generic,LV_LAYOUT_OFF);lv_page_set_scrl_fit(shell.generic,false,false);
    lv_page_set_style(shell.generic,LV_PAGE_STYLE_BG,&base);lv_page_set_style(shell.generic,LV_PAGE_STYLE_SCRL,&base);
    lv_page_set_scrl_width(shell.generic,shell.layout.detail.width);lv_page_set_scrl_height(shell.generic,shell.layout.detail.height);
    lv_page_set_sb_mode(shell.generic,LV_SB_MODE_AUTO);lv_page_enable_sb_drag(shell.generic);
    const int width=(int)shell.layout.detail.width-48;
    shell.title=make_label(shell.generic,&accent,24,24,width,0);
    shell.description=make_label(shell.generic,&muted,24,78,width,0);
    shell.observation=make_label(shell.generic,&text,24,180,width,0);
    shell.native_action=button(shell.generic,24,370,width,48,native_click);
    if (!shell.title||!shell.description||!shell.observation||!shell.native_action) goto failed;
    lv_obj_t *action_label=make_label(shell.native_action,&text,12,12,width-24,28);
    if (!action_label) goto failed;label(action_label,"Open original Theme Editor");
    lv_obj_set_pos(tabs,shell.layout.detail.x,shell.layout.detail.y);
    lv_obj_set_size(tabs,shell.layout.detail.width,shell.layout.detail.height);
    /* Preserve measured original content and all original callbacks. Native
     * proportional scrolling exposes its width inside the permanent detail
     * column; no duplicate tool view or command is created. */
    for (unsigned i=0;i<count;i++) if (pages[i]) {
        lv_page_set_scrl_fit(pages[i],false,true);lv_page_set_scrl_width(pages[i],EXO_VIEW_W);
    }
    shell.active=true;render(false);return true;
failed:
    /* These are exclusively presentation objects. Existing native tabs were
     * not reparented or appended, so failure leaves the old shell usable. */
    shell.active=false;
    if (shell.rail) lv_obj_del(shell.rail);
    /* Back is owned by middle and is retired with its other children. */
    if (shell.middle) lv_obj_del(shell.middle);
    if (shell.generic) lv_obj_del(shell.generic);
    return false;
}

bool exo_shared_nav_active(void) { return shell.active; }
exui_rect exo_shared_nav_detail_bounds(void) { return shell.layout.detail; }
unsigned exo_shared_nav_legacy(void)
{
    const exui_route *route=shell.active?current():NULL;
    return route&&route->legacy_page>=0?(unsigned)route->legacy_page:0xffffffffu;
}
bool exo_shared_nav_open_legacy(unsigned page) { return open_route(legacy_route(page),true); }

void exo_shared_nav_observe_legacy(unsigned page)
{
    if (!shell.active||shell.rendering||page>=EXO_PAGE_COUNT) return;
    const exui_route *route=legacy_route(page);if (!route||route==current()) return;
    save_scroll();(void)exui_open(router(),registry(),route->id);
    /* LVGL's tab-load hook runs BEFORE tab_cur is committed. Rendering here
     * would nest set_tab_act and let the outer call overwrite the new target.
     * The cooperative tick presents this canonical route after that commit. */
}

void exo_shared_nav_tick(void)
{
    if (!shell.active||shell.rendering) return;
    if (current()!=shell.presented||registry()->generation!=shell.registry_generation) render(false);
    else if ((uint32_t)(get_tmr_ms()-shell.polled_at)>=500u) {observe_generic();shell.polled_at=get_tmr_ms();}
}

void exo_shared_nav_palette_changed(void)
{
    if (!shell.active) return;
    /* LVGL's page STYLE_CHG constrains non-fitting scrollables to the visible
     * width. Reapply the original native content width after that signal. */
    for (unsigned i=0;i<EXO_PAGE_COUNT;i++) lv_page_set_scrl_width(shell.legacy[i],EXO_VIEW_W);
    observe_generic();
    restore_scroll(shell.shown_page<EXO_PAGE_COUNT?shell.legacy[shell.shown_page]:shell.generic);
}

lv_obj_t *exo_shared_nav_back_target(void)
{
    return shell.active&&!shell.home&&shell.back&&lv_obj_get_click(shell.back)?shell.back:NULL;
}
lv_obj_t *exo_shared_nav_root_target(void)
{
    return shell.active&&shell.root_selected<shell.root_count?shell.roots[shell.root_selected]:NULL;
}
bool exo_shared_nav_owns(lv_obj_t *object)
{
    if (!shell.active||!object) return false;
    if (!shell.home&&(object==shell.back||object==shell.native_action)) return true;
    for (unsigned i=0;i<shell.root_count;i++) if (object==shell.roots[i]) return true;
    if (!shell.home) for (unsigned i=0;i<shell.row_count;i++) if (object==shell.rows[i]) return true;
    return false;
}
bool exo_shared_nav_focus(lv_obj_t *target)
{
    if (!exo_shared_nav_owns(target)) return true;
    if (!shell.hooks.live(target)) return false;
    exui_view_state *v=view();if (!v) return false;
    v->focus_region=target==shell.native_action?2:target==shell.back?1:0;
    for (unsigned i=0;i<shell.row_count;i++) if (target==shell.rows[i]) {
        v->focus_region=1;v->selected_child=shell.row_first+i;refresh_rows();break;
    }
    return true;
}

bool exo_shared_nav_move(lv_obj_t *from,int dx,int dy,lv_obj_t **target)
{
    if (!target) return false;*target=NULL;
    if (!shell.active||!exo_shared_nav_owns(from)||!shell.hooks.live(from)) return false;
    exui_view_state *v=view();if (!v) return true;
    if (from==shell.native_action) {
        v->focus_region=2;
        if (dx<0) {exui_navigate(router(),registry(),EXUI_INPUT_LEFT);
            *target=shell.row_count?shell.rows[v->selected_child-shell.row_first]:exo_shared_nav_root_target();}
        else *target=from;
        return true;
    }
    for (unsigned i=0;i<shell.root_count;i++) if (from==shell.roots[i]) {
        v->focus_region=0;
        if (dy) *target=shell.roots[exui_focus_step(shell.root_count,i,dy>0?EXUI_INPUT_DOWN:EXUI_INPUT_UP)];
        else if (dx>0&&i==shell.root_selected) {
            /* Home is a read-only dashboard with no actionable detail rows.
             * Keep focus on its root; never propose the hidden hierarchy or
             * Back. Its original right-stick/touch scrolling remains active. */
            if (shell.home) {*target=from;return true;}
            exui_navigate(router(),registry(),EXUI_INPUT_RIGHT);
            *target=shell.row_count?shell.rows[v->selected_child-shell.row_first]:
                lv_obj_get_click(shell.back)?shell.back:from;
        } else *target=from;
        return true;
    }
    v->focus_region=1;
    if (dx<0) {exui_navigate(router(),registry(),EXUI_INPUT_LEFT);*target=exo_shared_nav_root_target();return true;}
    if (dx>0) {exui_navigate(router(),registry(),EXUI_INPUT_RIGHT);return false;}
    if (from==shell.back) {*target=dy>0&&shell.row_count?shell.rows[0]:from;return true;}
    if (dy<0&&v->selected_child==0) {*target=lv_obj_get_click(shell.back)?shell.back:exo_shared_nav_root_target();return true;}
    if (dy) {
        exui_navigate(router(),registry(),dy>0?EXUI_INPUT_DOWN:EXUI_INPUT_UP);refresh_rows();
        if (shell.row_count) *target=shell.rows[v->selected_child-shell.row_first];
    }
    return true;
}
bool exo_shared_nav_stick_scope(void)
{
    lv_obj_t *root=exo_shared_nav_root_target();
    return shell.active&&root&&shell.hooks.live(root)&&
        (shell.shown_page==shell.generic_index||shell.shown_page==EXO_ROOT_HOME);
}
void exo_shared_nav_scroll(int x,int y)
{
    if (!shell.active) return;
    lv_obj_t *page=shell.shown_page<EXO_PAGE_COUNT?shell.legacy[shell.shown_page]:shell.generic;
    if (!page) return;
    exui_view_state *v=view();if (!v) return;
    lv_obj_t *scroll=lv_page_get_scrl(page);v->scroll_x=-lv_obj_get_x(scroll)+x;v->scroll_y=-lv_obj_get_y(scroll)+y;
    restore_scroll(page);save_scroll();
}
