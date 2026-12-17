/* SPDX-License-Identifier: GPL-2.0-only */
#include "interface_owner.h"
#include "../../exoboot/interface/wire.h"
#include "../../exoboot/interface/setup_catalog.h"
#include "config.h"
#include "frontend/gui_options.h"
#include <bdk.h>
#include <string.h>

#define THEME_BIT(field) (UINT64_C(1) << (field))
/* These roles are applied by the existing LVGL renderer. Unsupported metrics,
 * font resources, wallpaper and animation remain explicit unsupported fields. */
#define NYX_THEME_FIELDS (EXUI_THEME_COLORS | THEME_BIT(EXUI_THEME_LEGACY_BG) | \
    THEME_BIT(EXUI_THEME_LEGACY_HUE) | THEME_BIT(EXUI_THEME_DARK))

static exui_registry registry;
static exui_router router;
static exui_access access;
static exui_theme_owner theme;
static int ready;
static int local_editor_alive;
static uint64_t local_origin, local_request, local_transaction;
static uint64_t remote_origin, rendered_revision, clock_ms;
static uint32_t remote_generation, previous_clock;
static void (*render_theme)(const exui_theme_values *);
static int (*write_allowed)(void);
static exui_theme_values boot_values;
static int boot_seen, boot_valid;
static const exui_theme_values *persisting;

static uint64_t read64(const uint8_t *p)
{
    uint64_t value=0;
    for (unsigned i=0;i<8;i++) value|=(uint64_t)p[i]<<(8*i);
    return value;
}

static exui_result persist_theme(void *unused,const exui_theme_values *values,uint64_t revision)
{
    (void)unused;(void)revision;
    if (persisting || nyx_options_get_ini_changes_made() || exo_interface_dirty())
        return EXUI_BUSY;
    uint32_t old_bg=n_cfg.theme_bg,old_hue=n_cfg.theme_color;
    n_cfg.theme_bg=values->value[EXUI_THEME_LEGACY_BG];
    n_cfg.theme_color=values->value[EXUI_THEME_LEGACY_HUE];
    persisting=values;
    /* The blob and both compatibility fields share tmp/sync/close/rename.
     * false preserves any pre-existing SD mount owned by another subsystem. */
    int failed=create_nyx_config_entry(false);
    persisting=NULL;
    if (failed) {
        n_cfg.theme_bg=old_bg;n_cfg.theme_color=old_hue;
        return EXUI_IO;
    }
    return EXUI_OK;
}

static exui_result theme_read(void *unused,const exui_feature *feature,
                             exui_value *value,exui_version *version)
{
    (void)unused;
    if (!ready || !feature || !value || !version) return EXUI_UNAVAILABLE;
    if (strcmp(feature->id,"exoboot.theme.accent")) return EXUI_NOT_FOUND;
    memset(value,0,sizeof(*value));value->type=EXUI_RGB;
    value->number=theme.live.values.value[EXUI_THEME_ACCENT];
    *version=theme.live.version;
    return EXUI_OK;
}

static exui_result theme_change(void *unused,const exui_feature *feature,
                               const exui_change *change,exui_version *version)
{
    (void)unused;
    if (!ready || !feature || !change || !version) return EXUI_UNAVAILABLE;
    if (strcmp(feature->id,"exoboot.theme.accent")) return EXUI_NOT_FOUND;
    exui_theme_request request={0};exui_theme_event event;
    request.operation=EXUI_THEME_PREVIEW;request.expected=change->expected;
    request.origin=change->origin;request.request_id=change->request_id;
    request.transaction=theme.live.editing_origin==change->origin?
        theme.live.transaction:change->request_id;
    request.changed=THEME_BIT(EXUI_THEME_ACCENT);
    request.values.value[EXUI_THEME_ACCENT]=(uint32_t)change->value.number;
    exui_result result=exui_theme_apply(&theme,&request,&event);
    if (result==EXUI_OK) *version=theme.live.version;
    return result;
}

/* Called exclusively from admin_dispatch after the existing challenge/HMAC
 * verification and generation/sequence checks. All extension reads also
 * require owner authentication; an enabled key alone is never sufficient. */
static size_t authenticated_exchange(u32 generation,const u8 *in,
                                    size_t length,u8 *out,size_t capacity,
                                    int can_write)
{
    if (!ready) return 0;
    exo_interface_tick();
    exui_wire_context context={0};
    context.theme=&theme;context.capabilities=access.capabilities;
    context.authenticated=1;
    context.can_write=can_write && write_allowed && write_allowed();
    context.registry=&registry;context.access=access;
    /* ABI 1's authenticated remote parameter endpoint is the desktop client
     * environment. The browser adapter is theme-read-only; the body carries
     * no trusted environment claim that could grant local boot access. */
    context.access.environment=EXUI_ENV_DESKTOP;
    /* Possessing the remote owner key never turns exports, dialogs or native
     * persistence actions into remote actions. They explicitly require LOCAL. */
    context.access.permissions&=~EXUI_PERM_LOCAL;
    size_t written=0;
    exui_result result=exui_wire_handle(&context,in,length,out,capacity,&written);
    if (result!=EXUI_OK) return 0;
    if (theme.live.editing_origin && theme.live.editing_origin!=local_origin) {
        remote_generation=generation;remote_origin=theme.live.editing_origin;
    } else { remote_generation=0;remote_origin=0; }
    return written;
}

static void disconnected(u32 generation)
{
    if (ready && generation && generation==remote_generation && remote_origin) {
        exui_theme_event event;
        (void)exui_theme_abort(&theme,remote_origin,&event);
        remote_generation=0;remote_origin=0;
    }
}

void exo_interface_config_reset(void)
{
    if (ready) return;
    boot_seen=boot_valid=0;memset(&boot_values,0,sizeof(boot_values));
}

static int hex_digit(char value)
{
    if (value>='0' && value<='9') return value-'0';
    if (value>='a' && value<='f') return value-'a'+10;
    if (value>='A' && value<='F') return value-'A'+10;
    return -1;
}

void exo_interface_config_read(const char *hex)
{
    uint8_t bytes[EXUI_THEME_FILE_BYTES];
    if (ready) return;
    if (boot_seen++) { boot_valid=0;return; }
    boot_valid=0;
    if (!hex) return;
    size_t length=0;
    while (length<=sizeof(bytes)*2 && hex[length]) length++;
    if (length!=sizeof(bytes)*2) return;
    for (size_t i=0;i<sizeof(bytes);i++) {
        int high=hex_digit(hex[i*2]),low=hex_digit(hex[i*2+1]);
        if (high<0 || low<0) return;
        bytes[i]=(uint8_t)((high<<4)|low);
    }
    boot_valid=exui_theme_decode(&boot_values,bytes,sizeof(bytes))==EXUI_OK;
}

int exo_interface_config_write(FIL *file)
{
    exui_theme_values legacy;
    const exui_theme_values *values=persisting;
    if (!values && ready) values=&theme.saved;
    if (!values && boot_seen) {
        if (!boot_valid) return 1; /* Never overwrite an unknown/corrupt schema. */
        values=&boot_values;
    }
    if (!values) {
        if (exui_theme_from_legacy(&legacy,n_cfg.theme_bg,n_cfg.theme_color)!=EXUI_OK) return 1;
        values=&legacy;
    }
    uint8_t bytes[EXUI_THEME_FILE_BYTES];size_t written=0;
    char hex[EXUI_THEME_FILE_BYTES*2+1];
    static const char digits[]="0123456789abcdef";
    if (exui_theme_encode(values,bytes,sizeof(bytes),&written)!=EXUI_OK || written!=sizeof(bytes)) return 1;
    for (size_t i=0;i<sizeof(bytes);i++) {
        hex[2*i]=digits[bytes[i]>>4];hex[2*i+1]=digits[bytes[i]&15];
    }
    hex[sizeof(bytes)*2]=0;
    return f_puts("\ninterface_theme=",file)<0 || f_puts(hex,file)<0;
}

exui_result exo_interface_init(void)
{
    if (ready) return EXUI_OK;
    if (boot_seen && !boot_valid) return EXUI_INVALID;
    exui_theme_values values;
    exui_result result;
    if (boot_valid) values=boot_values;
    else if ((result=exui_theme_from_legacy(&values,n_cfg.theme_bg,n_cfg.theme_color))!=EXUI_OK) return result;
    uint8_t seed[32] __attribute__((aligned(64)));
    if (se_rng_pseudo(seed,sizeof(seed))) return EXUI_UNAVAILABLE;
    uint64_t epoch=read64(seed);local_origin=read64(seed+8);
    memset(seed,0,sizeof(seed));
    if (!epoch || !local_origin) return EXUI_UNAVAILABLE;
    result=exui_theme_owner_init(&theme,epoch,&values,NYX_THEME_FIELDS,persist_theme,NULL);
    if (result!=EXUI_OK) return result;
    exui_registry_init(&registry);exui_router_init(&router);
    if ((result=exui_register_platform(&registry))!=EXUI_OK) return result;
    if ((result=exui_register_setup(&registry))!=EXUI_OK) return result;
    exui_provider provider={"exoboot.theme",NULL,theme_read,theme_change};
    if ((result=exui_bind(&registry,&provider))!=EXUI_OK) return result;
    access=(exui_access){EXUI_ENV_BOOT,EXUI_CAP_THEME|EXUI_CAP_MEAPI,
        EXUI_PERM_READ|EXUI_PERM_CONFIGURE|EXUI_PERM_OWNER|EXUI_PERM_LOCAL,epoch,0};
    if ((result=exui_open(&router,&registry,"exoboot/home"))!=EXUI_OK) return result;
    n_cfg.theme_bg=values.value[EXUI_THEME_LEGACY_BG];
    n_cfg.theme_color=values.value[EXUI_THEME_LEGACY_HUE];
    previous_clock=get_tmr_ms();clock_ms=previous_clock;
    ready=1;
    exo_usb_admin_set_interface(authenticated_exchange,disconnected);
    memset(&boot_values,0,sizeof(boot_values));boot_seen=boot_valid=0;
    return EXUI_OK;
}

int exo_interface_ready(void) { return ready; }
exui_registry *exo_interface_registry(void) { return ready?&registry:NULL; }
exui_router *exo_interface_router(void) { return ready?&router:NULL; }
const exui_access *exo_interface_access(void) { return ready?&access:NULL; }
const exui_theme_snapshot *exo_interface_theme_snapshot(void) { return ready?&theme.live:NULL; }
uint32_t exo_interface_theme_rgb(unsigned field)
{
    if (ready && field<EXUI_THEME_FIELD_COUNT) return theme.live.values.value[field];
    exui_theme_values defaults;exui_theme_defaults(&defaults);
    return field<EXUI_THEME_FIELD_COUNT?defaults.value[field]:0;
}

void exo_interface_attach_renderer(void (*apply)(const exui_theme_values *))
{
    render_theme=apply;rendered_revision=0;exo_interface_tick();
}

void exo_interface_set_write_gate(int (*allowed)(void)) { write_allowed=allowed; }

void exo_interface_tick(void)
{
    if (!ready) return;
    uint32_t now=get_tmr_ms();clock_ms+=(uint32_t)(now-previous_clock);previous_clock=now;
    exui_theme_event cancelled;
    (void)exui_theme_tick(&theme,clock_ms,&cancelled);
    if (local_editor_alive && theme.live.editing_origin==local_origin &&
        theme.live.transaction==local_transaction)
        (void)exui_theme_touch(&theme,local_origin,local_transaction);
    if (render_theme && rendered_revision!=theme.live.version.revision) {
        render_theme(&theme.live.values);rendered_revision=theme.live.version.revision;
    }
}

static exui_result local_apply(exui_theme_operation operation,uint64_t changed,const exui_theme_values *values)
{
    if (!ready) return EXUI_UNAVAILABLE;
    if (!local_transaction || local_request==UINT64_MAX) return EXUI_CAPACITY;
    exui_theme_request request={0};exui_theme_event event;
    request.operation=operation;request.expected=theme.live.version;
    request.origin=local_origin;request.request_id=++local_request;
    request.transaction=local_transaction;request.changed=changed;
    if (values) request.values=*values;
    exo_interface_tick();
    return exui_theme_apply(&theme,&request,&event);
}

exui_result exo_interface_editor_begin(void)
{
    if (!ready) return EXUI_UNAVAILABLE;
    if (nyx_options_get_ini_changes_made() || exo_interface_dirty()) return EXUI_BUSY;
    if (theme.live.editing_origin) return EXUI_BUSY;
    if (local_transaction==UINT64_MAX) return EXUI_CAPACITY;
    ++local_transaction;
    exui_result result=local_apply(EXUI_THEME_PREVIEW,THEME_BIT(EXUI_THEME_LEGACY_BG),&theme.live.values);
    if (result==EXUI_OK) local_editor_alive=1;
    return result;
}

exui_result exo_interface_editor_legacy(uint32_t background,uint32_t hue)
{
    if (!ready || theme.live.editing_origin!=local_origin || theme.live.transaction!=local_transaction)
        return EXUI_CONFLICT;
    exui_theme_values values;
    exui_result result=exui_theme_from_legacy(&values,background,hue);
    return result==EXUI_OK?local_apply(EXUI_THEME_PREVIEW,NYX_THEME_FIELDS,&values):result;
}

exui_result exo_interface_editor_finish(exui_theme_operation operation)
{
    if (operation!=EXUI_THEME_SAVE && operation!=EXUI_THEME_CANCEL) return EXUI_INVALID;
    if (!ready) return EXUI_UNAVAILABLE;
    if (!theme.live.editing_origin && operation==EXUI_THEME_CANCEL) { local_editor_alive=0;return EXUI_OK; }
    exui_result result=local_apply(operation,0,NULL);
    if (result==EXUI_OK) local_editor_alive=0;
    return result;
}

exui_result exo_interface_editor_restore(void)
{
    if (!ready) return EXUI_UNAVAILABLE;
    if (theme.live.editing_origin) {
        exui_result cancelled=exo_interface_editor_finish(EXUI_THEME_CANCEL);
        if (cancelled!=EXUI_OK) return cancelled;
    }
    exui_result result=local_apply(EXUI_THEME_RESTORE,0,NULL);
    if (result!=EXUI_OK) return result;
    return exo_interface_editor_begin();
}
