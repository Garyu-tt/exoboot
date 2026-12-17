/*
 * Copyright (c) 2018-2026 CTCaer
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms and conditions of the GNU General Public License,
 * version 2, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <stdlib.h>

#include <bdk.h>
#include <storage/config_commit.h>

#include "gui.h"
#include "overlays/modal.h"
#include "overlays/file_picker.h"
#include "widgets/status.h"
#include "widgets/wlan_keyboard.h"
#include "widgets/wlan_profiles_store.h"
#include "widgets/wlan_draft.h"
#include "widgets/wlan_draft_diff.h"
#include "widgets/wlan_draft_add.h"
#include "widgets/wlan_draft_scan.h"
#include "widgets/input_origin.h"
#include "widgets/stick_nav.h"
#include "widgets/ui_timing.h"
#include "widgets/viewport.h"
#include "widgets/home_telemetry.h"
#include "widgets/storage_telemetry.h"
#include "widgets/link_telemetry.h"
#include "widgets/telemetry_registry.h"
#include "widgets/telemetry_engine.h"
#ifdef EXO_ACTMON_DIAG_EXPERIMENTAL
#include "widgets/actmon_service.h"
#endif
#include "widgets/telemetry_wire.h"
#include <libs/lvgl/lv_draw/lv_draw_line.h>
#include <mem/heap.h>
#include <thermal/tmp451.h>
#include <thermal/fan.h>
#include <soc/clock.h>
#include <soc/actmon.h>
#include "widgets/ipmi_settings.h"
#include "widgets/ipmi_store.h"
#include "gui_emummc_tools.h"
#include "gui_tools.h"
#include "gui_info.h"
#include "gui_options.h"
#include <libs/lvgl/lv_themes/lv_theme_hekate.h>
#include <libs/lvgl/lvgl.h>
#include <libs/lvgl/lv_objx/exo_scroll_math.h>
#include "../gfx/logos-gui.h"

#include "../config.h"
#include "../interface_owner.h"
#include "shared_navigation.h"
#include <libs/fatfs/ff.h>
#include "../../../exoboot/storage/fatfs_raw.h"
#include "../../../exoboot/storage/image_path.h"
#include "../../../exoboot/storage/el_torito.h"
#include "../../../exoboot/storage/qcow2_ro.h"
#include "../../../exoboot/storage/partition_inspect.h"
#include "../../../exoboot/remote/export.h"
#include "../../../exoboot/core/nyx_boot_sd.h"
#include "../../../exoboot/core/nyx_ab_sd.h"
#include "../../../exoboot/core/nyx_ab_confirm.h"
#include <exo_ui_theme.h>
#include <usb/usbd.h>
#include <net/meapi_wlan.h>
#include <net/meapi_pcie_supply.h>
#include <net/meapi_uphy_clock.h>
#include <net/meapi_uphy_prepare_bdk.h>
#include <power/max77620.h>
#include <soc/i2c.h>
#include "../../../bootloader/skrillex_route.h"

extern volatile boot_cfg_t *b_cfg;
extern volatile nyx_storage_t *nyx_str;

extern lv_res_t launch_payload(lv_obj_t *list);

static bool disp_init_done = false;
/* The refresh task owns the staging buffer and VIC submission serially.
 * Counters measure software rendering/presentation, not panel scanout. */
static bool disp_vic_ready, disp_dirty, disp_first_draw;
static u32 disp_retry_at;
static struct {
	u32 frames, failures, pending_rects, last_rects, last_pixels;
	u32 render_ms, present_us, max_present_us;
} disp_stats;
static struct exo_ui_timing disp_work;
static struct exo_ui_poll_timing pad_poll_timing, touch_poll_timing, remote_poll_timing;
static bool do_auto_reload = false;
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
/* Full-fan fail-safe survives the blocked job and subsequent GUI ticks.  It
 * is released only after checked CPU cleanup and a fresh sensor sample. */
static bool exo_linux_direct14_fan_hold = false;
#endif

lv_style_t hint_small_style;
lv_style_t hint_small_style_white;
lv_style_t monospace_text;

/* Bind only static-lifetime LVGL styles. Rendering reads the single owner's
 * live values; an update changes colors in place and invalidates existing
 * objects, without closing windows or recreating the KVM/display pipeline. */
static struct {
	lv_style_t *style;
	unsigned background, text, border;
} exo_theme_styles[64];
static unsigned exo_theme_style_count;
#define NO_THEME_ROLE EXUI_THEME_FIELD_COUNT

static void _exo_theme_style_apply(unsigned index)
{
	lv_style_t *style=exo_theme_styles[index].style;
	unsigned role=exo_theme_styles[index].background;
	if (role<EXUI_THEME_FIELD_COUNT) {
		style->body.main_color=LV_COLOR_HEX(exo_interface_theme_rgb(role));
		style->body.grad_color=style->body.main_color;
	}
	role=exo_theme_styles[index].text;
	if (role<EXUI_THEME_FIELD_COUNT) style->text.color=LV_COLOR_HEX(exo_interface_theme_rgb(role));
	role=exo_theme_styles[index].border;
	if (role<EXUI_THEME_FIELD_COUNT) style->body.border.color=LV_COLOR_HEX(exo_interface_theme_rgb(role));
}

static void _exo_theme_style(lv_style_t *style,unsigned background,unsigned text,unsigned border)
{
	unsigned i=0;
	while (i<exo_theme_style_count && exo_theme_styles[i].style!=style) i++;
	if (i==exo_theme_style_count) {
		if (i==sizeof(exo_theme_styles)/sizeof(exo_theme_styles[0])) return;
		exo_theme_style_count++;
	}
	exo_theme_styles[i].style=style;exo_theme_styles[i].background=background;
	exo_theme_styles[i].text=text;exo_theme_styles[i].border=border;
	if (exo_interface_ready()) _exo_theme_style_apply(i);
}

void exo_interface_style_bind(lv_style_t *style,unsigned background,unsigned text,unsigned border)
{
	_exo_theme_style(style,background,text,border);
}

lv_obj_t *payload_list;
lv_obj_t *autorcm_btn;
lv_obj_t *close_btn;

lv_img_dsc_t *icon_switch;
lv_img_dsc_t *icon_payload;
lv_img_dsc_t *icon_lakka;

lv_img_dsc_t *hekate_bg;

lv_style_t btn_transp_rel, btn_transp_pr, btn_transp_tgl_rel, btn_transp_tgl_pr, btn_transp_ina;
lv_style_t ddlist_transp_bg, ddlist_transp_sel;
lv_style_t tabview_btn_pr, tabview_btn_tgl_pr;

lv_style_t mbox_darken;

char *text_color;

typedef struct _jc_lv_driver_t
{
	lv_indev_t *indev_jc;
	lv_indev_t *indev_touch;
// Preserve the original minimum calibration duration at the faster cadence.
#define JC_CAL_MAX_STEPS ((264 + LV_INDEV_READ_PERIOD - 1) / LV_INDEV_READ_PERIOD)
#define JC_CURSOR_DIV ((30 * 33 + LV_INDEV_READ_PERIOD / 2) / LV_INDEV_READ_PERIOD)
	u32 calibration_step;
	u16 cx_max;
	u16 cx_min;
	u16 cy_max;
	u16 cy_min;
	s16 pos_x;
	s16 pos_y;
	s16 pos_last_x;
	s16 pos_last_y;
	lv_obj_t *cursor;
	lv_obj_t *focus_ring; /* Decorative only. */
	u32 cursor_timeout;
	bool cursor_hidden;
	u32 console_timeout;
	u32 dpad_previous;
	u32 dpad_time;
	unsigned stick_direction;
	u32 inspector_scroll_time;
	bool confirm_previous;
	lv_obj_t *dpad_focus; /* Identity only; validate with live hit testing before use. */
	bool dpad_block_press;
	bool back_held;
} jc_lv_driver_t;

static jc_lv_driver_t jc_drv_ctx;

gui_status_bar_ctx status_bar;
static lv_obj_t *exo_status_links;
static void _exo_status_update_links(void);
static void _exo_drawer_refresh_status(void);
static void _exo_home_sample(void);
static struct exo_tm_registry exo_telemetry;
static struct exo_tm_engine exo_telemetry_engine;

static u32 _exo_telemetry_snapshot(u32 version,u32 offset,u32 anchor,u8 *out,u32 cap)
{
    if(version==4)return (u32)exo_tm_wire_page(&exo_telemetry,offset,anchor,get_tmr_ms(),out,cap);
    return (u32)exo_tm_wire_snapshot_version(&exo_telemetry,version,get_tmr_ms(),out,cap);
}
static u32 _exo_telemetry_history(u32 id,u32 age,u32 limit,u32 anchor,u8 *out,u32 cap)
{
    return (u32)exo_tm_wire_history(&exo_telemetry,id,age,limit,anchor,get_tmr_ms(),out,cap);
}
static void _exo_link_render(void);

static int _nyx_vic_configure(void)
{
	vic_surface_t vic_sfc;
	vic_sfc.src_buf  = NYX_FB2_ADDRESS;
	vic_sfc.dst_buf  = NYX_FB_ADDRESS;
	vic_sfc.width    = 1280;
	vic_sfc.height   = 720;
	vic_sfc.pix_fmt  = VIC_PIX_FORMAT_X8R8G8B8;
	vic_sfc.rotation = VIC_ROTATION_270;

	// Set hardware rotation via VIC and propagate hardware timeouts.
	if (vic_init()) return 1;
	return vic_set_surface_checked(&vic_sfc);
}

static void _nyx_disp_first_present(void)
{
	// Turn off backlight only after a completed first composition.
	display_backlight_brightness(0, 1000);

	// Switch to new window configuration.
	display_init_window_a_pitch_vic();

	// Enable logging on window D.
	display_init_window_d_console();

	// Switch back the backlight.
	display_backlight_brightness(h_cfg.backlight > 20 ? h_cfg.backlight - 20 : 0, 1000);
	disp_init_done = true;
}

static void _save_log_to_bmp(char *fname)
{
	u32 *fb_ptr = (u32 *)LOG_FB_ADDRESS;

	// Check if there's log written.
	bool log_changed = false;
	for (u32 i = 0; i < 0xCD000; i++)
	{
		if (fb_ptr[i] != 0)
		{
			log_changed = true;
			break;
		}
	}

	if (!log_changed)
		return;

	const u32 file_size = LOG_FB_SZ + 0x36;
	u8 *bitmap = malloc(file_size);

	// Reconstruct FB for bottom-top, landscape bmp. Rotation: 656x1280 -> 1280x656.
	u32 *fb = malloc(LOG_FB_SZ);
	for (int x = 1279; x > - 1; x--)
	{
		for (int y = 655; y > -1; y--)
			fb[y * 1280 + x] = *fb_ptr++;
	}

	manual_system_maintenance(true);

	memcpy(bitmap + 0x36, fb, LOG_FB_SZ);

	typedef struct _bmp_t
	{
		u16 magic;
		u32 size;
		u32 rsvd;
		u32 data_off;
		u32 hdr_size;
		u32 width;
		u32 height;
		u16 planes;
		u16 pxl_bits;
		u32 comp;
		u32 img_size;
		u32 res_h;
		u32 res_v;
		u64 rsvd2;
	} __attribute__((packed)) bmp_t;

	bmp_t *bmp = (bmp_t *)bitmap;

	bmp->magic    = 0x4D42;
	bmp->size     = file_size;
	bmp->rsvd     = 0;
	bmp->data_off = 0x36;
	bmp->hdr_size = 40;
	bmp->width    = 1280;
	bmp->height   = 656;
	bmp->planes   = 1;
	bmp->pxl_bits = 32;
	bmp->comp     = 0;
	bmp->img_size = LOG_FB_SZ;
	bmp->res_h    = 2834;
	bmp->res_v    = 2834;
	bmp->rsvd2    = 0;

	char path[0x80];
	strcpy(path, "bootloader/screenshots");
	s_printf(path + strlen(path), "/nyx%s_log.bmp", fname);
	sd_save_to_file(bitmap, file_size, path);

	free(bitmap);
	free(fb);
}

static void _save_fb_to_bmp()
{
	// Disallow screenshots if less than 2s passed.
	static u32 timer = 0;
	if (get_tmr_ms() < timer)
		return;

	if (do_auto_reload)
		goto exit;

	// Invalidate data.
	bpmp_mmu_maintenance(BPMP_MMU_MAINT_INVALID_WAY, false);

	const u32 file_size = NYX_FB_SZ + 0x36;
	u8 *bitmap = malloc(file_size);
	u32 *fb = malloc(NYX_FB_SZ);
	u32 *fb_ptr = (u32 *)NYX_FB2_ADDRESS;
	u32 line_bytes = 1280 * sizeof(u32);

	// Reconstruct FB for bottom-top, landscape bmp. No rotation.
	for (int y = 719; y > -1; y--)
	{
		memcpy(&fb[y * 1280], fb_ptr, line_bytes);
		fb_ptr += line_bytes / sizeof(u32);
	}

	// Create notification box.
	lv_obj_t * mbox = lv_mbox_create(lv_layer_top(), NULL);
	lv_mbox_set_recolor_text(mbox, true);
	lv_mbox_set_text(mbox, SYMBOL_CAMERA"  #FFDD00 Saving screenshot...#");
	lv_obj_set_width(mbox, LV_DPI * 4);
	lv_obj_set_top(mbox, true);
	lv_obj_align(mbox, NULL, LV_ALIGN_IN_TOP_LEFT, 0, 0);

	// Capture effect.
	display_backlight_brightness(255, 100);
	msleep(150);
	display_backlight_brightness(h_cfg.backlight - 20, 100);

	manual_system_maintenance(true);

	memcpy(bitmap + 0x36, fb, NYX_FB_SZ);

	typedef struct _bmp_t
	{
		u16 magic;
		u32 size;
		u32 rsvd;
		u32 data_off;
		u32 hdr_size;
		u32 width;
		u32 height;
		u16 planes;
		u16 pxl_bits;
		u32 comp;
		u32 img_size;
		u32 res_h;
		u32 res_v;
		u64 rsvd2;
	} __attribute__((packed)) bmp_t;

	bmp_t *bmp = (bmp_t *)bitmap;

	bmp->magic    = 0x4D42;
	bmp->size     = file_size;
	bmp->rsvd     = 0;
	bmp->data_off = 0x36;
	bmp->hdr_size = 40;
	bmp->width    = 1280;
	bmp->height   = 720;
	bmp->planes   = 1;
	bmp->pxl_bits = 32;
	bmp->comp     = 0;
	bmp->img_size = NYX_FB_SZ;
	bmp->res_h    = 2834;
	bmp->res_v    = 2834;
	bmp->rsvd2    = 0;

	sd_mount();

	char path[0x80];

	strcpy(path, "bootloader");
	f_mkdir(path);
	strcat(path, "/screenshots");
	f_mkdir(path);

	// Create date/time name.
	char fname[32];
	rtc_time_t time;
	max77620_rtc_get_time_adjusted(&time);
	s_printf(fname, "%04d%02d%02d_%02d%02d%02d", time.year, time.month, time.day, time.hour, time.min, time.sec);
	s_printf(path + strlen(path), "/nyx%s.bmp", fname);

	// Save screenshot and log.
	int res = sd_save_to_file(bitmap, file_size, path);
	if (!res)
		_save_log_to_bmp(fname);

	sd_unmount();

	free(bitmap);
	free(fb);

	if (!res)
		lv_mbox_set_text(mbox, SYMBOL_CAMERA"  #96FF00 Screenshot saved!#");
	else
		lv_mbox_set_text(mbox, SYMBOL_WARNING"  #FFDD00 Screenshot failed!#");
	manual_system_maintenance(true);
	lv_mbox_start_auto_close(mbox, 4000);

exit:
	// Set timer to 2s.
	timer = get_tmr_ms() + 2000;
}

/* User-triggered single-frame recording. Uses the same non-rotated
 * framebuffer as Nyx's BMP screenshot; no USB or background capture. */
static int _exo_frame_file_sink(void *ctx, const void *data, size_t n)
{
	UINT done = 0;
	return f_write((FIL *)ctx, data, (UINT)n, &done) != FR_OK || done != n;
}

static lv_res_t _exo_save_frame(lv_obj_t *btn)
{
	(void)btn;
	const char *status = "EXR snapshot unavailable.";
	char path[96] = {0};
	unsigned char *snapshot = NULL, *allocation = NULL;
	bool mounted_here = false;
	if (!disp_init_done || do_auto_reload)
		goto notify;
	snapshot = malloc(NYX_FB_SZ);
	allocation = malloc(EXO_REMOTE_MAX_PAYLOAD + EXO_REMOTE_HEADER + 4095u);
	if (!snapshot || !allocation)
	{
		status = "Not enough memory for EXR snapshot.";
		goto notify;
	}
	unsigned char *packet = (unsigned char *)(((uintptr_t)allocation + 4095u) & ~(uintptr_t)4095u);
	bpmp_mmu_maintenance(BPMP_MMU_MAINT_INVALID_WAY, false);
	memcpy(snapshot, (const void *)NYX_FB2_ADDRESS, NYX_FB_SZ);
	mounted_here = !sd_get_card_mounted();
	if (mounted_here && sd_mount())
	{
		status = "SD mount failed.";
		goto notify;
	}
	FRESULT fr = f_mkdir("bootloader/screenshots");
	if (fr != FR_OK && fr != FR_EXIST)
	{
		status = "Cannot open screenshots directory.";
		goto notify;
	}
	rtc_time_t time;
	max77620_rtc_get_time_adjusted(&time);
	s_printf(path, "bootloader/screenshots/exoboot%04d%02d%02d_%02d%02d%02d.exr",
		time.year, time.month, time.day, time.hour, time.min, time.sec);
	FIL file;
	fr = f_open(&file, path, FA_WRITE | FA_CREATE_NEW);
	if (fr != FR_OK)
	{
		status = fr == FR_EXIST ? "EXR already exists; no overwrite." : "Cannot create EXR recording.";
		goto notify;
	}
	struct exo_fb_view view = {snapshot, NYX_FB_SZ, 1280u * 4u, 1280, 720, EXO_FB_XRGB8888_LE};
	int rc = exo_frame_export(&view, get_tmr_ms(), packet,
		EXO_REMOTE_MAX_PAYLOAD + EXO_REMOTE_HEADER, _exo_frame_file_sink, &file);
	FRESULT sync_result = f_sync(&file);
	FRESULT close_result = f_close(&file);
	status = !rc && sync_result == FR_OK && close_result == FR_OK ?
		"EXR snapshot saved in bootloader/screenshots." :
		"EXR write failed; a partial recording may remain.";
notify:
	if (mounted_here)
		sd_unmount();
	free(snapshot);
	free(allocation);
	lv_obj_t *mbox = lv_mbox_create(lv_layer_top(), NULL);
	lv_mbox_set_text(mbox, status);
	lv_obj_set_width(mbox, LV_HOR_RES / 2);
	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);
	lv_mbox_start_auto_close(mbox, 4000);
	return LV_RES_OK;
}

static void _disp_fb_flush(int32_t x1, int32_t y1, int32_t x2, int32_t y2, const lv_color_t *color_p)
{
	// Draw to intermediate non-rotated framebuffer.
	gfx_set_rect_pitch((u32 *)NYX_FB2_ADDRESS, (u32 *)color_p, 1280, x1, y1, x2, y2);

	// Release the VDB after copying, not after a full-frame composition.
	disp_dirty = true;
	++disp_stats.pending_rects;
	if ((x2 - x1 + 1) > 600) disp_first_draw = true;
	lv_flush_ready();
}

/* LVGL calls the monitor after every dirty region has been flushed.
 * Never leave a timed-out engine reading the staging buffer on return. */
static void _disp_refresh_complete(uint32_t render_ms, uint32_t pixels)
{
	if (!disp_dirty || !disp_first_draw || do_auto_reload) return;
	u32 now = get_tmr_ms();
	if (!disp_vic_ready && disp_stats.failures &&
	    (s32)(now - disp_retry_at) < 0) return;
	u32 start = get_tmr_us();
	if (!disp_vic_ready)
	{
		if (_nyx_vic_configure()) goto failed;
		disp_vic_ready = true;
	}
	/* Publish CPU-written staging pixels before the VIC reads them. */
	bpmp_mmu_maintenance(BPMP_MMU_MAINT_CLEAN_WAY, false);
	if (vic_compose() || vic_wait_idle()) goto failed;
	disp_stats.present_us = get_tmr_us() - start;
	if (disp_stats.present_us > disp_stats.max_present_us)
		disp_stats.max_present_us = disp_stats.present_us;
	++disp_stats.frames;
	disp_stats.render_ms = render_ms;
	exo_ui_timing_record(&disp_work, render_ms, disp_stats.present_us);
	disp_stats.last_pixels = pixels;
	disp_stats.last_rects = disp_stats.pending_rects;
	disp_stats.pending_rects = 0;
	disp_dirty = false;
	if (!disp_init_done) _nyx_disp_first_present();
	return;
failed:
	/* Existing BDK teardown asserts the VIC reset and gates its clock.
	 * Reconfigure no sooner than one second on a later dirty refresh. */
	vic_end();
	disp_vic_ready = false;
	++disp_stats.failures;
	disp_retry_at = get_tmr_ms() + 1000;
}

static touch_event_t touchpad;
static bool touch_enabled;
static bool console_enabled = false;

static void _exo_hide_focus_ring(void)
{
	if (jc_drv_ctx.focus_ring && !lv_obj_get_hidden(jc_drv_ctx.focus_ring))
		lv_obj_set_hidden(jc_drv_ctx.focus_ring, true);
}

static void _exo_clear_focus(void)
{
	jc_drv_ctx.dpad_focus = NULL;
	_exo_hide_focus_ring();
}

static u32 exo_local_input_at;
#ifdef EXO_LD16_WINDOW
static u32 exo_ld16_last_activity;
#endif
static struct io_context touch_origin,pad_origin,pointer_origin;
static enum io_origin touch_sample,pad_sample;
static lv_indev_t *remote_pointer_indev;
static enum io_origin _exo_input_origin(lv_obj_t *target)
{
    lv_indev_t *active=lv_indev_get_act();
    if(!active)return IO_UNKNOWN;
    uint32_t serial=lv_indev_get_reset_serial();
    int native=lv_indev_is_pointer_release(target);
    if(active==jc_drv_ctx.indev_touch)return io_context_take(&touch_origin,serial,native);
    if(active==jc_drv_ctx.indev_jc)return io_context_take(&pad_origin,serial,native);
    if(active==remote_pointer_indev)return io_context_take(&pointer_origin,serial,native);
    return IO_UNKNOWN;
}
static bool _exo_remote_pointer_read(lv_indev_data_t *data)
{
    exo_ui_poll_record(&remote_poll_timing, get_tmr_us());
#ifdef EXO_R228_PROFILE14_LAB
    if(!exo_usb_linux_direct14_assets_idle()){
        exo_usb_admin_cancel_pointer();
        data->point.x=data->point.y=0;
        data->state=LV_INDEV_STATE_REL;
        io_context_sample(&pointer_origin,lv_indev_get_reset_serial(),
            IO_UNKNOWN,false);
        return false;
    }
#endif
    u32 x=0,y=0;
    if(touchpad.touch||(u32)(get_tmr_ms()-exo_local_input_at)<200u)
        exo_usb_admin_cancel_pointer();
    int pressed=exo_usb_admin_pointer(&x,&y);
    data->point.x=x;data->point.y=y;
    data->state=pressed?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;
    io_context_sample(&pointer_origin,lv_indev_get_reset_serial(),IO_REMOTE_POINTER,pressed!=0);
    return false;
}
static bool _fts_touch_read_raw(lv_indev_data_t *data)
{
	if (!touch_enabled)
		return false;

	int res = touch_poll(&touchpad);
    if(!res)touch_sample=IO_TOUCH;

	// Take a screenshot if 3rd finger.
	if (touchpad.finger > 2)
	{
		touch_sample=IO_UNKNOWN;
		_save_fb_to_bmp();

		data->state = LV_INDEV_STATE_REL;
		return false;
	}

	if (console_enabled)
	{
		// If no event, keep last debug message.
		if (res)
			return false;

		// Print input debugging in console.
		gfx_con_getpos(&gfx_con.savedx, &gfx_con.savedy, &gfx_con.savedcol);
		gfx_con_setpos(32, 638, GFX_COL_AUTO);
		gfx_con.fntsz = 8;
		gfx_printf("x: %4d, y: %4d | z: %3d | ", touchpad.x, touchpad.y, touchpad.z);
		gfx_printf("0: %02X, 1: %02X, 2: %02X, ", touchpad.raw[0], touchpad.raw[1], touchpad.raw[2]);
		gfx_printf("3: %02X, 4: %02X, 5: %02X, 6: %02X",
			touchpad.raw[3], touchpad.raw[4], touchpad.raw[5], touchpad.raw[6]);
		gfx_con_setpos(gfx_con.savedx, gfx_con.savedy, gfx_con.savedcol);
		gfx_con.fntsz = 16;

		return false;
	}

	// Always set touch points.
	data->point.x = touchpad.x;
	data->point.y = touchpad.y;

	// Decide touch enable.
	if (touchpad.touch)
	{
        exo_local_input_at=get_tmr_ms();
		_exo_clear_focus();
		data->state = LV_INDEV_STATE_PR;
	}
	else
		data->state = LV_INDEV_STATE_REL;

	return false; // No buffering so no more data read.
}

static bool _fts_touch_read(lv_indev_data_t *data)
{
    exo_ui_poll_record(&touch_poll_timing, get_tmr_us());
    touch_sample=IO_UNKNOWN;touch_origin.gesture.released=IO_UNKNOWN;
#ifdef EXO_R228_PROFILE14_LAB
    if(!exo_usb_linux_direct14_assets_idle()){
        touchpad.touch=false;
        data->state=LV_INDEV_STATE_REL;
        io_context_sample(&touch_origin,lv_indev_get_reset_serial(),
            IO_UNKNOWN,false);
        return false;
    }
#endif
    bool more=_fts_touch_read_raw(data);
    io_context_sample(&touch_origin,lv_indev_get_reset_serial(),console_enabled?IO_UNKNOWN:touch_sample,data->state==LV_INDEV_STATE_PR);
    return more;
}

/* Match LVGL pointer hit testing, including modal occlusion. Never call
 * a focused action directly: the pointer driver owns press/release. */
static lv_obj_t *_exo_hit(lv_obj_t *obj, int x, int y)
{
	lv_area_t a;
	if (lv_obj_get_hidden(obj))
		return NULL;
	lv_obj_get_coords(obj, &a);
	if (x < a.x1 || x > a.x2 || y < a.y1 || y > a.y2)
		return NULL;
	for (lv_obj_t *child = lv_obj_get_child(obj, NULL); child;
	     child = lv_obj_get_child(obj, child))
	{
		lv_obj_t *hit = _exo_hit(child, x, y);
		if (hit)
			return hit;
	}
	return lv_obj_get_click(obj) ? obj : NULL;
}

static lv_obj_t *_exo_live_hit(int x, int y)
{
	lv_obj_t *hit = _exo_hit(lv_layer_top(), x, y);
	return hit ? hit : _exo_hit(lv_scr_act(), x, y);
}

/* Resolve a remembered close button only through the current object tree.
 * A modal or disabled window must not be bypassed by the physical B key. */
static lv_obj_t *_exo_detail_back_target(void);
static lv_obj_t *_exo_find_live(lv_obj_t *root, const lv_obj_t *target)
{
	if (lv_obj_get_hidden(root))
		return NULL;
	if (root == target)
		return root;
	for (lv_obj_t *child = lv_obj_get_child(root, NULL); child;
	     child = lv_obj_get_child(root, child))
	{
		lv_obj_t *found = _exo_find_live(child, target);
		if (found)
			return found;
	}
	return NULL;
}

static bool _exo_selectable(lv_obj_t *obj)
{
	if (!obj || !lv_obj_get_click(obj))
		return false;
	lv_obj_type_t type;
	lv_obj_get_type(obj, &type);
	for (unsigned i = 0; i < LV_MAX_ANCESTOR_NUM && type.type[i]; i++)
		if (!strcmp(type.type[i], "lv_btn"))
			return lv_btn_get_state(obj) != LV_BTN_STATE_INA &&
			       lv_btn_get_action(obj, LV_BTN_ACTION_CLICK);
	return false;
}

/* Validate the remembered identity through live hit testing before
 * dereferencing it; clip the outline to every ancestor. */
static bool _exo_refresh_focus_ring(void)
{
	lv_obj_t *target = _exo_live_hit(jc_drv_ctx.pos_x, jc_drv_ctx.pos_y);
	if (!jc_drv_ctx.focus_ring || !jc_drv_ctx.dpad_focus ||
	    target != jc_drv_ctx.dpad_focus || !_exo_selectable(target))
	{
		_exo_hide_focus_ring();
		return false;
	}

	lv_area_t a, clip;
	lv_obj_get_coords(target, &a);
	for (lv_obj_t *p = lv_obj_get_parent(target); p; p = lv_obj_get_parent(p))
	{
		lv_obj_get_coords(p, &clip);
		if (a.x1 < clip.x1) a.x1 = clip.x1;
		if (a.y1 < clip.y1) a.y1 = clip.y1;
		if (a.x2 > clip.x2) a.x2 = clip.x2;
		if (a.y2 > clip.y2) a.y2 = clip.y2;
	}
	if (a.x1 < 0) a.x1 = 0;
	if (a.y1 < 0) a.y1 = 0;
	if (a.x2 >= LV_HOR_RES) a.x2 = LV_HOR_RES - 1;
	if (a.y2 >= LV_VER_RES) a.y2 = LV_VER_RES - 1;
	if (a.x2 < a.x1 || a.y2 < a.y1)
	{
		_exo_hide_focus_ring();
		return false;
	}

	lv_obj_t *ring = jc_drv_ctx.focus_ring;
	lv_area_t old;
	lv_obj_get_coords(ring, &old);
	if (old.x1 != a.x1 || old.y1 != a.y1)
		lv_obj_set_pos(ring, a.x1, a.y1);
	if (lv_obj_get_width(ring) != a.x2 - a.x1 + 1 ||
	    lv_obj_get_height(ring) != a.y2 - a.y1 + 1)
		lv_obj_set_size(ring, a.x2 - a.x1 + 1, a.y2 - a.y1 + 1);
	if (lv_obj_get_hidden(ring))
		lv_obj_set_hidden(ring, false);
	return true;
}

typedef struct {
	int x, y, dx, dy;
	int score, next_x, next_y;
	lv_obj_t *current, *next;
} exo_focus_search_t;

static void _exo_find_focus(lv_obj_t *obj, exo_focus_search_t *q)
{
	if (lv_obj_get_hidden(obj))
		return;
	if (obj != q->current && _exo_selectable(obj))
	{
		lv_area_t a;
		lv_obj_get_coords(obj, &a);
		int x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
		int vx = x - q->x, vy = y - q->y;
		int forward = vx * q->dx + vy * q->dy;
		int cross = vx * q->dy - vy * q->dx;
		if (cross < 0) cross = -cross;
		if (forward > 0 && x >= 0 && x < LV_HOR_RES &&
		    y >= 0 && y < LV_VER_RES)
		{
			int score = forward + 4 * cross;
			if (score < q->score && _exo_live_hit(x, y) == obj)
			{
				q->score = score;
				q->next = obj;
				q->next_x = x;
				q->next_y = y;
			}
		}
	}
	for (lv_obj_t *child = lv_obj_get_child(obj, NULL); child;
	     child = lv_obj_get_child(obj, child))
		_exo_find_focus(child, q);
}

/* A live current hit is the authority for the scroll scope. Do not search
 * inactive tabs, sibling windows, or unported nested scrolling widgets. */
static lv_obj_t *_exo_focus_page(lv_obj_t *obj)
{
	for (lv_obj_t *p = lv_obj_get_parent(obj); p; p = lv_obj_get_parent(p))
	{
		lv_obj_type_t type;
		lv_obj_get_type(p, &type);
		for (unsigned i = 0; i < LV_MAX_ANCESTOR_NUM && type.type[i]; ++i)
			if (!strcmp(type.type[i], "lv_page"))
			{
				lv_page_ext_t *ext = lv_obj_get_ext_attr(p);
				return ext->sb.drag_track ? p : NULL;
			}
	}
	return NULL;
}

/* Offscreen candidates must be actual visible-in-tree controls belonging
 * to this scrollable. Ancestor clipping inside the content still applies. */
static void _exo_find_scroll_focus(lv_obj_t *obj, lv_obj_t *page,
                                  lv_obj_t *scrl, exo_focus_search_t *q)
{
	if (lv_obj_get_hidden(obj)) return;
	if (obj != q->current && _exo_selectable(obj) && _exo_focus_page(obj) == page)
	{
		lv_area_t a, p;
		lv_obj_get_coords(obj, &a);
		lv_obj_get_coords(page, &p);
		int x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
		bool horizontal = q->dx != 0;
		int forward = horizontal ? (x - q->x) * q->dx : (y - q->y) * q->dy;
		int cross = horizontal ? y - q->y : x - q->x;
		if (cross < 0) cross = -cross;
		bool eligible = forward > 0 && (horizontal ?
		                y >= p.y1 && y <= p.y2 && y >= 0 && y < LV_VER_RES :
		                x >= p.x1 && x <= p.x2 && x >= 0 && x < LV_HOR_RES);
		for (lv_obj_t *parent = lv_obj_get_parent(obj); eligible && parent && parent != page;
		     parent = lv_obj_get_parent(parent))
		{
			lv_area_t clip;
			lv_obj_get_coords(parent, &clip);
			eligible = x >= clip.x1 && x <= clip.x2 && y >= clip.y1 && y <= clip.y2;
		}
		bool onscreen = horizontal ? x >= p.x1 && x <= p.x2 : y >= p.y1 && y <= p.y2;
		if (eligible && (!onscreen || _exo_live_hit(x, y) == obj))
		{
			int score = forward + 4 * cross;
			if (score < q->score)
			{
				q->score = score;
				q->next = obj;
			}
		}
	}
	for (lv_obj_t *child = lv_obj_get_child(obj, NULL); child;
	     child = lv_obj_get_child(obj, child))
		_exo_find_scroll_focus(child, page, scrl, q);
}

static bool _exo_scroll_dpad_target(exo_focus_search_t *q)
{
	const bool horizontal = q->dx != 0;
	if ((!q->dy && !horizontal) || (q->dy && horizontal) ||
	    (horizontal && !exo_shared_nav_active()) || !_exo_selectable(q->current) ||
	    _exo_live_hit(q->x, q->y) != q->current)
		return false;
	lv_obj_t *page = _exo_focus_page(q->current);
	if (!page) return false;
	if (horizontal) {
		lv_area_t bounds;lv_obj_get_coords(page, &bounds);
		exui_rect detail = exo_shared_nav_detail_bounds();
		/* Only the narrowed canonical detail column gains horizontal reveal;
		 * full-screen legacy dialogs keep their original input semantics. */
		if (bounds.x1 < (int)detail.x || bounds.x2 >= LV_HOR_RES) return false;
	}
	lv_obj_t *scrl = lv_page_get_scrl(page);
	int pad = horizontal ? lv_obj_get_style(page)->body.padding.hor : lv_obj_get_style(page)->body.padding.ver;
	int viewport = (horizontal ? lv_obj_get_width(page) : lv_obj_get_height(page)) - 2 * pad;
	int content = horizontal ? lv_obj_get_width(scrl) : lv_obj_get_height(scrl);
	if (viewport <= 0 || content <= viewport) return false;
	_exo_find_scroll_focus(scrl, page, scrl, q);
	/* Vertical lists keep their old edge stop. At a horizontal edge let the
	 * existing visible-hit search return focus to the middle column. */
	if (!q->next) return !horizontal;

	lv_area_t item, area;
	lv_obj_get_coords(q->next, &item);
	lv_obj_get_coords(scrl, &area);
	int original = horizontal ? lv_obj_get_x(scrl) : lv_obj_get_y(scrl);
	int offset = exo_scroll_reveal(pad - original, viewport, content,
	                               horizontal ? item.x1 - area.x1 : item.y1 - area.y1,
	                               horizontal ? item.x2 - area.x1 + 1 : item.y2 - area.y1 + 1);
#if USE_LV_ANIMATION
	lv_anim_del(scrl, horizontal ? (lv_anim_fp_t)lv_obj_set_x : (lv_anim_fp_t)lv_obj_set_y);
#endif
	if (horizontal) lv_obj_set_x(scrl, pad - offset);else lv_obj_set_y(scrl, pad - offset);
	lv_obj_get_coords(q->next, &item);
	int x = (item.x1 + item.x2) / 2, y = (item.y1 + item.y2) / 2;
	/* A reveal never grants focus through a modal, overlay or disabled row.
	 * Restore position on rejection; there is no action callback here. */
	if (x < 0 || x >= LV_HOR_RES || y < 0 || y >= LV_VER_RES ||
	    _exo_live_hit(x, y) != q->next || !_exo_selectable(q->next))
	{
		if (horizontal) lv_obj_set_x(scrl, original);else lv_obj_set_y(scrl, original);
		q->next = NULL;
	}
	return true;
}

static bool _exo_root_dpad_target(lv_obj_t *current, int dx, int dy, lv_obj_t **target);
static bool _exo_root_focus_preview(lv_obj_t *target);

static bool _exo_native_stick_scope(void);
static bool _exo_native_seed_focus(void);
static void _exo_native_inspector_scroll(int step);

static bool _exo_dpad_move(const jc_gamepad_rpt_t *pad, u32 direction)
{
	u32 now = get_tmr_ms();
	bool changed = direction != jc_drv_ctx.dpad_previous;
	jc_drv_ctx.dpad_previous = direction;
	if (!direction || pad->a || pad->zl || pad->zr || pad->b)
		return false;
	if (!changed && (u32)(now - jc_drv_ctx.dpad_time) < 150)
		return false;
	jc_drv_ctx.dpad_time = now;
	int dx = !!(direction & (1u << 18)) - !!(direction & (1u << 19));
	int dy = !!(direction & (1u << 16)) - !!(direction & (1u << 17));
	if (dx && dy) dy = 0;
	if (!dx && !dy) return false;
	exo_focus_search_t q = {
		.x = jc_drv_ctx.pos_x, .y = jc_drv_ctx.pos_y,
		.dx = dx, .dy = dy, .score = 0x7FFFFFFF,
		.current = _exo_live_hit(jc_drv_ctx.pos_x, jc_drv_ctx.pos_y)
	};
	bool semantic = _exo_root_dpad_target(q.current, dx, dy, &q.next);
	if (!semantic)
		semantic = _exo_scroll_dpad_target(&q);
	if (!semantic)
	{
		_exo_find_focus(lv_layer_top(), &q);
		_exo_find_focus(lv_scr_act(), &q);
	}
	if (q.next)
	{
		if (!_exo_root_focus_preview(q.next))
		{
			_exo_clear_focus();
			return true;
		}
		lv_area_t a;
		lv_obj_get_coords(q.next, &a);
		jc_drv_ctx.pos_x = (a.x1 + a.x2) / 2;
		jc_drv_ctx.pos_y = (a.y1 + a.y2) / 2;
		jc_drv_ctx.dpad_focus = q.next;
		exo_setup_focus(q.next);
	}
	else if (semantic)
		return true; /* An unavailable target must not fall through to pointer movement. */
	else if (_exo_selectable(q.current))
	{
		/* Stop at an edge rather than jumping into a different control. */
		jc_drv_ctx.dpad_focus = q.current;
		exo_setup_focus(q.current);
	}
	else
	{
		/* Legacy sliders, lists and dialogs retain pointer movement. */
		jc_drv_ctx.dpad_focus = NULL;
		jc_drv_ctx.pos_x += dx * 64;
		jc_drv_ctx.pos_y += dy * 48;
	}
	return true;
}

static bool _jc_virt_mouse_read_raw(lv_indev_data_t *data)
{
	// Poll Joy-Con.
	jc_gamepad_rpt_t *jc_pad = joycon_poll();
    static bool virtual_last;
    jc_gamepad_rpt_t virtual_pad = {0};
    u16 axes[4];
    u32 remote_buttons=0,now=get_tmr_ms();
    /* Preserve short-circuit reads outside the diagnostic image. */
#define JC_BUTTONS_ACTIVE(p) ((p)->buttons & 0x00ff3fffu)
#define JC_STICK_ACTIVE(connected,x,y) ((connected) && \
    ((x)<0x500 || (x)>0xb00 || (y)<0x500 || (y)>0xb00))
#ifdef EXO_LD16_WINDOW
    bool pressed=jc_pad&&JC_BUTTONS_ACTIVE(jc_pad);
    bool left=jc_pad&&JC_STICK_ACTIVE(jc_pad->conn_l,jc_pad->lstick_x,jc_pad->lstick_y);
    bool right=jc_pad&&JC_STICK_ACTIVE(jc_pad->conn_r,jc_pad->rstick_x,jc_pad->rstick_y);
    bool physical_active=pressed||left||right;
    exo_ld16_last_activity=(pressed?1u:0u)|(jc_pad&&(jc_pad->buttons&0xc000u)?2u:0u)|
        (left?4u:0u)|(right?8u:0u)|(touchpad.touch?16u:0u);
#else
    bool physical_active=jc_pad&&(JC_BUTTONS_ACTIVE(jc_pad)||
        JC_STICK_ACTIVE(jc_pad->conn_l,jc_pad->lstick_x,jc_pad->lstick_y)||
        JC_STICK_ACTIVE(jc_pad->conn_r,jc_pad->rstick_x,jc_pad->rstick_y));
#endif
#undef JC_STICK_ACTIVE
#undef JC_BUTTONS_ACTIVE
    if(physical_active||touchpad.touch)exo_local_input_at=now;
    if(physical_active||touchpad.touch||(u32)(now-exo_local_input_at)<200u)
        exo_usb_admin_cancel_gamepad();
    bool virtual_now=exo_usb_admin_gamepad(&remote_buttons,axes);
    if(virtual_now){
        virtual_pad.buttons=remote_buttons;
        virtual_pad.lstick_x=axes[0];virtual_pad.lstick_y=axes[1];
        virtual_pad.rstick_x=axes[2];virtual_pad.rstick_y=axes[3];
        virtual_pad.conn_l=virtual_pad.conn_r=true;
        jc_pad=&virtual_pad;
        jc_drv_ctx.calibration_step=JC_CAL_MAX_STEPS;
        jc_drv_ctx.cx_min=jc_drv_ctx.cy_min=0x800-0x96;
        jc_drv_ctx.cx_max=jc_drv_ctx.cy_max=0x800+0x96;
    }else if(virtual_last){
        jc_drv_ctx.calibration_step=0;
        jc_drv_ctx.dpad_previous=0;
        jc_drv_ctx.stick_direction=0;
        jc_drv_ctx.confirm_previous=false;
        jc_drv_ctx.dpad_block_press=false;
        jc_drv_ctx.back_held=false;
        _exo_clear_focus();
        virtual_last=false;
        data->state=LV_INDEV_STATE_REL;
        return false;
    }
    virtual_last=virtual_now;
    enum io_origin source=virtual_now?IO_REMOTE_PAD:jc_pad?IO_PHYSICAL_PAD:IO_UNKNOWN;

	if (!jc_pad)
	{
		jc_drv_ctx.dpad_previous = 0;
		jc_drv_ctx.stick_direction = 0;
		jc_drv_ctx.confirm_previous = false;
		_exo_clear_focus();
		jc_drv_ctx.dpad_block_press = false;
		jc_drv_ctx.back_held = false;
		data->state = LV_INDEV_STATE_REL;
		return false;
	}

    if(!virtual_now&&jc_pad->buttons)exo_local_input_at=get_tmr_ms();
	/* Keep ordinary firmware Capture behavior. */
	if (jc_pad->cap)
	{
		_save_fb_to_bmp();
		data->state = LV_INDEV_STATE_REL;
		return false;
	}

	// Calibrate left stick.
	if (jc_drv_ctx.calibration_step != JC_CAL_MAX_STEPS)
	{
		if (n_cfg.jc_force_right)
		{
			if (jc_pad->conn_r
				&& jc_pad->rstick_x > 0x400 && jc_pad->rstick_y > 0x400
				&& jc_pad->rstick_x < 0xC00 && jc_pad->rstick_y < 0xC00)
			{
				jc_drv_ctx.calibration_step++;
				jc_drv_ctx.cx_max = jc_pad->rstick_x + 0x96;
				jc_drv_ctx.cx_min = jc_pad->rstick_x - 0x96;
				jc_drv_ctx.cy_max = jc_pad->rstick_y + 0x96;
				jc_drv_ctx.cy_min = jc_pad->rstick_y - 0x96;
				jc_drv_ctx.cursor_timeout = 0;
			}
		}
		else if (jc_pad->conn_l
			     && jc_pad->lstick_x > 0x400 && jc_pad->lstick_y > 0x400
			     && jc_pad->lstick_x < 0xC00 && jc_pad->lstick_y < 0xC00)
		{
			jc_drv_ctx.calibration_step++;
			jc_drv_ctx.cx_max = jc_pad->lstick_x + 0x96;
			jc_drv_ctx.cx_min = jc_pad->lstick_x - 0x96;
			jc_drv_ctx.cy_max = jc_pad->lstick_y + 0x96;
			jc_drv_ctx.cy_min = jc_pad->lstick_y - 0x96;
			jc_drv_ctx.cursor_timeout = 0;
		}

		if (jc_drv_ctx.calibration_step != JC_CAL_MAX_STEPS)
		{
			if (jc_pad->plus || jc_pad->minus)
				goto handle_console;

			if (console_enabled)
				goto console;

			data->state = LV_INDEV_STATE_REL;

			return false;
		}
	}

	// Re-calibrate on disconnection.
	if (n_cfg.jc_force_right && !jc_pad->conn_r)
		jc_drv_ctx.calibration_step = 0;
	else if (!n_cfg.jc_force_right && !jc_pad->conn_l)
		jc_drv_ctx.calibration_step = 0;

	// Set button presses.
	if (jc_pad->a || jc_pad->zl || jc_pad->zr)
		data->state = LV_INDEV_STATE_PR;
	else
		data->state = LV_INDEV_STATE_REL;

	// Enable console.
	if (jc_pad->plus || jc_pad->minus)
	{
handle_console:
		_exo_clear_focus();
		if (((u32)get_tmr_ms() - jc_drv_ctx.console_timeout) > 1000)
		{
			if (!console_enabled)
			{
				display_window_d_console_enable();
				console_enabled = true;
				gfx_con_getpos(&gfx_con.savedx, &gfx_con.savedy, &gfx_con.savedcol);
				gfx_con_setpos(964, 630, GFX_COL_AUTO);
				gfx_printf("Press -/+ to close");
				gfx_con_setpos(gfx_con.savedx, gfx_con.savedy, gfx_con.savedcol);
			}
			else
			{
				display_window_d_console_disable();
				console_enabled = false;
			}

			jc_drv_ctx.console_timeout = get_tmr_ms();
		}

		data->state = LV_INDEV_STATE_REL;

		return false;
	}

	if (console_enabled)
	{
console:
		_exo_clear_focus();
		// Print input debugging in console.
		gfx_con_getpos(&gfx_con.savedx, &gfx_con.savedy, &gfx_con.savedcol);
		gfx_con_setpos(32, 630, GFX_COL_AUTO);
		gfx_con.fntsz = 8;
		gfx_printf("x: %4X, y: %4X | rx: %4X, ry: %4X | b: %06X | c: %d (%d), %d (%d)",
			jc_pad->lstick_x, jc_pad->lstick_y, jc_pad->rstick_x, jc_pad->rstick_y,
			jc_pad->buttons, jc_pad->batt_info_l, jc_pad->batt_chrg_l,
			jc_pad->batt_info_r, jc_pad->batt_chrg_r);
		gfx_con_setpos(gfx_con.savedx, gfx_con.savedy, gfx_con.savedcol);
		gfx_con.fntsz = 16;

		data->state = LV_INDEV_STATE_REL;

		return false;
	}

	bool confirm = jc_pad->a || jc_pad->zl || jc_pad->zr;
	bool held_or_released = confirm || jc_drv_ctx.confirm_previous;
	jc_drv_ctx.confirm_previous = confirm;
	bool native = _exo_native_stick_scope();
	u32 direction = jc_pad->buttons & JC_BTNS_DIRECTION_PAD;
	// Calculate new cursor position only for legacy pages and dialogs.
	int old_x = jc_drv_ctx.pos_x, old_y = jc_drv_ctx.pos_y;
	if (native)
	{
		bool connected = n_cfg.jc_force_right ? jc_pad->conn_r : jc_pad->conn_l;
		int x = n_cfg.jc_force_right ? jc_pad->rstick_x : jc_pad->lstick_x;
		int y = n_cfg.jc_force_right ? jc_pad->rstick_y : jc_pad->lstick_y;
		x -= (jc_drv_ctx.cx_min + jc_drv_ctx.cx_max) / 2;
		y -= (jc_drv_ctx.cy_min + jc_drv_ctx.cy_max) / 2;
		if (!jc_pad->sio_mode) y = -y;
		jc_drv_ctx.stick_direction = connected && !held_or_released && !jc_pad->b ?
			exo_stick_direction(x, y, jc_drv_ctx.stick_direction) : 0;
		if (!direction) direction = jc_drv_ctx.stick_direction << 16;
		if (held_or_released || jc_pad->b) direction = 0;
		/* Seed only on explicit navigation input; never move a held A. */
		if (direction && !_exo_native_seed_focus()) direction = 0;
		if (!direction && !held_or_released && !jc_pad->b &&
		    !n_cfg.jc_force_right && jc_pad->conn_r &&
		    (u32)(now - jc_drv_ctx.inspector_scroll_time) >= 40)
		{
			int ry = (int)jc_pad->rstick_y - 0x800;
			if (!jc_pad->sio_mode) ry = -ry;
			int step = exo_stick_read_step(ry);
			int horizontal = exo_shared_nav_active() ? exo_stick_read_step((int)jc_pad->rstick_x - 0x800) : 0;
			if (step || horizontal)
			{
				_exo_native_inspector_scroll(step);
				if (horizontal) exo_shared_nav_scroll(horizontal, 0);
				jc_drv_ctx.inspector_scroll_time = now;
			}
		}
	}
	else if (!n_cfg.jc_force_right)
	{
		// Left stick X.
		if (jc_pad->lstick_x <= jc_drv_ctx.cx_max && jc_pad->lstick_x >= jc_drv_ctx.cx_min)
			jc_drv_ctx.pos_x += 0;
		else if (jc_pad->lstick_x > jc_drv_ctx.cx_max)
			jc_drv_ctx.pos_x += ((jc_pad->lstick_x - jc_drv_ctx.cx_max) / JC_CURSOR_DIV);
		else
			jc_drv_ctx.pos_x -= ((jc_drv_ctx.cx_min - jc_pad->lstick_x) / JC_CURSOR_DIV);

		// Left stick Y.
		if (jc_pad->lstick_y <= jc_drv_ctx.cy_max && jc_pad->lstick_y >= jc_drv_ctx.cy_min)
			jc_drv_ctx.pos_y += 0;
		else if (jc_pad->lstick_y > jc_drv_ctx.cy_max)
		{
			s16 val = (jc_pad->lstick_y - jc_drv_ctx.cy_max) / JC_CURSOR_DIV;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y -= val;
		}
		else
		{
			s16 val = (jc_drv_ctx.cy_min - jc_pad->lstick_y) / JC_CURSOR_DIV;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y += val;
		}
	}
	else
	{
		// Right stick X.
		if (jc_pad->rstick_x <= jc_drv_ctx.cx_max && jc_pad->rstick_x >= jc_drv_ctx.cx_min)
			jc_drv_ctx.pos_x += 0;
		else if (jc_pad->rstick_x > jc_drv_ctx.cx_max)
			jc_drv_ctx.pos_x += ((jc_pad->rstick_x - jc_drv_ctx.cx_max) / JC_CURSOR_DIV);
		else
			jc_drv_ctx.pos_x -= ((jc_drv_ctx.cx_min - jc_pad->rstick_x) / JC_CURSOR_DIV);

		// Right stick Y.
		if (jc_pad->rstick_y <= jc_drv_ctx.cy_max && jc_pad->rstick_y >= jc_drv_ctx.cy_min)
			jc_drv_ctx.pos_y += 0;
		else if (jc_pad->rstick_y > jc_drv_ctx.cy_max)
		{
			s16 val = (jc_pad->rstick_y - jc_drv_ctx.cy_max) / JC_CURSOR_DIV;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y -= val;
		}
		else
		{
			s16 val = (jc_drv_ctx.cy_min - jc_pad->rstick_y) / JC_CURSOR_DIV;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y += val;
		}
	}

	if (!native) jc_drv_ctx.stick_direction = 0;
	if (!native && (old_x != jc_drv_ctx.pos_x || old_y != jc_drv_ctx.pos_y))
	{
		if (jc_drv_ctx.dpad_focus && held_or_released)
		{
			/* A held confirm cannot retarget a different button. */
			jc_drv_ctx.pos_x = old_x;
			jc_drv_ctx.pos_y = old_y;
		}
		else
			_exo_clear_focus();
	}
	bool dpad_moved = _exo_dpad_move(jc_pad, held_or_released ? 0 : direction);

	// Ensure value inside screen limits.
	if (jc_drv_ctx.pos_x < 0)
		jc_drv_ctx.pos_x = 0;
	else if (jc_drv_ctx.pos_x > 1279)
		jc_drv_ctx.pos_x = 1279;

	if (jc_drv_ctx.pos_y < 0)
		jc_drv_ctx.pos_y = 0;
	else if (jc_drv_ctx.pos_y > 719)
		jc_drv_ctx.pos_y = 719;

	/* A modal or tab may replace a previously focused object. Don't send
	 * a held confirm press to a different target. */
	if (jc_drv_ctx.dpad_focus && !_exo_refresh_focus_ring())
	{
		_exo_clear_focus();
		jc_drv_ctx.dpad_block_press = confirm;
	}
	if (!confirm)
		jc_drv_ctx.dpad_block_press = false;
	if (jc_drv_ctx.dpad_block_press)
		data->state = LV_INDEV_STATE_REL;

	// Set cursor position.
	data->point.x = jc_drv_ctx.pos_x;
	data->point.y = jc_drv_ctx.pos_y;

	// Native root navigation uses an outline; legacy pages retain their pointer.
	if (jc_drv_ctx.dpad_focus)
	{
		lv_indev_set_cursor(jc_drv_ctx.indev_jc, NULL);
		lv_obj_set_opa_scale_enable(jc_drv_ctx.cursor, true);
		lv_obj_set_opa_scale(jc_drv_ctx.cursor, LV_OPA_TRANSP);
		jc_drv_ctx.cursor_hidden = true;
		jc_drv_ctx.pos_last_x = jc_drv_ctx.pos_x;
		jc_drv_ctx.pos_last_y = jc_drv_ctx.pos_y;
	}
	else if (dpad_moved || jc_drv_ctx.pos_x != jc_drv_ctx.pos_last_x || jc_drv_ctx.pos_y != jc_drv_ctx.pos_last_y)
	{
		jc_drv_ctx.pos_last_x = jc_drv_ctx.pos_x;
		jc_drv_ctx.pos_last_y = jc_drv_ctx.pos_y;

		jc_drv_ctx.cursor_hidden = false;
		jc_drv_ctx.cursor_timeout = get_tmr_ms();
		lv_indev_set_cursor(jc_drv_ctx.indev_jc, jc_drv_ctx.cursor);

		// Un hide cursor.
		lv_obj_set_opa_scale_enable(jc_drv_ctx.cursor, false);
	}
	else
	{
		if (!jc_drv_ctx.cursor_hidden)
		{
			if (((u32)get_tmr_ms() - jc_drv_ctx.cursor_timeout) > 3000)
			{
				// Remove cursor and hide it.
				lv_indev_set_cursor(jc_drv_ctx.indev_jc, NULL);
				lv_obj_set_opa_scale_enable(jc_drv_ctx.cursor, true);
				lv_obj_set_opa_scale(jc_drv_ctx.cursor, LV_OPA_TRANSP);

				jc_drv_ctx.cursor_hidden = true;
			}
		}
		else
			data->state = LV_INDEV_STATE_REL; // Ensure that no clicks are allowed.
	}

	lv_obj_t *back_target = close_btn;
	if (!back_target) back_target = _exo_detail_back_target();
	if (!back_target) back_target = exo_shared_nav_back_target();
	if (jc_pad->b && !jc_drv_ctx.back_held && back_target && !confirm)
	{
		lv_obj_t *target = _exo_find_live(lv_scr_act(), back_target);
		if (target && _exo_selectable(target))
		{
			lv_area_t a;
			lv_obj_get_coords(target, &a);
			int x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
			if (_exo_live_hit(x, y) == target)
			{
				lv_action_t action = lv_btn_get_action(target, LV_BTN_ACTION_CLICK);
				_exo_clear_focus();
				data->state = LV_INDEV_STATE_REL;
				action(target);
			}
		}
	}
	jc_drv_ctx.back_held = jc_pad->b;
    pad_sample=(confirm!=(data->state==LV_INDEV_STATE_PR))?IO_UNKNOWN:source;

	return false; // No buffering so no more data read.
}

static bool _jc_virt_mouse_read(lv_indev_data_t *data)
{
    exo_ui_poll_record(&pad_poll_timing, get_tmr_us());
    pad_sample=IO_UNKNOWN;pad_origin.gesture.released=IO_UNKNOWN;
#ifdef EXO_R228_PROFILE14_LAB
    if(!exo_usb_linux_direct14_assets_idle()){
        exo_usb_admin_cancel_gamepad();
        _exo_clear_focus();
        data->state=LV_INDEV_STATE_REL;
        io_context_sample(&pad_origin,lv_indev_get_reset_serial(),
            IO_UNKNOWN,false);
        return false;
    }
#endif
    bool more=_jc_virt_mouse_read_raw(data);
    io_context_sample(&pad_origin,lv_indev_get_reset_serial(),console_enabled?IO_UNKNOWN:pad_sample,data->state==LV_INDEV_STATE_PR);
    return more;
}

typedef struct _system_maintenance_tasks_t
{
	union
	{
		lv_task_t *tasks[2];
		struct
		{
			lv_task_t *status_bar;
			lv_task_t *dram_periodic_comp;
		} task;
	};
} system_maintenance_tasks_t;

static system_maintenance_tasks_t system_tasks;

void manual_system_maintenance(bool refresh)
{
	for (u32 task_idx = 0; task_idx < (sizeof(system_maintenance_tasks_t) / sizeof(lv_task_t *)); task_idx++)
	{
		lv_task_t *task = system_tasks.tasks[task_idx];
		if (task && (lv_tick_elaps(task->last_run) >= task->period))
		{
			task->last_run = lv_tick_get();
			task->task(task->param);
		}
	}
	if (refresh)
		lv_refr_now();
}

lv_img_dsc_t *bmp_to_lvimg_obj(const char *path)
{
	u32 fsize;
	u8 *bitmap = sd_file_read(path, &fsize);
	if (!bitmap)
		return NULL;

	struct _bmp_data
	{
		u32 size;
		u32 size_x;
		u32 size_y;
		u32 offset;
	};

	struct _bmp_data bmpData;

	// Get values manually to avoid unaligned access.
	bmpData.size = bitmap[2] | bitmap[3] << 8 |
		bitmap[4] << 16 | bitmap[5] << 24;
	bmpData.offset = bitmap[10] | bitmap[11] << 8 |
		bitmap[12] << 16 | bitmap[13] << 24;
	bmpData.size_x = bitmap[18] | bitmap[19] << 8 |
		bitmap[20] << 16 | bitmap[21] << 24;
	bmpData.size_y = bitmap[22] | bitmap[23] << 8 |
		bitmap[24] << 16 | bitmap[25] << 24;
	// Sanity check.
	if (bitmap[0] == 'B' &&
		bitmap[1] == 'M' &&
		bitmap[28] == 32 && // Only 32 bit BMPs allowed.
		bmpData.size <= fsize)
	{
		// Check if non-default Bottom-Top.
		bool flipped = false;
		if (bmpData.size_y & 0x80000000)
		{
			bmpData.size_y = ~(bmpData.size_y) + 1;
			flipped = true;
		}

		lv_img_dsc_t *img_desc = (lv_img_dsc_t *)bitmap;
		uptr offset_copy = ALIGN((uptr)bitmap + sizeof(lv_img_dsc_t), 0x10);

		img_desc->header.always_zero = 0;
		img_desc->header.w = bmpData.size_x;
		img_desc->header.h = bmpData.size_y;
		img_desc->header.cf = (bitmap[28] == 32) ? LV_IMG_CF_TRUE_COLOR_ALPHA : LV_IMG_CF_TRUE_COLOR; // Only LV_IMG_CF_TRUE_COLOR_ALPHA is actually allowed.
		img_desc->data_size = bmpData.size - bmpData.offset;
		img_desc->data = (u8 *)offset_copy;

		u32 *tmp = malloc(bmpData.size);
		u32 *tmp2 = (u32 *)offset_copy;

		// Copy the unaligned data to an aligned buffer.
		memcpy((u8 *)tmp, bitmap + bmpData.offset, img_desc->data_size);
		u32 j = 0;

		if (!flipped)
		{
			for (u32 y = 0; y < bmpData.size_y; y++)
			{
				for (u32 x = 0; x < bmpData.size_x; x++)
					tmp2[j++] = tmp[(bmpData.size_y - 1 - y ) * bmpData.size_x + x];
			}
		}
		else
		{
			for (u32 y = 0; y < bmpData.size_y; y++)
			{
				for (u32 x = 0; x < bmpData.size_x; x++)
					tmp2[j++] = tmp[y * bmpData.size_x + x];
			}
		}

		free(tmp);
	}
	else
	{
		free(bitmap);
		return NULL;
	}

	return (lv_img_dsc_t *)bitmap;
}

lv_res_t nyx_generic_onoff_toggle(lv_obj_t *btn)
{
	lv_obj_t *label_btn = lv_obj_get_child(btn, NULL);
	lv_obj_t *label_btn2 = lv_obj_get_child(btn, label_btn);

	char label_text[64];
	if (!label_btn2)
	{
		strcpy(label_text, lv_label_get_text(label_btn));
		label_text[strlen(label_text) - 15] = 0;

		if (!(lv_btn_get_state(btn) & LV_BTN_STATE_TGL_REL))
		{
			strcat(label_text, "#D0D0D0    OFF#");
			lv_label_set_text(label_btn, label_text);
		}
		else
		{
			s_printf(label_text, "%s%s%s", label_text, text_color, "    ON #");
			lv_label_set_text(label_btn, label_text);
		}
	}
	else
	{
		if (!(lv_btn_get_state(btn) & LV_BTN_STATE_TGL_REL))
			lv_label_set_text(label_btn, "#D0D0D0 OFF#");
		else
		{
			s_printf(label_text, "%s%s", text_color, " ON #");
			lv_label_set_text(label_btn, label_text);
		}
	}

	return LV_RES_OK;
}

lv_res_t nyx_mbox_action(lv_obj_t *btns, const char *txt)
{
	lv_obj_t *mbox = lv_mbox_get_from_btn(btns);
	lv_obj_t *dark_bg = lv_obj_get_parent(mbox);

	lv_obj_del(dark_bg); // Deletes children also (mbox).

	return LV_RES_INV;
}

bool nyx_emmc_check_battery_enough()
{
	if (h_cfg.devmode)
		return true;

	int batt_volt = 0;

	max17050_get_property(MAX17050_VCELL, &batt_volt);

	if (batt_volt && batt_volt < 3650)
	{
		lv_obj_t *dark_bg = lv_obj_create(lv_scr_act(), NULL);
		lv_obj_set_style(dark_bg, &mbox_darken);
		lv_obj_set_size(dark_bg, LV_HOR_RES, LV_VER_RES);

		static const char * mbox_btn_map[] = { "\251", "\222OK", "\251", "" };
		lv_obj_t * mbox = lv_mbox_create(dark_bg, NULL);
		lv_mbox_set_recolor_text(mbox, true);

		lv_mbox_set_text(mbox,
			"#FF8000 Battery Check#\n\n"
			"#FFDD00 Battery is not enough to carry on#\n"
			"#FFDD00 with selected operation!#\n\n"
			"Charge to at least #C7EA46 3650 mV#, and try again!");

		lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action);
		lv_obj_set_width(mbox, LV_HOR_RES / 9 * 5);
		lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
		lv_obj_set_top(mbox, true);

		return false;
	}

	return true;
}

static void _nyx_sd_card_issues_warning(void *param)
{
	static const char * mbox_btn_map[] = { "\251", "\222OK", "\251", "" };
	lv_obj_t * mbox = exo_modal_create(LV_HOR_RES / 9 * 5);

	lv_mbox_set_text(mbox,
		"#FF8000 SD Card Issues Warning#\n\n"
		"#FFDD00 The SD Card is initialized in 1-bit mode!#\n"
		"#FFDD00 This might mean detached or broken connector!#\n\n"
		"You might want to check\n#C7EA46 Console Info# -> #C7EA46 microSD#");

	lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action);
	exo_modal_present(mbox);
}

void nyx_window_toggle_buttons(lv_obj_t *win, bool disable)
{
	lv_win_ext_t * ext = lv_obj_get_ext_attr(win);
	lv_obj_t * hbtn;

	hbtn = lv_obj_get_child_back(ext->header, NULL);
	hbtn = lv_obj_get_child_back(ext->header, hbtn); // Skip the title.

	if (disable)
	{
		while (hbtn != NULL)
		{
			lv_obj_set_opa_scale(hbtn, LV_OPA_40);
			lv_obj_set_opa_scale_enable(hbtn, true);
			lv_obj_set_click(hbtn, false);
			hbtn = lv_obj_get_child_back(ext->header, hbtn);
		}
	}
	else
	{
		while (hbtn != NULL)
		{
			lv_obj_set_opa_scale(hbtn, LV_OPA_COVER);
			lv_obj_set_click(hbtn, true);
			hbtn = lv_obj_get_child_back(ext->header, hbtn);
		}
	}
}

lv_res_t nyx_win_close_action(lv_obj_t * btn)
{
	close_btn = NULL;

	return lv_win_close_action(btn);
}

/* Track nested detail views independently of legacy full-screen dialogs.
 * Cleanup may arrive in any order during native refresh callbacks. */
#define EXO_DETAIL_LIMIT 8
typedef struct {
	lv_obj_t *win, *back;
	lv_signal_func_t signal;
} exo_detail_entry_t;
static exo_detail_entry_t exo_details[EXO_DETAIL_LIMIT];
static unsigned exo_detail_count;
static lv_obj_t *wlan_keyboard_win, *wlan_keyboard_mask, *wlan_keyboard_keys[WK_KEYS];
static struct wk_preview wlan_keyboard_preview;
static lv_obj_t *input_origin_preview;
static struct im_edit ipmi_edit;
static lv_obj_t *ipmi_edit_status;
static lv_obj_t *wlan_draft_win,*wlan_draft_title,*wlan_draft_status,*wlan_draft_meta;
static lv_obj_t *wlan_draft_buttons[WD_ACTIONS];
static struct wd_draft wlan_draft;
static lv_obj_t *wlan_add_win,*wlan_add_name,*wlan_add_status,*wlan_add_submit;
static lv_obj_t *wlan_add_keys[WK_KEYS],*wlan_add_controls[5];
static struct wd_ssid_entry wlan_add_entry;
static lv_obj_t *wlan_pick_win,*wlan_pick_status,*wlan_pick_buttons[NW_MAX_AP];
static struct nw_cache wlan_pick_snapshot;
static void _exo_wlan_pick_cleanup(lv_obj_t *obj)
{
    if(obj!=wlan_pick_win&&obj!=wlan_add_win&&obj!=wlan_draft_win)return;
    wlan_pick_win=wlan_pick_status=NULL;
    memset(wlan_pick_buttons,0,sizeof wlan_pick_buttons);
    memset(&wlan_pick_snapshot,0,sizeof wlan_pick_snapshot);
}

static void _exo_wlan_add_cleanup(lv_obj_t *obj)
{
    if(obj!=wlan_add_win&&obj!=wlan_draft_win)return;
    wlan_add_win=wlan_add_name=wlan_add_status=wlan_add_submit=NULL;
    memset(wlan_add_keys,0,sizeof wlan_add_keys);
    memset(wlan_add_controls,0,sizeof wlan_add_controls);
    wlan_add_entry=(struct wd_ssid_entry){0};
}

static void _exo_wlan_draft_cleanup(lv_obj_t *obj)
{
    if(obj!=wlan_draft_win)return;
    wlan_draft_win=wlan_draft_title=wlan_draft_status=wlan_draft_meta=NULL;
    memset(wlan_draft_buttons,0,sizeof wlan_draft_buttons);
    wd_close(&wlan_draft);
}


static void _exo_wlan_keyboard_cleanup(lv_obj_t *obj)
{
    if(obj!=wlan_keyboard_win)return;
    wlan_keyboard_win=NULL;wlan_keyboard_mask=NULL;input_origin_preview=NULL;
    memset(wlan_keyboard_keys,0,sizeof wlan_keyboard_keys);
    wlan_keyboard_preview=(struct wk_preview){0};
    ipmi_edit=(struct im_edit){0};ipmi_edit_status=NULL;
}

static lv_obj_t *_exo_detail_window_target(void)
{
	return exo_detail_count ? exo_details[exo_detail_count - 1].win : NULL;
}
static lv_obj_t *_exo_detail_back_target(void)
{
	return exo_detail_count ? exo_details[exo_detail_count - 1].back : NULL;
}
static lv_res_t _exo_detail_signal(lv_obj_t *obj, lv_signal_t sign, void *param)
{
	for (unsigned i = 0; i < exo_detail_count; ++i)
	{
		if (exo_details[i].win != obj) continue;
		lv_signal_func_t original = exo_details[i].signal;
		lv_obj_t *back = exo_details[i].back;
		if (sign == LV_SIGNAL_CLEANUP)
		{
			/* LVGL already deleted the window's children. Theme cancellation
			 * can render synchronously, so retire this entry before callbacks
			 * may enumerate live detail viewports. */
			if (close_btn == back) close_btn = NULL;
			for (unsigned j = i + 1; j < exo_detail_count; ++j)
				exo_details[j - 1] = exo_details[j];
			--exo_detail_count;
			exo_details[exo_detail_count] = (exo_detail_entry_t){0};
			exo_theme_editor_cleanup(obj);
			_exo_wlan_keyboard_cleanup(obj);
            _exo_wlan_pick_cleanup(obj);
            _exo_wlan_add_cleanup(obj);
            _exo_wlan_draft_cleanup(obj);
		}
		return original(obj, sign, param);
	}
	return LV_RES_INV;
}

lv_obj_t *nyx_create_standard_window(const char *win_title, lv_action_t close_action)
{
	static lv_style_t win_bg_style, win_header_style, win_button_style, win_pressed_style;
	lv_theme_t *theme = lv_theme_get_current();

	lv_style_copy(&win_bg_style, &lv_style_plain);
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		win_bg_style.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_BASE) : EXO_BASE);
	else
		win_bg_style.body.main_color = theme->bg->body.main_color;
	win_bg_style.body.grad_color = win_bg_style.body.main_color;

	lv_obj_t *win = lv_win_create(lv_scr_act(), NULL);
	lv_win_set_title(win, win_title);
	lv_win_set_style(win, LV_WIN_STYLE_BG, &win_bg_style);
	lv_style_copy(&win_header_style, theme->win.header);
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		win_header_style.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_CHROME) : EXO_CHROME);
	else
		win_header_style.body.main_color = theme->win.header->body.main_color;
	win_header_style.body.grad_color = win_header_style.body.main_color;
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		win_header_style.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_ACCENT) : EXO_ACCENT);
	else
		win_header_style.text.color = COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);
	win_header_style.body.radius = 0;
	win_header_style.body.shadow.width = 0;
	lv_style_copy(&win_button_style, theme->win.btn.rel);
	win_button_style.body.radius = 0;
	win_button_style.body.shadow.width = 0;
	win_button_style.body.opa = LV_OPA_COVER;
	win_button_style.body.grad_color = win_button_style.body.main_color;
	win_button_style.body.border.width = 1;
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		win_button_style.body.border.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_BORDER) : EXO_BORDER);
	else
		win_button_style.body.border.color = theme->btn.rel->body.border.color;
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		win_button_style.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_SURFACE) : EXO_SURFACE);
	else
		win_button_style.body.main_color = theme->btn.rel->body.main_color;
	win_button_style.body.grad_color = win_button_style.body.main_color;
	win_button_style.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_TEXT) : EXO_TEXT);
	lv_style_copy(&win_pressed_style, theme->win.btn.pr);
	win_pressed_style.body.radius = 0;
	win_pressed_style.body.shadow.width = 0;
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		win_pressed_style.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_ACTIVE) : EXO_ACTIVE);
	else
		win_pressed_style.body.main_color = theme->btn.pr->body.main_color;
	win_pressed_style.body.grad_color = win_pressed_style.body.main_color;
	_exo_theme_style(&win_bg_style,EXUI_THEME_BASE,EXUI_THEME_TEXT,NO_THEME_ROLE);
	_exo_theme_style(&win_header_style,EXUI_THEME_CHROME,EXUI_THEME_ACCENT,EXUI_THEME_BORDER);
	_exo_theme_style(&win_button_style,EXUI_THEME_SURFACE,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
	_exo_theme_style(&win_pressed_style,EXUI_THEME_ACTIVE,EXUI_THEME_ACCENT,EXUI_THEME_ACCENT);
	lv_win_set_style(win, LV_WIN_STYLE_HEADER, &win_header_style);
	lv_win_set_style(win, LV_WIN_STYLE_BTN_REL, &win_button_style);
	lv_win_set_style(win, LV_WIN_STYLE_BTN_PR, &win_pressed_style);
	lv_obj_set_size(win, LV_HOR_RES, LV_VER_RES);

	if (!close_action)
		close_btn = lv_win_add_btn(win, NULL, SYMBOL_CLOSE" Close", nyx_win_close_action);
	else
		close_btn = lv_win_add_btn(win, NULL, SYMBOL_CLOSE" Close", close_action);

	return win;
}

/* Use LVGL's native proportional scrollbar and scrollable content, not an
 * extra overlay that captures input. The bar is hidden when content fits.
 * Preserve each page object and its scroll offset across route changes. */
static void _exo_scroll_page(lv_obj_t *page)
{
	static lv_style_t scrollbar;
	lv_style_copy(&scrollbar, &lv_style_plain_color);
	scrollbar.body.main_color = (exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color))
		? LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_ACCENT) : EXO_ACCENT) : COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);
	scrollbar.body.grad_color = scrollbar.body.main_color;
	scrollbar.body.radius = EXO_SCROLL_WIDTH / 2;
	scrollbar.body.opa = LV_OPA_COVER;
	scrollbar.body.border.width = 0;
	scrollbar.body.shadow.width = 0;
	scrollbar.body.padding.inner = EXO_SCROLL_WIDTH;
	scrollbar.body.padding.hor = EXO_SCROLL_INSET;
	scrollbar.body.padding.ver = EXO_SCROLL_INSET;
	_exo_theme_style(&scrollbar,EXUI_THEME_ACCENT,NO_THEME_ROLE,NO_THEME_ROLE);
	lv_page_set_style(page, LV_PAGE_STYLE_SB, &scrollbar);
	lv_page_set_sb_mode(page, LV_SB_MODE_AUTO);
	lv_page_enable_sb_drag(page);
	lv_obj_set_drag(lv_page_get_scrl(page), true);
	lv_obj_set_drag_throw(lv_page_get_scrl(page), true);
}

/* Only migrated, measured screens use this viewport. Legacy tool windows
 * retain their original geometry until their contents are ported. */
lv_obj_t *exo_create_detail_window(const char *title, lv_action_t close_action)
{
	lv_obj_t *win = nyx_create_standard_window(title, close_action);
	/* Overflow retains legacy modal geometry and input isolation. */
	if (exo_detail_count >= EXO_DETAIL_LIMIT) return win;
	if (exo_shared_nav_active()) {
		exui_rect area = exo_shared_nav_detail_bounds();
		lv_obj_set_size(win, area.width, area.height);
		lv_obj_set_pos(win, area.x, area.y);
		lv_page_set_scrl_fit(lv_win_get_content(win), false, true);
		lv_page_set_scrl_width(lv_win_get_content(win), EXO_VIEW_W);
	} else {
		lv_obj_set_size(win, EXO_VIEW_W, EXO_VIEW_H);
		lv_obj_set_pos(win, EXO_RAIL_W, EXO_HEADER_H);
	}
	exo_details[exo_detail_count++] = (exo_detail_entry_t){
		win, close_btn, lv_obj_get_signal_func(win)};
	lv_obj_set_signal_func(win, _exo_detail_signal);
	return win;
}

void exo_detail_restore_viewport(lv_obj_t *win)
{
	for (unsigned i = 0; i < exo_detail_count; ++i)
	{
		if (exo_details[i].win != win) continue;
		if (exo_shared_nav_active()) {
			exui_rect area = exo_shared_nav_detail_bounds();
			lv_obj_set_size(win, area.width, area.height);
			lv_obj_set_pos(win, area.x, area.y);
		} else {
			lv_obj_set_size(win, EXO_VIEW_W, EXO_VIEW_H);
			lv_obj_set_pos(win, EXO_RAIL_W, EXO_HEADER_H);
		}
		return;
	}
}

static lv_res_t _exo_detail_up(lv_obj_t *btn)
{
	lv_page_scroll_ver(lv_win_get_content(lv_win_get_from_btn(btn)), 304);
	return LV_RES_OK;
}

static lv_res_t _exo_detail_down(lv_obj_t *btn)
{
	lv_page_scroll_ver(lv_win_get_content(lv_win_get_from_btn(btn)), -304);
	return LV_RES_OK;
}

void exo_detail_enable_scroll(lv_obj_t *win)
{
	lv_win_add_btn(win, NULL, "Down", _exo_detail_down);
	lv_win_add_btn(win, NULL, "Up", _exo_detail_up);
	_exo_scroll_page(lv_win_get_content(win));
}

static bool launch_logs_enable = false;

static void _launch_hos(u8 autoboot, u8 autoboot_list)
{
	b_cfg->boot_cfg = BOOT_CFG_AUTOBOOT_EN;
	if (launch_logs_enable)
		b_cfg->boot_cfg |= BOOT_CFG_FROM_LAUNCH;
	b_cfg->autoboot = autoboot;
	b_cfg->autoboot_list = autoboot_list;

	void (*main_ptr)() = (void *)nyx_str->hekate;

	sd_end();

	hw_deinit(false);

	(*main_ptr)();
}

void reload_nyx(lv_obj_t *obj, bool force)
{
	if (!force)
	{
		sd_mount();

		// Check that Nyx still exists.
		if (f_stat(EXO_NYX_PATH, NULL))
		{
			sd_unmount();

			// Remove lvgl object in case of being invoked from a window.
			if (obj)
				lv_obj_del(obj);

			do_auto_reload = false;

			return;
		}
	}

	b_cfg->boot_cfg = BOOT_CFG_AUTOBOOT_EN;
	b_cfg->autoboot = 0;
	b_cfg->autoboot_list = 0;
	b_cfg->extra_cfg = 0;

	void (*main_ptr)() = (void *)nyx_str->hekate;

	sd_end();

	hw_deinit(false);

	(*main_ptr)();
}

static lv_res_t reload_action(lv_obj_t *btns, const char *txt)
{
	if (!lv_btnm_get_pressed(btns))
		reload_nyx(NULL, false);

	return nyx_mbox_action(btns, txt);
}

static lv_res_t _removed_sd_action(lv_obj_t *btns, const char *txt)
{
	u32 btnidx = lv_btnm_get_pressed(btns);

	switch (btnidx)
	{
	case 0:
		if (h_cfg.rcm_patched)
			power_set_state(POWER_OFF_REBOOT);
		else
			power_set_state(REBOOT_RCM);
		break;
	case 1:
		power_set_state(POWER_OFF_RESET);
		break;
	case 2:
		sd_end();
		do_auto_reload = false;
		break;
	}

	return nyx_mbox_action(btns, txt);
}

static void _check_sd_card_removed(void *params)
{
	static lv_obj_t *dark_bg = NULL;

	// The following checks if SDMMC_1 is initialized.
	// If yes and card was removed, shows a message box,
	// that will reload Nyx, when the card is inserted again.
	if (!do_auto_reload && sd_get_card_removed())
	{
		dark_bg = lv_obj_create(lv_scr_act(), NULL);
		lv_obj_set_style(dark_bg, &mbox_darken);
		lv_obj_set_size(dark_bg, LV_HOR_RES, LV_VER_RES);

		static const char * mbox_btn_map[] = { "\221Reboot (RCM)", "\221Power Off", "\221Do not reload", "" };
		static const char * mbox_btn_map_rcm_patched[] = { "\221Reboot", "\221Power Off", "\221Do not reload", "" };
		lv_obj_t *mbox = lv_mbox_create(dark_bg, NULL);
		lv_mbox_set_recolor_text(mbox, true);
		lv_obj_set_width(mbox, LV_HOR_RES * 6 / 9);

		lv_mbox_set_text(mbox, "\n#FF8000 SD card was removed!#\n\n#96FF00 Nyx will reload after inserting it.#\n\nReminder that you can use UMS instead of removing it.\n");
		lv_mbox_add_btns(mbox, h_cfg.rcm_patched ? mbox_btn_map_rcm_patched : mbox_btn_map, _removed_sd_action);

		lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
		lv_obj_set_top(mbox, true);

		do_auto_reload = true;
	}

	// If in reload state and card was inserted, reload nyx.
	if (do_auto_reload && !sd_get_card_removed())
		reload_nyx(dark_bg, false);
}

lv_task_t *task_emmc_errors;
static void _nyx_emmc_issues_warning(void *params)
{
	if (emmc_get_mode() < EMMC_MMC_HS400)
	{
		// Remove task.
		lv_task_del(task_emmc_errors);

		lv_obj_t *dark_bg = lv_obj_create(lv_scr_act(), NULL);
		lv_obj_set_style(dark_bg, &mbox_darken);
		lv_obj_set_size(dark_bg, LV_HOR_RES, LV_VER_RES);

		static const char * mbox_btn_map[] = { "\251", "\222OK", "\251", "" };
		lv_obj_t * mbox = lv_mbox_create(dark_bg, NULL);
		lv_mbox_set_recolor_text(mbox, true);

		lv_mbox_set_text(mbox,
			"#FF8000 eMMC Issues Warning#\n\n"
			"#FFDD00 Your eMMC is initialized in a slower mode!#\n"
			"#FFDD00 This might mean hardware issues!#\n\n"
			"You might want to check\n#C7EA46 Console Info# -> #C7EA46 eMMC#");

		lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action);
		lv_obj_set_width(mbox, LV_HOR_RES / 9 * 5);
		lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
		lv_obj_set_top(mbox, true);
	}
}

static lv_res_t _reboot_ofw_action(lv_obj_t *btns, const char *txt)
{
	if (!lv_btnm_get_pressed(btns))
		power_set_state(REBOOT_BYPASS_FUSES);

	return nyx_mbox_action(btns, txt);
}

static lv_res_t _create_mbox_reboot_ofw()
{
	static const char * mbox_btn_map[] = { "\221OK", "\221Cancel", "" };
	lv_obj_t *mbox = exo_modal_create(LV_HOR_RES * 2 / 3);

	lv_mbox_set_text(mbox,
		"#FF8000 Warning#\n\n"
		"#FFDD00 Your real DRAM ID does not match your RAM!#\n"
		"#FFDD00 Density and rank differ!#\n\n"
		"#FFDD00 Choosing to boot that way will cause #\n"
		"#FFDD00 performance degradation or even crashes.#\n\n"
		"Do you really want to boot via OFW method?#");

	lv_mbox_add_btns(mbox, mbox_btn_map, _reboot_ofw_action);

	exo_modal_present(mbox);

	return LV_RES_OK;
}

static lv_res_t _reboot_action(lv_obj_t *btns, const char *txt)
{
	u32 btnidx = lv_btnm_get_pressed(btns);

	u8 dram_id     = fuse_read_dramid(true);
	u8 dram_id_adj = fuse_read_dramid(false);

	// No OFW support if fuses burnt to 7. Custom secmon is mandatory.
	bool t210_8gb_dramid = !h_cfg.t210b01 && dram_id     == LPDDR4_ICOSA_8GB_SAMSUNG_K4FBE3D4HM_MGXX;
	// Warn against OFW if T210B01 and dram id has the wrong density and ranks with actual ram.
	bool unmatched_fuses =  h_cfg.t210b01 && dram_id_adj == LPDDR4X_AULA_8GB_SAMSUNG_K4UBE3D4AA_MGCL && dram_id != dram_id_adj;

	switch (btnidx)
	{
	case 0:
		if (unmatched_fuses)
			_create_mbox_reboot_ofw();
		else
			power_set_state(REBOOT_BYPASS_FUSES);
		break;
	case 1:
		if (h_cfg.rcm_patched && !t210_8gb_dramid)
			power_set_state(POWER_OFF_REBOOT);
		else
			power_set_state(REBOOT_RCM);
		break;
	}

	return nyx_mbox_action(btns, txt);
}

static lv_res_t _poweroff_action(lv_obj_t *btns, const char *txt)
{
	if (!lv_btnm_get_pressed(btns))
		power_set_state(POWER_OFF_RESET);

	return nyx_mbox_action(btns, txt);
}

static lv_res_t _create_mbox_reload(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = { "\221Reload", "\221Cancel", "" };
	lv_obj_t *mbox = exo_modal_create(LV_HOR_RES * 4 / 10);

	lv_mbox_set_text(mbox, "#FF8000 Do you really want#\n#FF8000 to reload Exoboot & Nyx?#\n\n"
		"This also checks\n#96FF00 bootloader/exoboot-update.bin#\nfor Exoboot updates");

	lv_mbox_add_btns(mbox, mbox_btn_map, reload_action);

	exo_modal_present(mbox);

	return LV_RES_OK;
}

static lv_res_t _create_mbox_reboot(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = { "\221OFW", "\221RCM", "\221Cancel", "" };
	static const char * mbox_btn_map_autorcm[] = { "\261OFW", "\221RCM", "\221Cancel", "" };
	static const char * mbox_btn_map_patched[] = { "\221OFW", "\221Normal", "\221Cancel", "" };
	lv_obj_t *mbox = exo_modal_create(LV_HOR_RES / 2);

	lv_mbox_set_text(mbox, "#FF8000 Choose where to reboot:#");

	// No OFW support if fuses burnt to 7. Custom secmon is mandatory.
	bool t210_8gb_dramid = !h_cfg.t210b01 && fuse_read_dramid(true) == LPDDR4_ICOSA_8GB_SAMSUNG_K4FBE3D4HM_MGXX;

	if (h_cfg.rcm_patched && !t210_8gb_dramid)
		lv_mbox_add_btns(mbox, mbox_btn_map_patched, _reboot_action);
	else if (t210_8gb_dramid)
		lv_mbox_add_btns(mbox, mbox_btn_map_autorcm, _reboot_action);
	else
		lv_mbox_add_btns(mbox, !h_cfg.autorcm_enabled ? mbox_btn_map : mbox_btn_map_autorcm, _reboot_action);

	exo_modal_present(mbox);

	return LV_RES_OK;
}

static lv_res_t _create_mbox_poweroff(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = { "\221Power Off", "\221Cancel", "" };
	lv_obj_t *mbox = exo_modal_create(LV_HOR_RES * 4 / 10);

	lv_mbox_set_text(mbox, "#FF8000 Do you really want#\n#FF8000 to power off?#");

	lv_mbox_add_btns(mbox, mbox_btn_map, _poweroff_action);

	exo_modal_present(mbox);

	return LV_RES_OK;
}

void nyx_create_onoff_button(lv_theme_t *th, lv_obj_t *parent, lv_obj_t *btn, const char *btn_name, lv_action_t action, bool transparent)
{
	// Create buttons that are flat and text, plus On/Off switch.
	static lv_style_t btn_onoff_rel_hos_style, btn_onoff_pr_hos_style;
	lv_style_copy(&btn_onoff_rel_hos_style, th->btn.rel);
	btn_onoff_rel_hos_style.body.shadow.width = 0;
	btn_onoff_rel_hos_style.body.border.width = 0;
	btn_onoff_rel_hos_style.body.padding.hor = 0;
	btn_onoff_rel_hos_style.body.radius = 0;
	btn_onoff_rel_hos_style.body.empty = 1;

	lv_style_copy(&btn_onoff_pr_hos_style, &btn_onoff_rel_hos_style);
	if (transparent)
	{
		btn_onoff_pr_hos_style.body.main_color = LV_COLOR_HEX(0xFFFFFF);
		btn_onoff_pr_hos_style.body.opa = 35;
	}
	else
		btn_onoff_pr_hos_style.body.main_color = LV_COLOR_HEX(theme_bg_color ? (theme_bg_color + 0x101010) : 0x2D2D2D); // COLOR_HOS_BG_LIGHT.
	btn_onoff_pr_hos_style.body.grad_color = btn_onoff_pr_hos_style.body.main_color;
	btn_onoff_pr_hos_style.text.color = th->btn.pr->text.color;
	btn_onoff_pr_hos_style.body.empty = 0;

	lv_obj_t *label_btn = lv_label_create(btn, NULL);
	lv_obj_t *label_btnsw = NULL;

	lv_label_set_recolor(label_btn, true);
	label_btnsw = lv_label_create(btn, NULL);
	lv_label_set_recolor(label_btnsw, true);
	lv_btn_set_layout(btn, LV_LAYOUT_OFF);

	lv_btn_set_style(btn, LV_BTN_STYLE_REL, &btn_onoff_rel_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_PR, &btn_onoff_pr_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_TGL_REL, &btn_onoff_rel_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_TGL_PR, &btn_onoff_pr_hos_style);

	lv_btn_set_fit(btn, false, true);
	lv_obj_set_width(btn, lv_obj_get_width(parent));
	lv_btn_set_toggle(btn, true);

	lv_label_set_text(label_btn, btn_name);

	lv_label_set_text(label_btnsw, "#D0D0D0 OFF#");
	lv_obj_align(label_btn, btn, LV_ALIGN_IN_LEFT_MID, LV_DPI / 4, 0);
	lv_obj_align(label_btnsw, btn, LV_ALIGN_IN_RIGHT_MID, -LV_DPI / 4, -LV_DPI / 10);

	if (action)
		lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, action);
}

static void _create_text_button(lv_theme_t *th, lv_obj_t *parent, lv_obj_t *btn, const char *btn_name, lv_action_t action)
{
	// Create buttons that are flat and only have a text label.
	static lv_style_t btn_onoff_rel_hos_style, btn_onoff_pr_hos_style;
	lv_style_copy(&btn_onoff_rel_hos_style, th->btn.rel);
	btn_onoff_rel_hos_style.body.shadow.width = 0;
	btn_onoff_rel_hos_style.body.border.width = 0;
	btn_onoff_rel_hos_style.body.radius = 0;
	btn_onoff_rel_hos_style.body.padding.hor = LV_DPI / 4;
	btn_onoff_rel_hos_style.body.empty = 1;

	lv_style_copy(&btn_onoff_pr_hos_style, &btn_onoff_rel_hos_style);
	if (hekate_bg)
	{
		btn_onoff_pr_hos_style.body.main_color = LV_COLOR_HEX(0xFFFFFF);
		btn_onoff_pr_hos_style.body.opa = 35;
	}
	else
		btn_onoff_pr_hos_style.body.main_color = LV_COLOR_HEX(theme_bg_color ? (theme_bg_color + 0x101010) : 0x2D2D2D); // COLOR_HOS_BG_LIGHT
	btn_onoff_pr_hos_style.body.grad_color = btn_onoff_pr_hos_style.body.main_color;
	btn_onoff_pr_hos_style.text.color = th->btn.pr->text.color;
	btn_onoff_pr_hos_style.body.empty = 0;

	lv_obj_t *label_btn = lv_label_create(btn, NULL);

	lv_label_set_recolor(label_btn, true);

	lv_btn_set_style(btn, LV_BTN_STYLE_REL, &btn_onoff_rel_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_PR, &btn_onoff_pr_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_TGL_REL, &btn_onoff_rel_hos_style);
	lv_btn_set_style(btn, LV_BTN_STYLE_TGL_PR, &btn_onoff_pr_hos_style);

	lv_btn_set_fit(btn, true, true);

	lv_label_set_text(label_btn, btn_name);

	if (action)
		lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, action);
}

static void _create_tab_about(lv_theme_t * th, lv_obj_t * parent)
{
	(void)th;
	lv_obj_t * lbl_credits = lv_label_create(parent, NULL);

	lv_obj_set_pos(lbl_credits, 24, 16);
	lv_label_set_style(lbl_credits, &monospace_text);
	lv_label_set_recolor(lbl_credits, true);
	lv_label_set_static_text(lbl_credits,
		"#C7EA46 hekate# (c) 2018,      #C7EA46 naehrwert#, #C7EA46 st4rk#\n"
		"       (c) 2018-2026, #C7EA46 CTCaer#\n"
		"\n"
		"#C7EA46 Nyx#    (c) 2019-2026, #C7EA46 CTCaer#\n"
		"\n"
		"Thanks to: #00CCFF derrek, nedwill, plutoo, #\n"
		"           #00CCFF shuffle2, smea, thexyz, yellows8 #\n"
		"\n"
		"Greetings to: fincs, hexkyz, SciresM,\n"
		"              Shiny Quagsire, WinterMute\n"
		"\n"
		"Open source and free packages used:                    \n" // Label width alignment padding.
		" - Littlev Graphics Library,\n"
		"   Copyright (c) 2016-2018, Gabor Kiss-Vamosi\n\n"
		" - FatFs R0.13c,\n"
		"   Copyright (c) 2006-2018, ChaN\n"
		"   Copyright (c) 2018-2022, CTCaer\n\n"
		" - bcl-1.2.0,\n"
		"   Copyright (c) 2003-2006, Marcus Geelnard\n\n"
		" - blz,\n"
		"   Copyright (c) 2018, SciresM\n\n"
		" - elfload,\n"
		"   Copyright (c) 2014, Owen Shepherd\n"
		"   Copyright (c) 2018, M4xw"
	);

}

static void _exo_status_set_text(lv_obj_t *obj, const char *text)
{
	if (obj && strcmp(lv_label_get_text(obj), text))
		lv_label_set_text(obj, text);
}

static void _update_status_bar(void *params)
{
	(void)params;
	static u32 previous_start;
	static bool have_start;
	u32 start_us=get_tmr_us();
	char label[128];

	u8 soc_whole = 0, soc_fraction = 0;
	u32 batt_percent = 0;
	int charge_status = 0;
	int batt_volt = 0;
	int batt_curr = 0;
	rtc_time_t time;

	// Get sensor data.
	max77620_rtc_get_time_adjusted(&time);
	bool soc_ok = !i2c_recv_buf_small(&soc_whole, 1, I2C_1, TMP451_I2C_ADDR, TMP451_SOC_TEMP_REG) && soc_whole <= 127;
	bool fraction_ok = soc_ok && !i2c_recv_buf_small(&soc_fraction, 1, I2C_1, TMP451_I2C_ADDR, TMP451_SOC_TMP_DEC_REG);
	u32 sample_at = get_tmr_ms();
	int32_t soc_centi = fraction_ok ? (int32_t)soc_whole * 100 + ((soc_fraction >> 4) * 625) / 100 : EXO_TM_NA;
	exo_tm_publish(&exo_telemetry, EXO_TM_SOC_CENTIC, sample_at, soc_centi);
	bq24193_get_property(BQ24193_ChargeStatus, &charge_status);
	max17050_get_property(MAX17050_RepSOC, (int *)&batt_percent);
	bool power_ok = !max17050_get_power_sample(&batt_volt, &batt_curr);
	exo_tm_publish(&exo_telemetry, EXO_TM_BAT_MV, sample_at, power_ok ? batt_volt : EXO_TM_NA);
	exo_tm_publish(&exo_telemetry, EXO_TM_BAT_UA, sample_at, power_ok ? batt_curr : EXO_TM_NA);
	exo_tm_publish(&exo_telemetry, EXO_TM_BAT_MW, sample_at, power_ok ? exo_home_power_mw(batt_volt, batt_curr) : EXO_TM_NA);

	// Enable fan if more than 41 oC.
	/* A failed temperature read is not a cold SoC; retain the previous fan command. */
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
	if (!exo_linux_direct14_fan_hold && soc_ok)
#else
	if (soc_ok)
#endif
		fan_set_from_temp(soc_whole);

	// Set time and SoC temperature.
	if (fraction_ok)
		s_printf(label, "%02d:%02d "SYMBOL_DOT" "SYMBOL_TEMPERATURE" %02d.%d C",
			time.hour, time.min, soc_whole, (int)((soc_centi % 100) / 10));
	else s_printf(label, "%02d:%02d "SYMBOL_DOT" "SYMBOL_TEMPERATURE" N/A", time.hour, time.min);

	_exo_status_set_text(status_bar.time_temp, label);

	// Set battery percent and charging symbol.
	s_printf(label, " "SYMBOL_DOT" %d.%d%% ", (batt_percent >> 8) & 0xFF, (batt_percent & 0xFF) / 26);

	u8 batt_level = (batt_percent >> 8) & 0xFF;
	if (batt_level > 80)
		strcat(label, SYMBOL_BATTERY_FULL);
	else if (batt_level > 60)
		strcat(label, SYMBOL_BATTERY_3);
	else if (batt_level > 40)
		strcat(label, SYMBOL_BATTERY_2);
	else if (batt_level > 15)
		strcat(label, SYMBOL_BATTERY_1);
	else
		strcat(label, "#FF3C28 "SYMBOL_BATTERY_EMPTY"#");

	// Set charging symbol.
	if (charge_status)
		strcat(label, " #FFDD00 "SYMBOL_CHARGE"#");

	_exo_status_set_text(status_bar.battery, label);

	// Set battery current draw and voltage.
	s_printf(label, "#%s%d", batt_curr >= 0 ? "96FF00 +" : "FF3C28 ", batt_curr / 1000);

	bool voltage_empty = batt_volt < 3200;
	s_printf(label + strlen(label), " mA# (%s%d mV%s)",
		voltage_empty ? "#FF8000 " : "", batt_volt,  voltage_empty ? " "SYMBOL_WARNING"#" : "");

	_exo_status_set_text(status_bar.battery_more, power_ok ? label : "Battery V/I: N/A");
	_exo_status_update_links();
	_exo_home_sample();
	_exo_link_render();
	_exo_drawer_refresh_status();
	/* Entire status task elapsed time, including render work, not CPU utilization. */
	u32 elapsed=get_tmr_us()-start_us, period=start_us-previous_start;
	int32_t share=EXO_TM_NA;
	if(have_start&&period>=1000000u&&period<=15000000u&&elapsed<=period)
		share=(int32_t)((u64)elapsed*1000000u/period);
	exo_tm_publish(&exo_telemetry,EXO_TM_STATUS_DUTY_PPM,get_tmr_ms(),share);
	previous_start=start_us;have_start=true;
}

static lv_res_t _create_mbox_payloads(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = { "\251", "\222Cancel", "\251", "" };
	lv_obj_t *mbox = exo_modal_create(LV_HOR_RES * 5 / 9);

	lv_mbox_set_text(mbox, "Select a payload to launch:");

	// Create a list with all found payloads.
	lv_obj_t *list = lv_list_create(mbox, NULL);
	exo_file_picker_style(list);
	payload_list = list;
	lv_obj_set_size(list, LV_HOR_RES * 3 / 7, LV_VER_RES * 3 / 7);
	lv_list_set_single_mode(list, true);

	if (sd_mount())
	{
		lv_mbox_set_text(mbox, "#FFDD00 Failed to init SD!#");

		goto out_end;
	}

	dirlist_t *filelist = dirlist("bootloader/payloads", NULL, 0);
	sd_unmount();

	u32 i = 0;
	if (filelist)
	{
		while (true)
		{
			if (!filelist->name[i])
				break;
			lv_list_add(list, NULL, filelist->name[i], launch_payload);
			i++;
		}
		free(filelist);
	}
	if (!i)
		lv_mbox_set_text(mbox, "No payloads found in bootloader/payloads.");

out_end:
	lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action);

	exo_modal_present(mbox);

	return LV_RES_OK;
}
/* One selector for immediate launch and persistent Auto Boot. Source-local
 * indices are preserved across pages, including disabled entries. */
#define EXO_BOOT_PAGE_SIZE 8u
#define EXO_BOOT_SOURCE_LIMIT 255u
#define EXO_BOOT_VISIBLE_MAX 10u
#include "registry/machine_profile_draft.h"
struct exo_boot_preview {
	lv_obj_t *row;
	char name[80], machine[96], runtime[96];
	const char *source;
	bool translated;
};
static struct {
	lv_obj_t *win, *rows, *status, *previous, *next;
	lv_obj_t *preview, *preview_page, *inspect, *launch, *selected;
	lv_obj_t *edit[5];
	struct exo_machine_profile_draft original, draft;
	bool editing, dirty;
	struct exo_boot_preview entries[EXO_BOOT_VISIBLE_MAX];
	unsigned page, total, page_size;
	bool more, combined, automatic, truncated, invalid_main;
	void (*select)(unsigned index, bool more);
} boot_picker;

static lv_res_t _win_launch_close_action(lv_obj_t *btn)
{
	lv_obj_del(lv_win_get_from_btn(btn));
	memset(&boot_picker, 0, sizeof(boot_picker));
	close_btn = NULL;
	return LV_RES_INV;
}

static lv_res_t _boot_choose(lv_obj_t *btn)
{
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(btn);
	unsigned id = ext->idx & 255u;
	bool more = (ext->idx & 256u) != 0;
	if (!id)
		return LV_RES_OK;
	if (boot_picker.automatic)
	{
		void (*select)(unsigned, bool) = boot_picker.select;
		lv_obj_del(boot_picker.win);
		memset(&boot_picker, 0, sizeof(boot_picker));
		close_btn = NULL;
		select(id, more);
		return LV_RES_INV;
	}
	_launch_hos(id, more);
	return LV_RES_OK;
}

static lv_res_t _boot_disable_auto(lv_obj_t *btn)
{
	(void)btn;
	void (*select)(unsigned, bool) = boot_picker.select;
	lv_obj_del(boot_picker.win);
	memset(&boot_picker, 0, sizeof(boot_picker));
	close_btn = NULL;
	select(0, false);
	return LV_RES_INV;
}

static lv_res_t logs_onoff_toggle(lv_obj_t *btn)
{
	launch_logs_enable = !launch_logs_enable;
	lv_obj_t *label = lv_obj_get_child(btn, NULL);
	lv_label_set_text(label, launch_logs_enable ? "Logs: ON" : "Logs: OFF");
	return LV_RES_OK;
}

#include "theme/flat_rows.h"

static void _exo_row_palette(lv_style_t *normal, lv_style_t *active)
{
	lv_theme_t *th = lv_theme_get_current();
	exo_flat_row_styles(normal, active, th->btn.rel);
	if (!(exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
	{
		normal->body.main_color = th->btn.rel->body.main_color;
		normal->body.grad_color = normal->body.main_color;
		normal->body.border.color = th->btn.rel->body.border.color;
		active->body.main_color = th->btn.pr->body.main_color;
		active->body.grad_color = active->body.main_color;
		active->body.border.color = COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);
	}
	_exo_theme_style(normal,EXUI_THEME_SURFACE,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
	_exo_theme_style(active,EXUI_THEME_ACTIVE,EXUI_THEME_ACCENT,EXUI_THEME_ACCENT);
}

/* Shared console-menu palette. Keep legacy command buttons separate:
 * menu rows are flat, with an accent edge only when active. */
static void _exo_menu_row_palette(lv_style_t *normal, lv_style_t *active)
{
	_exo_row_palette(normal, active);
	normal->body.opa = LV_OPA_TRANSP;
	normal->body.border.width = 0;
	normal->body.radius = 0;
	active->body.radius = 0;
	active->body.border.part = LV_BORDER_LEFT;
	active->body.border.width = 3;
}

static lv_obj_t *_boot_button(lv_obj_t *parent, int x, int y, int width,
                              const char *label, lv_action_t action)
{
	static lv_style_t normal, pressed;
	_exo_row_palette(&normal, &pressed);
	lv_obj_t *button = lv_btn_create(parent, NULL);
	lv_btn_set_fit(button, false, false);
	lv_btn_set_layout(button, LV_LAYOUT_OFF);
	lv_btn_set_style(button, LV_BTN_STYLE_REL, &normal);
	lv_btn_set_style(button, LV_BTN_STYLE_PR, &pressed);
	lv_obj_set_size(button, width, 48);
	lv_obj_set_pos(button, x, y);
	lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);
	lv_obj_t *name = lv_label_create(button, NULL);
	lv_obj_set_style(name, &hint_small_style_white);
	lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
	lv_obj_set_width(name, width - 24);
	lv_label_set_text(name, label);
	lv_obj_align(name, NULL, LV_ALIGN_IN_LEFT_MID, 12, 0);
	return button;
}

/* Compact service rows for split and legacy firmware screens. Keep the
 * native action bound directly to the button so input dispatch is unchanged. */
lv_obj_t *exo_ui_window_row(lv_obj_t *parent, unsigned row, const char *label,
                            const char *help, lv_action_t action)
{
	int y = 64 + row * 76;
	/* Measured split viewport: 980px usable width, two-column rows. */
	lv_obj_t *button = _boot_button(parent, 24, y, 420, label, action);
	lv_obj_set_height(button, 64);
	if (help)
	{
		lv_obj_t *detail = lv_label_create(parent, NULL);
		lv_obj_set_style(detail, &hint_small_style_white);
		lv_label_set_long_mode(detail, LV_LABEL_LONG_BREAK);
		lv_obj_set_width(detail, 500);
		lv_label_set_recolor(detail, true);
		lv_label_set_static_text(detail, help);
		lv_obj_set_pos(detail, 464, y + 4);
	}
	return button;
}

/* Selection is presentation-only; the existing source-local launch
 * callback is reached only through explicit Launch (or Auto Boot). */
static void _boot_enable_button(lv_obj_t *button, bool enabled);

static void _boot_preview_copy(char *dst, size_t cap, const char *src)
{
	size_t n = src ? strlen(src) : 0;
	if (n >= cap) n = cap - 1;
	if (n) memcpy(dst, src, n);
	dst[n] = 0;
}

static void _boot_preview_text(const char *text)
{
	lv_label_set_text(boot_picker.preview, text);
	lv_obj_t *page = boot_picker.preview_page;
	lv_page_set_scrl_height(page, MAX(300, lv_obj_get_height(boot_picker.preview) + 16));
	lv_obj_t *scrl = lv_page_get_scrl(page);
#if USE_LV_ANIMATION
	lv_anim_del(scrl, (lv_anim_fp_t)lv_obj_set_y);
#endif
	lv_obj_set_y(scrl, 0);
}

/* Only explicitly marked editor drafts can be changed, in RAM only. */
static void _boot_edit_clear(void)
{
	boot_picker.editing = boot_picker.dirty = false;
	memset(&boot_picker.original, 0, sizeof boot_picker.original);
	memset(&boot_picker.draft, 0, sizeof boot_picker.draft);
	for (unsigned i = 0; i < 5; ++i)
	{
		lv_obj_set_hidden(boot_picker.edit[i], true);
		_boot_enable_button(boot_picker.edit[i], false);
	}
}

static void _boot_edit_render(void)
{
	char summary[320];
	struct exo_machine_profile_draft *d = &boot_picker.draft;
	boot_picker.dirty = d->vcpus != boot_picker.original.vcpus ||
		d->ram_mib != boot_picker.original.ram_mib;
	s_printf(summary, "Machine draft v1 | x86_64\nRequested vCPU: %u\nRequested RAM: %u MiB\n%s\nNot runtime-approved. No SD writes.",
		d->vcpus, d->ram_mib, boot_picker.dirty ? "Unsaved preview; reset before launch." : "Temporary editor; launch uses saved file.");
	_boot_preview_text(summary);
	int y = lv_obj_get_height(boot_picker.preview) + 16;
	for (unsigned i = 0; i < 5; ++i)
	{
		lv_obj_set_pos(boot_picker.edit[i], 8 + (i % 2) * 148, y + (i / 2) * 52);
		lv_obj_set_hidden(boot_picker.edit[i], false);
	}
	_boot_enable_button(boot_picker.edit[0], d->vcpus > 1);
	_boot_enable_button(boot_picker.edit[1], d->vcpus < 64);
	_boot_enable_button(boot_picker.edit[2], d->ram_mib > 1);
	_boot_enable_button(boot_picker.edit[3], d->ram_mib < 65536);
	_boot_enable_button(boot_picker.edit[4], boot_picker.dirty);
	lv_page_set_scrl_height(boot_picker.preview_page, MAX(300, y + 164));
	_boot_enable_button(boot_picker.launch, !boot_picker.dirty);
	_boot_enable_button(boot_picker.inspect, !boot_picker.dirty);
}

static lv_res_t _boot_edit_action(lv_obj_t *btn)
{
	if (!boot_picker.editing || !boot_picker.selected || boot_picker.automatic)
		return LV_RES_OK;
	for (unsigned i = 0; i < 5; ++i)
	{
		if (btn != boot_picker.edit[i]) continue;
		if (i == 4)
			boot_picker.draft = boot_picker.original;
		else if (!exo_machine_draft_adjust(&boot_picker.draft, (enum exo_machine_edit_action)i))
			return LV_RES_OK;
		_boot_edit_render();
		break;
	}
	return LV_RES_OK;
}

/* The handoff ABI does not negotiate this editor schema. Never rewrite
 * a machine file or interpret requested resources as runtime capacity. */
static lv_res_t _boot_inspect_machine(lv_obj_t *btn)
{
	(void)btn;
	if (boot_picker.automatic || !boot_picker.selected || boot_picker.dirty)
		return LV_RES_OK;
	_boot_edit_clear();
	const struct exo_boot_preview *entry = NULL;
	for (unsigned i = 0; i < EXO_BOOT_VISIBLE_MAX; ++i)
		if (boot_picker.entries[i].row == boot_picker.selected &&
		    boot_picker.entries[i].source && boot_picker.entries[i].translated)
			entry = &boot_picker.entries[i];
	if (!entry || !skr_machine_path_ok(entry->machine))
		return LV_RES_OK;

	bool mounted_here = !sd_get_card_mounted();
	if (mounted_here && sd_mount())
	{
		_boot_preview_text("SD mount failed. Profile not read.");
		return LV_RES_OK;
	}

	FIL file;
	char raw[1025];
	UINT got = 0;
	bool truncated = false;
	FRESULT result = f_open(&file, entry->machine, FA_READ | FA_OPEN_EXISTING);
	if (result == FR_OK)
	{
		truncated = f_size(&file) > sizeof raw - 1;
		result = f_read(&file, raw, sizeof raw - 1, &got);
		FRESULT closed = f_close(&file);
		if (result == FR_OK) result = closed;
	}
	if (mounted_here) sd_unmount();
	if (result != FR_OK)
	{
		_boot_preview_text("Cannot read machine profile. No data changed.");
		return LV_RES_OK;
	}
	struct exo_machine_profile_draft draft;
	enum exo_machine_profile_status schema = truncated ? EXO_MACHINE_OPAQUE :
		exo_machine_profile_parse(raw, got, &draft);
	if (schema == EXO_MACHINE_DRAFT)
	{
		boot_picker.original = boot_picker.draft = draft;
		boot_picker.editing = true;
		_boot_edit_render();
		return LV_RES_OK;
	}
	if (schema == EXO_MACHINE_INVALID)
	{
		_boot_preview_text("Invalid editor draft v1. Missing, duplicate or unsupported fields. No data changed.");
		return LV_RES_OK;
	}
	/* LVGL receives plain bounded text, never markup or binary controls. */
	for (UINT i = 0; i < got; ++i)
	{
		unsigned char ch = (unsigned char)raw[i];
		if (ch == '\r' || ch == '\t') raw[i] = ' ';
		else if (ch != '\n' && (ch < 32 || ch > 126)) raw[i] = '?';
	}
	raw[got] = 0;
	char detail[1248];
	s_printf(detail, "Machine profile (read-only)\n%s\n\n%s%s",
		entry->machine, got ? raw : "(empty file)",
		truncated ? "\n\n[First 1024 bytes only]" : "");
	_boot_preview_text(detail);
	return LV_RES_OK;
}

static lv_res_t _boot_preview_select(lv_obj_t *btn)
{
	if (boot_picker.dirty)
		return LV_RES_OK; /* Explicit Reset before switching profiles. */
	for (unsigned i = 0; i < EXO_BOOT_VISIBLE_MAX; ++i)
	{
		const struct exo_boot_preview *entry = &boot_picker.entries[i];
		if (entry->row != btn || !entry->source) continue;
		_boot_edit_clear();
		char detail[400];
		s_printf(detail, "%s\n\nSource: %s\n\n%s%s%s%s",
			entry->name, entry->source,
			entry->translated ? "Machine profile:\n" : "Native boot entry.\n",
			entry->translated ? entry->machine : "Architecture/resources not inferred from INI.",
			entry->translated ? "\n\nRuntime:\n" : "",
			entry->translated ? entry->runtime : "");
		_boot_preview_text(detail);
		boot_picker.selected = btn;
		_boot_enable_button(boot_picker.inspect,
			entry->translated && skr_machine_path_ok(entry->machine));
		_boot_enable_button(boot_picker.launch, true);
		break;
	}
	return LV_RES_OK;
}

static lv_res_t _boot_launch_selected(lv_obj_t *btn)
{
	(void)btn;
	if (!boot_picker.selected || boot_picker.automatic || boot_picker.dirty)
		return LV_RES_OK;
	/* Reuse the existing validated row and source-local identity. */
	for (unsigned i = 0; i < EXO_BOOT_VISIBLE_MAX; ++i)
		if (boot_picker.entries[i].row == boot_picker.selected &&
		    boot_picker.entries[i].source)
			return _boot_choose(boot_picker.selected);
	return LV_RES_OK;
}

/* Parse the same choice order as the native launcher. Never derive identity
 * from a displayed (possibly truncated or duplicated) name. */
static void _boot_list_source(bool more, bool validate_only)
{
	LIST_INIT(sections);
	const char *path = more ? "bootloader/ini" : exo_config_read_path(EXO_MAIN_INI, EXO_MAIN_BAK);
	if (ini_parse(&sections, path, more))
	{
		if (!more)
			boot_picker.invalid_main = true;
		ini_free(&sections);
		return;
	}
	/* Native main dispatch counts choices around the first [config] header.
	 * Reject ambiguous main layouts instead of risking a different OS boot. */
	if (!more)
	{
		bool config_seen = false;
		LIST_FOREACH_ENTRY(ini_sec_t, entry, &sections, link)
		{
			if (entry->type != INI_CHOICE)
				continue;
			bool is_config = entry->name && !strcmp(entry->name, "config");
			if (!entry->name || is_config == config_seen)
			{
				boot_picker.invalid_main = true;
				ini_free(&sections);
				return;
			}
			config_seen = true;
		}
		if (!config_seen)
		{
			boot_picker.invalid_main = true;
			ini_free(&sections);
			return;
		}
	}
	if (validate_only)
	{
		ini_free(&sections);
		return;
	}
	unsigned idx = 0;
	LIST_FOREACH_ENTRY(ini_sec_t, sec, &sections, link)
	{
		if (sec->type != INI_CHOICE || !sec->name || !strcmp(sec->name, "config"))
			continue;
		if (++idx > EXO_BOOT_SOURCE_LIMIT)
		{
			boot_picker.truncated = true;
			break;
		}
		unsigned absolute = boot_picker.total++;
		unsigned start = boot_picker.page * boot_picker.page_size;
		if (absolute < start || absolute >= start + boot_picker.page_size)
			continue;
		bool payload = false;
		struct skr_entry skr = {0};
		LIST_FOREACH_ENTRY(ini_kv_t, kv, &sec->kvs, link)
		{
			if (!strcmp(kv->key, "payload"))
				payload = true;
			skr_entry_add(&skr, kv->key, kv->val);
		}
		enum skr_route route = skr_entry_route(&skr);
		int pitch = boot_picker.page_size == 10 ? 43 : 54;
		int y = 6 + (absolute - start) * pitch;
		lv_obj_t *button = _boot_button(boot_picker.rows, 24, y, 610, sec->name,
			boot_picker.automatic ? _boot_choose : _boot_preview_select);
		lv_obj_set_height(button, pitch - 5);
		lv_obj_align(lv_obj_get_child(button, NULL), NULL, LV_ALIGN_IN_LEFT_MID, 12, 0);
		lv_btn_ext_t *ext = lv_obj_get_ext_attr(button);
		ext->idx = idx | (more ? 256u : 0u);
		const char *source_text = route == SKR_INVALID ? "Invalid Skrillex entry" :
			route == SKR_PAYLOAD ? (more ? "Additional / Skrillex" : "Main / Skrillex") :
			more ? (payload ? "Additional / Payload" : "Additional / System") :
			(payload ? "Main / Payload" : "Main / System");
		if (boot_picker.automatic)
		{
			lv_obj_t *source = lv_label_create(boot_picker.rows, NULL);
			lv_obj_set_style(source, &hint_small_style_white);
			lv_label_set_static_text(source, source_text);
			lv_label_set_long_mode(source, LV_LABEL_LONG_DOT);
			lv_obj_set_width(source, 320);
			lv_obj_set_pos(source, 650, y + 12);
		}
		else if (route != SKR_INVALID && absolute - start < EXO_BOOT_VISIBLE_MAX)
		{
			struct exo_boot_preview *entry = &boot_picker.entries[absolute - start];
			entry->row = button;
			entry->source = source_text;
			entry->translated = route == SKR_PAYLOAD;
			_boot_preview_copy(entry->name, sizeof entry->name, sec->name);
			if (entry->translated)
			{
				_boot_preview_copy(entry->machine, sizeof entry->machine,
					skr.machine_seen ? skr.machine : "Not specified");
				_boot_preview_copy(entry->runtime, sizeof entry->runtime,
					skr_entry_payload(&skr));
			}
		}
		if (!boot_picker.automatic && route == SKR_INVALID)
		{
			lv_obj_t *name = lv_obj_get_child(button, NULL);
			lv_label_set_static_text(name, "Invalid Skrillex entry (disabled)");
		}
		if (route == SKR_INVALID)
		{
			lv_obj_set_click(button, false);
			lv_btn_set_state(button, LV_BTN_STATE_INA);
		}
	}
	ini_free(&sections);
}

static void _boot_enable_button(lv_obj_t *button, bool enabled)
{
	lv_obj_set_click(button, enabled);
	lv_btn_set_state(button, enabled ? LV_BTN_STATE_REL : LV_BTN_STATE_INA);
}

static void _boot_render(void)
{
	/* Never carry a selected row across a list rebuild or page change. */
	boot_picker.selected = NULL;
	memset(boot_picker.entries, 0, sizeof(boot_picker.entries));
	if (!boot_picker.automatic)
	{
		_boot_edit_clear();
		_boot_preview_text("Select a boot entry to inspect its configuration.\n\nLaunch requires a separate action.");
		_boot_enable_button(boot_picker.inspect, false);
		_boot_enable_button(boot_picker.launch, false);
	}
	lv_obj_clean(boot_picker.rows);
	boot_picker.total = 0;
	boot_picker.truncated = false;
	boot_picker.invalid_main = false;
	bool mount_failed = sd_mount();
	if (!mount_failed)
	{
		_boot_list_source(false, boot_picker.more);
		if (!boot_picker.invalid_main && (boot_picker.more || boot_picker.combined))
			_boot_list_source(true, false);
		sd_unmount();
	}
	unsigned pages = (boot_picker.total + boot_picker.page_size - 1) / boot_picker.page_size;
	if (boot_picker.page && boot_picker.page >= pages)
	{
		boot_picker.page = pages ? pages - 1 : 0;
		_boot_render();
		return;
	}
	char text[160];
	if (mount_failed)
		lv_label_set_text(boot_picker.status, "SD mount failed.");
	else if (boot_picker.invalid_main)
		lv_label_set_text(boot_picker.status, "Main INI must start with one [config] header.");
	else if (!boot_picker.total)
		lv_label_set_text(boot_picker.status, "No boot entries found.");
	else
	{
		s_printf(text, "Page %u / %u   |   %u entries%s", boot_picker.page + 1,
			pages, boot_picker.total, boot_picker.truncated ? " (255 per source limit)" : "");
		lv_label_set_text(boot_picker.status, text);
	}
	_boot_enable_button(boot_picker.previous, boot_picker.page > 0);
	_boot_enable_button(boot_picker.next, boot_picker.page + 1 < pages);
}

static lv_res_t _boot_previous(lv_obj_t *btn)
{
	(void)btn;
	if (!boot_picker.dirty && boot_picker.page)
	{
		--boot_picker.page;
		_boot_render();
	}
	return LV_RES_OK;
}

static lv_res_t _boot_next(lv_obj_t *btn)
{
	(void)btn;
	if (!boot_picker.dirty && (boot_picker.page + 1) * boot_picker.page_size < boot_picker.total)
	{
		++boot_picker.page;
		_boot_render();
	}
	return LV_RES_OK;
}

static lv_res_t _open_boot_entries(bool more, bool combined, bool default_mode,
                                    void (*select)(unsigned, bool))
{
	memset(&boot_picker, 0, sizeof(boot_picker));
	boot_picker.page_size = n_cfg.entries_5_col ? 10 : EXO_BOOT_PAGE_SIZE;
	boot_picker.more = more;
	boot_picker.combined = combined;
	boot_picker.automatic = select != NULL;
	boot_picker.select = select;
	boot_picker.win = exo_create_detail_window(select ? "Auto Boot - Default Entry" :
		default_mode ? "Exoboot - Boot Manager" : more ? "Additional Boot Entries" :
		"Boot Manager", _win_launch_close_action);
	lv_obj_t *win = boot_picker.win;
	if (select)
		lv_win_add_btn(win, NULL, "Disable Auto Boot", _boot_disable_auto);
	else
		lv_win_add_btn(win, NULL, "Logs: OFF", logs_onoff_toggle);
	launch_logs_enable = false;
	lv_win_set_layout(win, LV_LAYOUT_OFF);
	lv_obj_t *content = lv_win_get_content(win);
	lv_page_set_scrl_fit(content, false, false);
	lv_page_set_scrl_height(content, 572);
	boot_picker.rows = lv_cont_create(content, NULL);
	lv_cont_set_style(boot_picker.rows, &lv_style_transp);
	lv_cont_set_fit(boot_picker.rows, false, false);
	lv_cont_set_layout(boot_picker.rows, LV_LAYOUT_OFF);
	lv_obj_set_size(boot_picker.rows, 980, 440);
	lv_obj_set_pos(boot_picker.rows, 0, 0);
	lv_obj_set_click(boot_picker.rows, false);
	if (!boot_picker.automatic)
	{
		boot_picker.preview_page = lv_page_create(content, NULL);
		lv_page_set_style(boot_picker.preview_page, LV_PAGE_STYLE_BG, &lv_style_transp);
		lv_page_set_style(boot_picker.preview_page, LV_PAGE_STYLE_SCRL, &lv_style_transp);
		lv_page_set_scrl_layout(boot_picker.preview_page, LV_LAYOUT_OFF);
		lv_page_set_scrl_fit(boot_picker.preview_page, false, false);
		lv_obj_set_size(boot_picker.preview_page, 320, 312);
		lv_obj_set_pos(boot_picker.preview_page, 650, 8);
		_exo_scroll_page(boot_picker.preview_page);
		lv_page_set_scroll_propagation(boot_picker.preview_page, false);
		boot_picker.preview = lv_label_create(boot_picker.preview_page, NULL);
		lv_obj_set_style(boot_picker.preview, &hint_small_style_white);
		lv_label_set_recolor(boot_picker.preview, false);
		lv_label_set_long_mode(boot_picker.preview, LV_LABEL_LONG_BREAK);
		lv_obj_set_width(boot_picker.preview, 290);
		lv_obj_set_pos(boot_picker.preview, 8, 8);
		lv_obj_set_click(boot_picker.preview, false);
		static const char *const edit_labels[] = {"vCPU -", "vCPU +", "RAM -128", "RAM +128", "Reset"};
		for (unsigned i = 0; i < 5; ++i)
			boot_picker.edit[i] = _boot_button(boot_picker.preview_page, 8, 160,
				i == 4 ? 288 : 140, edit_labels[i], _boot_edit_action);
		boot_picker.inspect = _boot_button(content, 650, 330, 320, "Read machine profile", _boot_inspect_machine);
		boot_picker.launch = _boot_button(content, 650, 382, 320, "Launch selected", _boot_launch_selected);
	}
	boot_picker.previous = _boot_button(content, 24, 450, 180, "Previous", _boot_previous);
	boot_picker.next = _boot_button(content, 220, 450, 180, "Next", _boot_next);
	boot_picker.status = lv_label_create(content, NULL);
	lv_obj_set_style(boot_picker.status, &hint_small_style_white);
	lv_label_set_long_mode(boot_picker.status, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(boot_picker.status, 540);
	lv_obj_set_pos(boot_picker.status, 430, 462);
	_boot_render();
	return LV_RES_OK;
}

void exo_open_autoboot_picker(void (*select)(unsigned, bool))
{
	_open_boot_entries(false, true, false, select);
}

static lv_res_t _create_window_home_launch(lv_obj_t *btn)
{
	(void)btn;
	return _open_boot_entries(n_cfg.home_screen == 3, n_cfg.home_screen == 1, true, NULL);
}
static lv_res_t _uefi_boot_manager(lv_obj_t *btn)
{
	(void)btn;
	return _open_boot_entries(false, false, false, NULL);
}
static lv_res_t _uefi_more_entries(lv_obj_t *btn)
{
	(void)btn;
	return _open_boot_entries(true, false, false, NULL);
}

static lv_obj_t *exo_tabview;
#include "registry/root_routes.h"
#include "registry/zephyr_builtins.h"
#include "../../../design/exoboot-ui-r02/native/vector_cache.h"
#include "../../../design/exoboot-ui-r02/native/zephyr_view.h"
#include "../../../design/exoboot-ui-r02/generated/tokens.h"
#include <libs/lvgl/lv_draw/lv_draw.h>
static lv_obj_t *exo_nav[EXO_PAGE_COUNT];
static lv_obj_t *exo_nav_icon[EXO_PAGE_COUNT], *exo_nav_text[EXO_PAGE_COUNT];
static struct exv_cache exo_vector_cache;
static lv_obj_t *exo_root_rows[EXO_LEGACY_COUNT];
/* Stored as ID + 1, zero means no previous selection. */
static unsigned exo_root_last[EXO_ROOT_COUNT];
/* Persistent selection is independent of the transient LVGL press state. */
static lv_style_t exo_root_row_normal, exo_root_row_selected;
static struct {
	lv_obj_t *title, *summary, *details;
	lv_obj_t *page, *count, *hint;
} exo_root_inspector[EXO_ROOT_COUNT];

/* Read-only, bounded media inventory. Never auto-boot or create files.
 * Existing emuMMC tools remain a separate native workflow. */
static lv_res_t _exo_media_inventory(int optical)
{
	lv_obj_t *win = exo_create_detail_window(optical ? "Virtual Platform / ISO inventory" : "Virtual Platform / Virtual disks", NULL);
	lv_obj_t *content = lv_win_get_content(win);
	lv_win_set_layout(win, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(content, false, false);
	lv_page_set_scrl_height(content, 800);
	exo_detail_enable_scroll(win);
	lv_obj_t *label = lv_label_create(content, NULL);
	lv_label_set_long_mode(label, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(label, 940);
	lv_label_set_static_text(label, optical ?
		"Read-only ISO inventory: exoboot/iso/ (first 8 matches, up to 128 entries)" :
		"Read-only disk inventory: exoboot/disks/ (first 8 matches, up to 128 entries)");
	lv_obj_set_pos(label, 24, 8);
	bool mounted_here = !sd_get_card_mounted();
	if (mounted_here && sd_mount())
	{
		lv_label_set_static_text(label, "SD mount failed. No images inspected.");
		return LV_RES_INV;
	}
	DIR dir;
	FILINFO info;
	FIL file;
	static unsigned char scratch[EXO_ISO_SECTOR] __attribute__((aligned(4096)));
	static unsigned char qc_scratch[512] __attribute__((aligned(4096)));
	unsigned shown = 0;
	const char *directory = optical ? "exoboot/iso" : "exoboot/disks";
	FRESULT fr = f_opendir(&dir, directory);
	if (fr != FR_OK)
	{
		lv_label_set_static_text(label, "Cannot open image directory. Create it on a computer and add images.");
		goto done;
	}
	for (unsigned i = 0; i < 128 && shown < 8; i++)
	{
		fr = f_readdir(&dir, &info);
		if (fr != FR_OK || !info.fname[0])
			break;
		if (info.fattrib & (AM_DIR | AM_VOL))
			continue;
		size_t n = strlen(info.fname);
		char path[96];
		if (n > 70)
			continue;
		s_printf(path, "%s/%s", directory, info.fname);
		enum exo_image_kind kind = exo_image_path(path);
		if (!kind || (optical && kind != EXO_IMAGE_ISO))
			continue;
		const char *status = "Open failed";
		unsigned long mib = (unsigned long)((uint64_t)info.fsize >> 20);
		if (kind == EXO_IMAGE_VHDX)
			status = "Recognized extension / backend not implemented";
		else if (f_open(&file, path, FA_READ | FA_OPEN_EXISTING) == FR_OK)
		{
			struct exo_fatfs_raw raw;
			struct exo_block block;
			int rc = exo_raw_attach(&raw, &block, &file, optical ? EXO_ISO_SECTOR : 512, 0);
			if (!rc && optical)
			{
				struct exo_iso_info iso = {0};
				rc = exo_iso_inspect(&block, scratch, sizeof scratch, &iso);
				if (!rc && iso.boot_record_present)
				{
					struct exo_et_catalog cat = {0};
					int et = exo_et_inspect(&block, scratch, sizeof scratch, &cat);
					unsigned bios = 0, efi = 0;
					if (!et)
					{
						for (unsigned j = 0; j < cat.count; j++)
						{
							bios |= cat.entries[j].platform == EXO_ET_BIOS;
							efi |= cat.entries[j].platform == EXO_ET_EFI;
						}
						status = bios && efi ? "Catalog: BIOS + EFI entries" :
							efi ? "Catalog: EFI entry" : bios ? "Catalog: BIOS entry" : "Catalog: no supported entries";
					}
					else
						status = "El Torito marker / catalog invalid or unsupported";
				}
				else if (!rc)
					status = "ISO9660 / no El Torito marker";
			}
			else if (!rc)
			{
				struct exo_qcow2 qc;
				struct exo_block guest;
				const struct exo_block *disk = &block;
				if (kind == EXO_IMAGE_QCOW2)
				{
					rc = exo_qcow2_attach(&qc, &guest, &block, qc_scratch, sizeof qc_scratch);
					if (!rc)
						disk = &guest;
				}
				if (!rc)
				{
					struct exo_partition_info pi = {0};
					int pr = exo_partition_inspect(disk, scratch, sizeof scratch, &pi);
					status = pr ? "Partition inspection failed / unsupported" :
						pi.kind == EXO_PART_GPT ? "Primary GPT CRC/ranges valid" :
						pi.kind == EXO_PART_MBR ? "Primary MBR ranges valid" : "No recognized partition table";
				}
			}
			if (rc)
				status = "Invalid, unsupported or unreadable image";
			if (f_close(&file) != FR_OK)
				status = "Close failed";
		}
		char line[200];
		s_printf(line, "%s  |  %u MiB file\n%s", info.fname, (u32)mib, status);
		lv_obj_t *entry = lv_label_create(content, NULL);
		lv_label_set_long_mode(entry, LV_LABEL_LONG_BREAK);
		lv_obj_set_width(entry, 940);
		lv_label_set_text(entry, line);
		lv_obj_set_pos(entry, 24, 76 + shown * 86);
		shown++;
	}
	FRESULT close_result = f_closedir(&dir);
	if (fr != FR_OK || close_result != FR_OK)
		lv_label_set_static_text(label, "Directory read/close error. Results may be incomplete.");
	else if (!shown)
		lv_label_set_static_text(label, "No supported image names found in the bounded scan.");
done:
	if (mounted_here)
		sd_unmount();
	return LV_RES_INV;
}

/* Primary firmware front page. Native operations retain their existing callbacks.
 * The old Home button tree is not instantiated. Subpages are migrated separately. */
static lv_res_t _uefi_setup(lv_obj_t *btn)
{
	(void)btn;
	lv_tabview_set_tab_act(exo_tabview, EXO_PAGE_SETUP, false);
	return LV_RES_OK;
}



static lv_res_t _uefi_iso(lv_obj_t *btn)
{
	(void)btn;
	return _exo_media_inventory(1);
}

static lv_res_t _uefi_disks(lv_obj_t *btn)
{
	(void)btn;
	return _exo_media_inventory(0);
}

static lv_style_t exo_normal, exo_pressed, exo_heading, exo_sub, exo_disabled, exo_row_text;
static lv_style_t exo_rule, exo_nav_label, exo_nav_selected_label;

static void _exo_divider(lv_obj_t *parent, int x, int y, int width)
{
	lv_obj_t *rule = lv_cont_create(parent, NULL);
	lv_cont_set_fit(rule, false, false);
	lv_cont_set_style(rule, &exo_rule);
	lv_obj_set_size(rule, width, 1);
	lv_obj_set_pos(rule, x, y);
	lv_obj_set_click(rule, false);
}

void exo_ui_page(lv_obj_t *parent, const char *title, const char *subtitle)
{
	lv_theme_t *th = lv_theme_get_current();
	lv_page_set_scrl_layout(parent, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(parent, false, false);
	lv_page_set_scrl_height(parent, 592);
	_exo_menu_row_palette(&exo_normal, &exo_pressed);
	lv_style_copy(&exo_disabled, &exo_normal);
	exo_disabled.body.opa = LV_OPA_COVER;
	exo_disabled.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_DISABLED) : EXO_DISABLED);
	exo_disabled.body.grad_color = exo_disabled.body.main_color;
	exo_disabled.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_DISABLED_TEXT) : EXO_DISABLED_TEXT);
	lv_style_copy(&exo_heading, th->label.prim);
	exo_heading.text.font = &interui_30;
	exo_heading.text.letter_space = 1;
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		exo_heading.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_ACCENT) : EXO_ACCENT);
	else
		exo_heading.text.color = COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);
	lv_style_copy(&exo_sub, &hint_small_style_white);
	exo_sub.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_MUTED) : EXO_MUTED);
	lv_style_copy(&exo_row_text, &exo_sub);
	exo_row_text.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_TEXT) : EXO_TEXT);
	exo_row_text.text.letter_space = 0;
	lv_style_copy(&exo_rule, &lv_style_plain_color);
	exo_rule.body.main_color = (exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)) ?
		LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_BORDER) : EXO_BORDER) : th->btn.rel->body.border.color;
	exo_rule.body.grad_color = exo_rule.body.main_color;
	exo_rule.body.border.width = 0;
	exo_rule.body.shadow.width = 0;
	exo_rule.body.opa = LV_OPA_COVER;
	_exo_theme_style(&exo_disabled,EXUI_THEME_DISABLED,EXUI_THEME_DISABLED_TEXT,EXUI_THEME_BORDER);
	_exo_theme_style(&exo_heading,NO_THEME_ROLE,EXUI_THEME_ACCENT,NO_THEME_ROLE);
	_exo_theme_style(&exo_sub,NO_THEME_ROLE,EXUI_THEME_MUTED,NO_THEME_ROLE);
	_exo_theme_style(&exo_row_text,NO_THEME_ROLE,EXUI_THEME_TEXT,NO_THEME_ROLE);
	_exo_theme_style(&exo_rule,EXUI_THEME_BORDER,NO_THEME_ROLE,NO_THEME_ROLE);
	lv_obj_t *heading = lv_label_create(parent, NULL);
	lv_obj_set_style(heading, &exo_heading);
	lv_label_set_static_text(heading, title);
	lv_obj_set_pos(heading, 24, 12);
	lv_obj_t *hint = lv_label_create(parent, NULL);
	lv_obj_set_style(hint, &exo_sub);
	lv_label_set_static_text(hint, subtitle);
	lv_label_set_long_mode(hint, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(hint, 980);
	lv_obj_set_pos(hint, 24, 46);
	_exo_divider(parent, 24, 80, 980);
}

lv_obj_t *exo_ui_row(lv_obj_t *parent, int column, int row, const char *label,
                    const char *description, lv_action_t action)
{
	int x = 24;
	int y = 88 + (column * 4 + row) * 62;
	lv_obj_t *button = lv_btn_create(parent, NULL);
	lv_btn_set_fit(button, false, false);
	lv_btn_set_layout(button, LV_LAYOUT_OFF);
	lv_btn_set_style(button, LV_BTN_STYLE_REL, &exo_normal);
	lv_btn_set_style(button, LV_BTN_STYLE_PR, &exo_pressed);
	lv_btn_set_style(button, LV_BTN_STYLE_TGL_REL, &exo_normal);
	lv_btn_set_style(button, LV_BTN_STYLE_TGL_PR, &exo_pressed);
	lv_btn_set_style(button, LV_BTN_STYLE_INA, &exo_disabled);
	lv_obj_set_size(button, 565, 52);
	lv_obj_set_pos(button, x, y);
	lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);
	lv_obj_t *text = lv_label_create(button, NULL);
	lv_obj_set_style(text, &exo_row_text);
	lv_label_set_recolor(text, true);
	lv_label_set_static_text(text, label);
	/* Retain the title as the sole child: several existing callbacks read
	 * or replace lv_obj_get_child(button, NULL) as the command identity.
	 * A noninteractive sibling draws the short line within the row. */
	if (description)
	{
		/* Reserve a common trailing slot for a switch or selected value.
		 * Crop only the display, never the underlying command string. */
		lv_label_set_long_mode(text, LV_LABEL_LONG_CROP);
		lv_obj_set_size(text, 350, 24);
		lv_obj_align(text, NULL, LV_ALIGN_IN_TOP_LEFT, 12, 2);
		lv_obj_t *brief = lv_label_create(parent, NULL);
		lv_obj_set_style(brief, &exo_sub);
		lv_label_set_recolor(brief, true);
		lv_label_set_long_mode(brief, LV_LABEL_LONG_CROP);
		lv_label_set_text(brief, description);
		lv_obj_set_size(brief, 350, 24);
		lv_obj_set_pos(brief, x + 12, y + 27);
		lv_obj_set_click(brief, false);
		lv_obj_t *detail = lv_label_create(parent, NULL);
		lv_obj_set_style(detail, &exo_sub);
		lv_label_set_recolor(detail, true);
		lv_label_set_static_text(detail, description);
		lv_label_set_long_mode(detail, LV_LABEL_LONG_BREAK);
		lv_obj_set_width(detail, 388);
		lv_obj_set_pos(detail, 610, y + 3);
		lv_obj_set_click(detail, false);
		_exo_divider(parent, x, y + 56, 565);
	}
	else
		lv_obj_align(text, NULL, LV_ALIGN_IN_LEFT_MID, 12, 0);
	return button;
}


/* Compact controls own no row-level decorations or preview siblings.
 * The same native click callback remains the single activation path. */
lv_obj_t *exo_ui_compact_action(lv_obj_t *parent, int x, int y, int width,
                                int height, const char *label, lv_action_t action)
{
	lv_obj_t *button = lv_btn_create(parent, NULL);
	lv_btn_set_fit(button, false, false);
	lv_btn_set_layout(button, LV_LAYOUT_OFF);
	lv_btn_set_style(button, LV_BTN_STYLE_REL, &exo_normal);
	lv_btn_set_style(button, LV_BTN_STYLE_PR, &exo_pressed);
	lv_btn_set_style(button, LV_BTN_STYLE_INA, &exo_disabled);
	lv_obj_set_size(button, width, height);
	lv_obj_set_pos(button, x, y);
	lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);
	lv_obj_t *text = lv_label_create(button, NULL);
	lv_obj_set_style(text, &exo_row_text);
	lv_label_set_long_mode(text, LV_LABEL_LONG_CROP);
	lv_label_set_text(text, label);
	lv_obj_set_size(text, width - 8, 24);
	lv_label_set_align(text, LV_LABEL_ALIGN_CENTER);
	lv_obj_align(text, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_click(text, false);
	return button;
}

static void _create_tab_virtual_platform(lv_obj_t *parent)
{
	exo_ui_page(parent, "Virtual Platform",
	            "Image inspection and configuration. Guest USB hotplug unavailable.");
	exo_ui_row(parent, 0, 0, "Optical Images",
	           EXO_HELP_READ "Inspect ISO boot metadata.", _uefi_iso);
	exo_ui_row(parent, 0, 1, "Virtual Disks",
	           EXO_HELP_READ "Inspect disk formats and partitions.", _uefi_disks);
	exo_ui_row(parent, 0, 2, "emuMMC",
	           EXO_HELP_MENU "Select, create or repair emuMMC.", create_win_emummc_tools);
	lv_obj_t *guest = exo_ui_row(parent, 0, 3, "Skrillex Guest Execution",
	           EXO_HELP_UNAVAILABLE "Guest execution not enabled.", NULL);
	lv_obj_set_click(guest, false);
	lv_btn_set_state(guest, LV_BTN_STATE_INA);
	lv_obj_t *usb = exo_ui_row(parent, 0, 4, "Virtual USB drives",
	           EXO_HELP_UNAVAILABLE "Guest USB attachment is not yet implemented.", NULL);
	lv_obj_set_click(usb, false);
	lv_btn_set_state(usb, LV_BTN_STATE_INA);
	lv_page_set_scrl_height(parent,592);
}

static struct im_settings ipmi_draft={.hostname="exoboot",.port=443};
static enum im_boot_source ipmi_boot_source=IM_BOOT_NOT_READ;
void exo_ipmi_load_startup(void)
{
    if(ipmi_boot_source!=IM_BOOT_NOT_READ)return;
    ipmi_boot_source=im_boot_load(&ipmi_draft,sd_get_card_mounted());
}
static const char *_exo_ipmi_boot_message(void)
{
    switch(ipmi_boot_source){
    case IM_BOOT_PRIMARY:return "Startup: saved IPMI settings loaded into RAM.";
    case IM_BOOT_BACKUP:return "Startup: primary absent; backup loaded into RAM.";
    case IM_BOOT_DEFAULT_MISSING:return "Startup: no saved IPMI record; defaults.";
    case IM_BOOT_DEFAULT_INVALID:return "Startup: invalid IPMI record; defaults. Inspect backup.";
    case IM_BOOT_DEFAULT_IO:return "Startup: IPMI storage unavailable; defaults.";
    default:return "Startup: IPMI configuration not read.";
    }
}
/* Layout preview and public draft editor. Individual LVGL buttons retain the existing
 * controller navigation. No credential consumer or secret storage. */
static void _exo_wlan_keyboard_update(void)
{
    char mask[WK_MAX+1];
    wk_mask(&wlan_keyboard_preview,mask);
    lv_label_set_text(wlan_keyboard_mask,ipmi_edit.field?
        (ipmi_edit.length?ipmi_edit.text:"(empty)"):(mask[0]?mask:"(empty)"));
    for(unsigned i=0;i<WK_KEYS;i++){
        lv_obj_t *key=wlan_keyboard_keys[i];
        char c=wk_key(wlan_keyboard_preview.page,i),label[2]={c,0};
        lv_label_set_text(lv_obj_get_child(key,NULL),c==' '?"Space":label);
        lv_obj_align(lv_obj_get_child(key,NULL),NULL,LV_ALIGN_CENTER,0,0);
        bool allowed=c&&(!ipmi_edit.field||im_char(ipmi_edit.field,c));
        lv_obj_set_click(key,allowed);
        lv_btn_set_state(key,allowed?LV_BTN_STATE_REL:LV_BTN_STATE_INA);
    }
}
static lv_res_t _exo_wlan_key(lv_obj_t *btn)
{
    if(!wlan_keyboard_win)return LV_RES_OK;
    for(unsigned i=0;i<WK_KEYS;i++)if(btn==wlan_keyboard_keys[i]){
        if(ipmi_edit.field){
            if(im_append(&ipmi_edit,wk_key(wlan_keyboard_preview.page,i)))
                exo_status_set(ipmi_edit_status,EXO_STATUS_NEUTRAL,"Not saved. Close to discard edits.");
        }
        else {
            wk_press(&wlan_keyboard_preview,i);
            if(input_origin_preview)lv_label_set_text(input_origin_preview,io_label(_exo_input_origin(btn)));
        }
        _exo_wlan_keyboard_update();break;
    }
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_key_mode(lv_obj_t *btn)
{
    if(!wlan_keyboard_win)return LV_RES_OK;
    const char *label=lv_label_get_text(lv_obj_get_child(btn,NULL));
    if(!strcmp(label,"abc"))wlan_keyboard_preview.page=WK_LOWER;
    else if(!strcmp(label,"ABC"))wlan_keyboard_preview.page=WK_UPPER;
    else if(!strcmp(label,"Symbols"))wlan_keyboard_preview.page=WK_SYMBOLS;
    else if(!strcmp(label,"Backspace")){
        if(ipmi_edit.field){
            im_backspace(&ipmi_edit);
            exo_status_set(ipmi_edit_status,EXO_STATUS_NEUTRAL,"Not saved. Close to discard edits.");
        }
        else if(wlan_keyboard_preview.length)wlan_keyboard_preview.length--;
    }else if(!strcmp(label,"Clear")){
        if(ipmi_edit.field){
            ipmi_edit.length=0;memset(ipmi_edit.text,0,sizeof ipmi_edit.text);
            exo_status_set(ipmi_edit_status,EXO_STATUS_NEUTRAL,"Not saved. Close to discard edits.");
        }
        else wlan_keyboard_preview.length=0;
    }
    _exo_wlan_keyboard_update();
    return LV_RES_OK;
}
static lv_obj_t *_exo_wlan_key_button(lv_obj_t *parent,int x,int y,int w,
                                     const char *name,lv_action_t action)
{
    lv_obj_t *key=lv_btn_create(parent,NULL);
    lv_btn_set_fit(key,false,false);
    lv_btn_set_layout(key,LV_LAYOUT_OFF);
    lv_btn_set_style(key,LV_BTN_STYLE_REL,&exo_normal);
    lv_btn_set_style(key,LV_BTN_STYLE_PR,&exo_pressed);
    lv_btn_set_style(key,LV_BTN_STYLE_INA,&exo_disabled);
    lv_obj_set_size(key,w,52);lv_obj_set_pos(key,x,y);
    lv_btn_set_action(key,LV_BTN_ACTION_CLICK,action);
    lv_obj_t *label=lv_label_create(key,NULL);
    lv_obj_set_style(label,&exo_row_text);
    lv_label_set_recolor(label,false);lv_label_set_text(label,name);
    lv_obj_align(label,NULL,LV_ALIGN_CENTER,0,0);
    return key;
}
static lv_res_t _exo_ipmi_save_draft(lv_obj_t *btn)
{
    (void)btn;
    if(!wlan_keyboard_win||!ipmi_edit.field||!ipmi_edit_status)return LV_RES_OK;
    if(im_commit(&ipmi_draft,&ipmi_edit))
        exo_status_set(ipmi_edit_status,EXO_STATUS_NEUTRAL,"RAM draft updated. No service or account changed.");
    else exo_status_set(ipmi_edit_status,EXO_STATUS_WARNING,"Invalid value. Check format and length.");
    return LV_RES_OK;
}
static lv_res_t _exo_keyboard_open(enum im_field field)
{
    if(wlan_keyboard_win||exo_detail_count>=EXO_DETAIL_LIMIT)return LV_RES_OK;
    wlan_keyboard_preview=(struct wk_preview){0};
    ipmi_edit=(struct im_edit){.field=field};
    if(field==IM_HOSTNAME)memcpy(ipmi_edit.text,ipmi_draft.hostname,sizeof ipmi_edit.text);
    else if(field==IM_USERNAME)memcpy(ipmi_edit.text,ipmi_draft.username,sizeof ipmi_draft.username);
    else if(field==IM_PORT)s_printf(ipmi_edit.text,"%d",ipmi_draft.port);
    else if(field>=IM_ADDRESS&&field<=IM_DNS){
        uint32_t a=field==IM_ADDRESS?ipmi_draft.address:field==IM_MASK?ipmi_draft.mask:
            field==IM_GATEWAY?ipmi_draft.gateway:ipmi_draft.dns;
        s_printf(ipmi_edit.text,"%d.%d.%d.%d",(int)(a>>24),(int)((a>>16)&255),
            (int)((a>>8)&255),(int)(a&255));
    }
    ipmi_edit.length=strlen(ipmi_edit.text);
    wlan_keyboard_win=exo_create_detail_window(field==IM_HOSTNAME?"IPMI / Hostname":
        field==IM_USERNAME?"IPMI / Username":field==IM_PORT?"IPMI / HTTPS Port":
        field==IM_ADDRESS?"IPMI / IPv4 Address":field==IM_MASK?"IPMI / Subnet Mask":
        field==IM_GATEWAY?"IPMI / Gateway":field==IM_DNS?"IPMI / DNS":"Wi-Fi Keyboard / Preview",NULL);
    lv_obj_t *content=lv_win_get_content(wlan_keyboard_win);
    lv_page_set_scrl_layout(content,LV_LAYOUT_OFF);
    lv_page_set_scrl_fit(content,false,false);
    lv_page_set_scrl_height(content,500);
    lv_obj_t *hint=lv_label_create(content,NULL);
    lv_obj_set_style(hint,&hint_small_style_white);
    lv_label_set_long_mode(hint,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(hint,960);lv_obj_set_pos(hint,24,12);
    lv_label_set_text(hint,field?"Public RAM draft only. Never enter passwords here.":
        "Preview only. Do not enter a real password. WLAN driver unavailable.");
    wlan_keyboard_mask=lv_label_create(content,NULL);
    lv_obj_set_style(wlan_keyboard_mask,&exo_row_text);
    lv_label_set_recolor(wlan_keyboard_mask,false);
    lv_label_set_long_mode(wlan_keyboard_mask,LV_LABEL_LONG_DOT);
    lv_obj_set_width(wlan_keyboard_mask,960);lv_obj_set_pos(wlan_keyboard_mask,24,60);
    for(unsigned i=0;i<WK_KEYS;i++)
        wlan_keyboard_keys[i]=_exo_wlan_key_button(content,24+(i%10)*96,104+(i/10)*58,90,"",_exo_wlan_key);
    static const char *const controls[]={"abc","ABC","Symbols","Backspace","Clear"};
    for(unsigned i=0;i<5;i++)
        _exo_wlan_key_button(content,24+i*192,352,184,controls[i],_exo_wlan_key_mode);
    if(!field){
        input_origin_preview=lv_label_create(content,NULL);
        lv_obj_set_style(input_origin_preview,&exo_row_text);
        lv_label_set_recolor(input_origin_preview,false);
        lv_obj_set_pos(input_origin_preview,24,426);
        lv_label_set_text(input_origin_preview,"Input source: press a test key");
    }
    if(field){
        _exo_wlan_key_button(content,24,414,240,"Save draft",_exo_ipmi_save_draft);
        ipmi_edit_status=lv_label_create(content,NULL);
        lv_label_set_long_mode(ipmi_edit_status,LV_LABEL_LONG_BREAK);
        lv_obj_set_width(ipmi_edit_status,680);lv_obj_set_pos(ipmi_edit_status,280,420);
        exo_status_set(ipmi_edit_status,EXO_STATUS_NEUTRAL,"Not saved. Close to discard edits.");
    }
    _exo_wlan_keyboard_update();
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_keyboard(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_NONE);}
static lv_res_t _exo_ipmi_hostname(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_HOSTNAME);}
static lv_res_t _exo_ipmi_username(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_USERNAME);}
static lv_res_t _exo_ipmi_port(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_PORT);}
static void _exo_ipmi_notice(const char *message);
static lv_res_t _exo_ipmi_mdns(lv_obj_t *btn)
{
    ipmi_draft.mdns=!ipmi_draft.mdns;
    (void)btn;
    _exo_ipmi_notice(ipmi_draft.mdns?"mDNS draft: On. Not applied.":"mDNS draft: Off. Not applied.");
    return LV_RES_OK;
}
static lv_res_t _exo_ipmi_address(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_ADDRESS);}
static lv_res_t _exo_ipmi_mask(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_MASK);}
static lv_res_t _exo_ipmi_gateway(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_GATEWAY);}
static lv_res_t _exo_ipmi_dns(lv_obj_t *btn)
{(void)btn;return _exo_keyboard_open(IM_DNS);}
static lv_res_t _exo_ipmi_ip_mode(lv_obj_t *btn)
{
    ipmi_draft.static_ipv4=!ipmi_draft.static_ipv4;
    lv_label_set_text(lv_obj_get_child(btn,NULL),ipmi_draft.static_ipv4?"Mode: Static IPv4":"Mode: DHCP");
    return LV_RES_OK;
}
static lv_res_t _exo_ipmi_check_ipv4(lv_obj_t *btn)
{
    (void)btn;
    static const char *map[]={"OK",""};
    lv_obj_t *mbox=exo_modal_create(640);
    lv_mbox_set_text(mbox,im_ipv4_ready(&ipmi_draft)?
        "IPv4 draft valid. Not applied.":
        "Invalid IPv4 draft. Check address, mask and gateway.");
    lv_mbox_add_btns(mbox,map,nyx_mbox_action);
    exo_modal_present(mbox);
    return LV_RES_OK;
}
static lv_res_t _exo_ipmi_ipv4(lv_obj_t *btn)
{
    (void)btn;
    if(exo_detail_count>=EXO_DETAIL_LIMIT)return LV_RES_OK;
    lv_obj_t *win=exo_create_detail_window("IPMI / IPv4 Configuration",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    exo_ui_page(content,"Management IPv4","RAM draft only. No network changes. 0.0.0.0 means no gateway / DNS.");
    exo_ui_row(content,0,0,ipmi_draft.static_ipv4?"Mode: Static IPv4":"Mode: DHCP",
        EXO_HELP_CONFIG "Choose address method. Static fields ignored in DHCP.",_exo_ipmi_ip_mode);
    exo_ui_row(content,0,1,"IPv4 Address",EXO_HELP_CONFIG "Dedicated management endpoint.",_exo_ipmi_address);
    exo_ui_row(content,0,2,"Subnet Mask",EXO_HELP_CONFIG "Contiguous LAN mask /1 to /30.",_exo_ipmi_mask);
    exo_ui_row(content,0,3,"Default Gateway",EXO_HELP_CONFIG "Optional, same subnet.",_exo_ipmi_gateway);
    exo_ui_row(content,0,4,"DNS Server",EXO_HELP_CONFIG "Optional IPv4 resolver.",_exo_ipmi_dns);
    exo_ui_row(content,0,5,"Validate draft",EXO_HELP_READ "Check complete IPv4 configuration; no apply.",_exo_ipmi_check_ipv4);
    lv_page_set_scrl_height(content,500);
    return LV_RES_OK;
}
static void _exo_ipmi_notice(const char *message)
{
    static const char *map[]={"OK",""};
    lv_obj_t *mbox=exo_modal_create(640);
    lv_mbox_set_text(mbox,message);
    lv_mbox_add_btns(mbox,map,nyx_mbox_action);
    exo_modal_present(mbox);
}
static lv_res_t _exo_ipmi_storage_action(lv_obj_t *btn)
{
    const char *label=lv_label_get_text(lv_obj_get_child(btn,NULL));
    int save=!strcmp(label,"Save settings to SD");
    int backup=!strcmp(label,"Load backup into RAM");
    bool mounted_here=!sd_get_card_mounted();
    if(mounted_here&&sd_mount()){
        _exo_ipmi_notice("SD unavailable. Draft unchanged.");return LV_RES_OK;
    }
    enum im_io result=save?im_save(&ipmi_draft):im_load(&ipmi_draft,backup);
    if(mounted_here)sd_unmount();
    _exo_ipmi_notice(result==IM_IO_OK?(save?"Settings saved. Service disabled.":"Settings loaded into RAM. Not applied."):
        result==IM_IO_MISSING?"No saved settings found.":
        result==IM_IO_INVALID?"Invalid settings or record. No replacement committed.":
        "Storage error. Inspect SD and backup before retry.");
    return LV_RES_OK;
}
static lv_res_t _exo_ipmi_storage(lv_obj_t *btn)
{
    (void)btn;
    if(exo_detail_count>=EXO_DETAIL_LIMIT)return LV_RES_OK;
    lv_obj_t *win=exo_create_detail_window("IPMI / Configuration Storage",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    exo_ui_page(content,"Settings storage","Public settings only. Loading replaces the RAM draft; no network changes.");
    exo_ui_row(content,0,0,"Save settings to SD",EXO_HELP_WRITE "Validate and stage; retain prior record.",_exo_ipmi_storage_action);
    exo_ui_row(content,0,1,"Load saved settings",EXO_HELP_READ "Replace RAM draft from saved record.",_exo_ipmi_storage_action);
    exo_ui_row(content,0,2,"Load backup into RAM",EXO_HELP_READ "Inspect previous generation; no disk write.",_exo_ipmi_storage_action);
    return LV_RES_OK;
}
static lv_res_t _exo_ipmi_summary(lv_obj_t *btn)
{
    (void)btn;
    if(exo_detail_count>=EXO_DETAIL_LIMIT)return LV_RES_OK;
    lv_obj_t *win=exo_create_detail_window("IPMI / Current Draft",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    exo_ui_page(content,"Current configuration","Public RAM settings; browser service disabled. Not live network state.");
    const struct im_settings *d=&ipmi_draft;
    const uint32_t values[]={d->address,d->mask,d->gateway,d->dns};
    static const char *const names[]={"IPv4","Mask","Gateway","DNS"};
    char text[256],line[64];
    s_printf(text,"Hostname: %s\nAdministrator: %s\nHTTPS port: %d\nmDNS: %s\nAddress method: %s",
        d->hostname,d->username[0]?d->username:"(unset)",(int)d->port,
        d->mdns?"On":"Off",d->static_ipv4?"Static":"DHCP");
    lv_obj_t *label=lv_label_create(content,NULL);
    lv_obj_set_style(label,&exo_row_text);lv_label_set_recolor(label,false);
    lv_label_set_long_mode(label,LV_LABEL_LONG_BREAK);lv_obj_set_width(label,960);
    lv_label_set_text(label,text);lv_obj_set_pos(label,24,90);
    for(unsigned i=0;i<4;i++){
        uint32_t a=values[i];
        s_printf(line,"%s: %d.%d.%d.%d%s",names[i],(int)(a>>24),
            (int)((a>>16)&255),(int)((a>>8)&255),(int)(a&255),
            d->static_ipv4?"":" (inactive)");
        label=lv_label_create(content,NULL);
        lv_obj_set_style(label,&exo_row_text);lv_label_set_recolor(label,false);
        lv_label_set_text(label,line);lv_obj_set_pos(label,24,260+i*32);
    }
    label=lv_label_create(content,NULL);
    lv_obj_set_width(label,960);lv_obj_set_pos(label,24,408);
    exo_status_set(label,im_ipv4_ready(d)?EXO_STATUS_NEUTRAL:EXO_STATUS_WARNING,
        im_ipv4_ready(d)?"IPv4 draft valid. Not applied.":"IPv4 draft incomplete or invalid.");
    lv_page_set_scrl_height(content,500);
    return LV_RES_OK;
}
static lv_res_t _exo_ipmi_settings(lv_obj_t *btn)
{
    (void)btn;
    lv_obj_t *win=exo_create_detail_window("IPMI Settings / Local Draft",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    exo_ui_page(content,"Management configuration","RAM draft only. Browser service disabled. Save explicitly in Settings storage.");
    exo_ui_row(content,0,0,"Hostname",EXO_HELP_CONFIG "Edit proposed LAN hostname.",_exo_ipmi_hostname);
    exo_ui_row(content,0,1,"Administrator username",EXO_HELP_CONFIG "Edit public account name; no account created.",_exo_ipmi_username);
    exo_ui_row(content,0,2,"HTTPS port",EXO_HELP_CONFIG "Edit proposed browser port.",_exo_ipmi_port);
    exo_ui_row(content,0,3,"Toggle mDNS draft",
        EXO_HELP_CONFIG "Toggle proposed .local discovery.",_exo_ipmi_mdns);
    exo_ui_row(content,0,4,"IP configuration",EXO_HELP_MENU "DHCP / static IPv4 draft.",_exo_ipmi_ipv4);
    lv_obj_t *auth=exo_ui_row(content,0,5,"Password / TLS",EXO_HELP_UNAVAILABLE "Protected input and credential backend pending.",NULL);
    lv_obj_set_click(auth,false);lv_btn_set_state(auth,LV_BTN_STATE_INA);
    exo_ui_row(content,0,6,"Settings storage",EXO_HELP_MENU "Save / load public configuration.",_exo_ipmi_storage);
    exo_ui_row(content,0,7,"View current draft",EXO_HELP_READ "Review all public settings.",_exo_ipmi_summary);
    lv_page_set_scrl_height(content,592);exo_detail_enable_scroll(win);
    return LV_RES_OK;
}

/* Read-only snapshot, never initiates a scan or associates with an AP.
 * Reopening takes a new snapshot; the detail window owns all labels. */
static lv_res_t _exo_wlan_networks(lv_obj_t *btn)
{
    (void)btn;
    const struct nw_cache *cache=nw_runtime_cache();
    enum nw_view_state state=nw_view_state(cache,get_tmr_ms());
    unsigned count=state==NW_VIEW_AVAILABLE?cache->count:0;
    lv_obj_t *win=exo_create_detail_window("Wireless Networks",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    lv_page_set_scrl_layout(content,LV_LAYOUT_OFF);
    lv_page_set_scrl_fit(content,false,false);
    lv_page_set_scrl_height(content,MAX(540,108+count*74));
    lv_obj_t *status=lv_label_create(content,NULL);
    lv_label_set_long_mode(status,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(status,960);
    lv_obj_set_pos(status,24,12);
#ifdef EXO_WLAN_CANDIDATE
    exo_status_set(status,EXO_STATUS_UNAVAILABLE,
        "WPA2 client linked (offline candidate). Radio unavailable.");
#else
    exo_status_set(status,EXO_STATUS_UNAVAILABLE,nw_platform_status());
#endif
    lv_obj_t *hint=lv_label_create(content,NULL);
    lv_obj_set_style(hint,&hint_small_style_white);
    lv_label_set_long_mode(hint,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(hint,960);
    lv_obj_set_pos(hint,24,44);
    const char *message=state==NW_VIEW_AVAILABLE?"Cached snapshot at opening. Reopen to refresh.":
        state==NW_VIEW_EMPTY?"Last completed snapshot contained no networks.":
        state==NW_VIEW_EXPIRED?"Cached snapshot expired. No current scan results.":
        state==NW_VIEW_INVALID?"Invalid cache. Results hidden.":"No completed scan available.";
    lv_label_set_text(hint,message);
    for(unsigned i=0;i<count;i++){
        const struct nw_ap *ap=&cache->ap[i];
        char name[NW_SSID_DISPLAY_SIZE],detail[112];
        if(!nw_display_ssid(ap,name))continue;
        unsigned y=88+i*74;
        lv_obj_t *label=lv_label_create(content,NULL);
        lv_obj_set_style(label,&exo_row_text);
        lv_label_set_recolor(label,false);
        lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
        lv_obj_set_width(label,950);
        lv_label_set_text(label,name);
        lv_obj_set_pos(label,24,y);
        s_printf(detail,"%02X:%02X:%02X:%02X:%02X:%02X  |  %d MHz  |  %d%%  |  %s",
            ap->bssid[0],ap->bssid[1],ap->bssid[2],ap->bssid[3],ap->bssid[4],ap->bssid[5],
            ap->mhz,ap->signal,nw_display_security(ap->security));
        lv_obj_t *meta=lv_label_create(content,NULL);
        lv_obj_set_style(meta,&hint_small_style_white);
        lv_label_set_recolor(meta,false);
        lv_label_set_long_mode(meta,LV_LABEL_LONG_DOT);
        lv_obj_set_width(meta,950);
        lv_label_set_text(meta,detail);
        lv_obj_set_pos(meta,24,y+28);
        _exo_divider(content,24,y+60,950);
    }
    if(count>6)exo_detail_enable_scroll(win);
    return LV_RES_OK;
}

static lv_res_t _exo_wlan_saved(lv_obj_t *btn)
{
    (void)btn;
    struct wp_list profiles={0};
    bool mounted_here=!sd_get_card_mounted();
    enum wp_io state=WP_ERROR;
    if(!mounted_here||sd_mount()==0){
        state=wp_read(&profiles);
        if(mounted_here)sd_unmount();
    }
    lv_obj_t *win=exo_create_detail_window("Saved Wireless Networks",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    lv_page_set_scrl_layout(content,LV_LAYOUT_OFF);
    lv_page_set_scrl_fit(content,false,false);
    lv_page_set_scrl_height(content,MAX(540,112+profiles.count*74));
    lv_obj_t *status=lv_label_create(content,NULL);
    lv_label_set_long_mode(status,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(status,950);lv_obj_set_pos(status,24,12);
    exo_status_set(status,EXO_STATUS_UNAVAILABLE,
        "Read-only metadata. Credential storage and WLAN driver unavailable.");
    lv_obj_t *hint=lv_label_create(content,NULL);
    lv_obj_set_style(hint,&hint_small_style_white);
    lv_label_set_long_mode(hint,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(hint,950);lv_obj_set_pos(hint,24,44);
    lv_label_set_text(hint,state==WP_OK?(profiles.count?"Imported profiles; not verified.":"No saved profiles."):
        state==WP_MISSING?"No exoboot/wlan-profiles.cfg found.":
        state==WP_INVALID?"Invalid profile file; entries hidden.":"Profile storage unavailable.");
    for(unsigned i=0;state==WP_OK&&i<profiles.count;i++){
        const struct wp_profile *p=&profiles.item[i];
        struct nw_ap ap={.ssid_len=p->len};
        memcpy(ap.ssid,p->ssid,32);
        char name[NW_SSID_DISPLAY_SIZE],meta[120];
        if(!nw_display_ssid(&ap,name))continue;
        unsigned y=88+i*74;
        lv_obj_t *label=lv_label_create(content,NULL);
        lv_obj_set_style(label,&exo_row_text);
        lv_label_set_recolor(label,false);
        lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
        lv_obj_set_width(label,950);lv_obj_set_pos(label,24,y);
        lv_label_set_text(label,name);
        s_printf(meta,"%s | Priority %d | Auto: %s (inactive)",
            nw_display_security(p->security),p->priority,p->automatic?"requested":"off");
        lv_obj_t *detail=lv_label_create(content,NULL);
        lv_obj_set_style(detail,&hint_small_style_white);
        lv_label_set_recolor(detail,false);
        lv_label_set_long_mode(detail,LV_LABEL_LONG_DOT);
        lv_obj_set_width(detail,950);lv_obj_set_pos(detail,24,y+28);
        lv_label_set_text(detail,meta);
        _exo_divider(content,24,y+60,950);
    }
    if(profiles.count>6)exo_detail_enable_scroll(win);
    return LV_RES_OK;
}

static void _exo_wlan_draft_update(void)
{
    if(!wlan_draft_win||!wlan_draft.active||!wlan_draft_status)return;
    enum wd_state state=wd_state(&wlan_draft);
    struct wp_list *list=&wlan_draft.list;
    char text[160];
    if(state==WD_INVALID){
        lv_label_set_text(wlan_draft_title,"Invalid draft");
        s_printf(text,"Reset draft to restore original snapshot");
    }else if(list->count){
        const struct wp_profile *p=&list->item[wlan_draft.selected];
        struct nw_ap ap={.ssid_len=p->len};memcpy(ap.ssid,p->ssid,32);
        char name[NW_SSID_DISPLAY_SIZE];
        if(nw_display_ssid(&ap,name))lv_label_set_text(wlan_draft_title,name);
        s_printf(text,"%d / %d | %s | Priority %d | Auto: %s (inactive)",
            wlan_draft.selected+1,list->count,nw_display_security(p->security),
            p->priority,p->automatic?"requested":"off");
    }else{
        lv_label_set_text(wlan_draft_title,"No profiles in draft");
        s_printf(text,"0 profiles");
    }
    lv_label_set_text(wlan_draft_meta,text);
    exo_status_set(wlan_draft_status,
        state==WD_CLEAN?EXO_STATUS_NEUTRAL:EXO_STATUS_WARNING,
        state==WD_INVALID?"Invalid draft. Reset to restore the original snapshot.":
        state==WD_CONFIRM_REMOVE?"Press Remove again to remove metadata from draft only.":
        state==WD_DIRTY?"Unsaved changes in RAM. Reset or close to discard.":
        "No changes to the original profile snapshot.");
    for(unsigned i=0;i<WD_ACTIONS;i++){
        bool enabled=i==WD_RESET||(state!=WD_INVALID&&list->count!=0);
        lv_obj_set_click(wlan_draft_buttons[i],enabled);
        lv_btn_set_state(wlan_draft_buttons[i],enabled?LV_BTN_STATE_REL:LV_BTN_STATE_INA);
    }
}
static lv_res_t _exo_wlan_draft_action(lv_obj_t *btn)
{
    if(!wlan_draft_win||_exo_detail_window_target()!=wlan_draft_win)return LV_RES_OK;
    for(unsigned i=0;i<WD_ACTIONS;i++)if(btn==wlan_draft_buttons[i]){
        if(i==WD_RESET||wd_state(&wlan_draft)!=WD_INVALID)
            wd_step(&wlan_draft,(enum wd_action)i);
        _exo_wlan_draft_update();break;
    }
    return LV_RES_OK;
}
static void _exo_wlan_add_update(void)
{
    if(!wlan_add_win)return;
    char name[33]={0};
    memcpy(name,wlan_add_entry.bytes,wlan_add_entry.length);
    lv_label_set_text(wlan_add_name,name[0]?name:"(empty SSID)");
    for(unsigned i=0;i<WK_KEYS;i++){
        char c=wk_key(wlan_add_entry.page,i),text[2]={c,0};
        lv_obj_t *key=wlan_add_keys[i];
        lv_label_set_text(lv_obj_get_child(key,NULL),c==' '?"Space":text);
        lv_obj_align(lv_obj_get_child(key,NULL),NULL,LV_ALIGN_CENTER,0,0);
        bool allowed=c&&wlan_add_entry.length<32;
        lv_obj_set_click(key,allowed);
        lv_btn_set_state(key,allowed?LV_BTN_STATE_REL:LV_BTN_STATE_INA);
    }
    bool ready=wlan_add_entry.length!=0;
    lv_obj_set_click(wlan_add_submit,ready);
    lv_btn_set_state(wlan_add_submit,ready?LV_BTN_STATE_REL:LV_BTN_STATE_INA);
}
static lv_res_t _exo_wlan_add_key(lv_obj_t *btn)
{
    if(!wlan_add_win||_exo_detail_window_target()!=wlan_add_win)return LV_RES_OK;
    for(unsigned i=0;i<WK_KEYS;i++)if(btn==wlan_add_keys[i]){
        wd_ssid_key(&wlan_add_entry,i);break;
    }
    for(unsigned i=0;i<5;i++)if(btn==wlan_add_controls[i]){
        if(i<3)wlan_add_entry.page=i;
        else if(i==3)wd_ssid_back(&wlan_add_entry);
        else {wlan_add_entry.length=0;memset(wlan_add_entry.bytes,0,32);}
        break;
    }
    _exo_wlan_add_update();
    exo_status_set(wlan_add_status,EXO_STATUS_NEUTRAL,"Public SSID only. Not saved.");
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_add_commit(lv_obj_t *btn)
{
    if(btn!=wlan_add_submit||!wlan_add_win||!wlan_draft_win||
        _exo_detail_window_target()!=wlan_add_win)return LV_RES_OK;
    enum wd_add_result result=wd_add_open(&wlan_draft,&wlan_add_entry);
    if(result==WDA_OK){
        _exo_wlan_draft_update();
        wlan_add_entry=(struct wd_ssid_entry){0};
        _exo_wlan_add_update();
    }
    exo_status_set(wlan_add_status,result==WDA_OK?EXO_STATUS_NEUTRAL:EXO_STATUS_WARNING,
        result==WDA_OK?"Added to RAM draft. Back to review.":
        result==WDA_FULL?"Profile limit reached (16).":
        result==WDA_DUPLICATE?"Open profile already exists.":
        "Invalid SSID or draft. Confirm or reset edits first.");
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_pick_select(lv_obj_t *btn)
{
    if(!wlan_pick_win||!wlan_draft_win||_exo_detail_window_target()!=wlan_pick_win)
        return LV_RES_OK;
    for(unsigned i=0;i<wlan_pick_snapshot.count;i++)if(btn==wlan_pick_buttons[i]){
        enum ws_result result=ws_add(&wlan_draft,&wlan_pick_snapshot,
            nw_runtime_cache(),get_tmr_ms(),i);
        if(result==WS_ADDED)_exo_wlan_draft_update();
        exo_status_set(wlan_pick_status,result==WS_ADDED?EXO_STATUS_NEUTRAL:EXO_STATUS_WARNING,
            result==WS_ADDED?"Added to RAM draft.":
            result==WS_STALE?"Snapshot changed or expired. Reopen this page.":
            result==WS_DUPLICATE?"Open profile already exists.":
            result==WS_FULL?"Profile limit reached.":
            result==WS_UNSUPPORTED?"Unsupported security or hidden SSID.":
            "Invalid draft or selection.");
        if(result==WS_STALE)for(unsigned j=0;j<wlan_pick_snapshot.count;j++){
            lv_obj_set_click(wlan_pick_buttons[j],false);
            lv_btn_set_state(wlan_pick_buttons[j],LV_BTN_STATE_INA);
        }
        break;
    }
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_pick(lv_obj_t *btn)
{
    (void)btn;
    if(!wlan_add_win||!wlan_draft_win||wlan_pick_win||
       _exo_detail_window_target()!=wlan_add_win||exo_detail_count>=EXO_DETAIL_LIMIT)
        return LV_RES_OK;
    const struct nw_cache *cache=nw_runtime_cache();
    enum nw_view_state state=nw_view_state(cache,get_tmr_ms());
    memset(&wlan_pick_snapshot,0,sizeof wlan_pick_snapshot);
    if(state==NW_VIEW_AVAILABLE)wlan_pick_snapshot=*cache;
    wlan_pick_win=exo_create_detail_window("Wireless / Select Cached Network",NULL);
    lv_obj_t *content=lv_win_get_content(wlan_pick_win);
    exo_ui_page(content,"Cached networks","Open metadata only. No scan or connection initiated.");
    wlan_pick_status=lv_label_create(content,NULL);
    lv_label_set_long_mode(wlan_pick_status,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(wlan_pick_status,950);lv_obj_set_pos(wlan_pick_status,24,88);
    exo_status_set(wlan_pick_status,EXO_STATUS_NEUTRAL,state==NW_VIEW_AVAILABLE?
        "Select an advertised open network. Security is not verified.":
        state==NW_VIEW_EXPIRED?"Snapshot expired.":state==NW_VIEW_EMPTY?
        "No networks in snapshot.":"No valid scan available.");
    for(unsigned i=0;i<wlan_pick_snapshot.count;i++){
        const struct nw_ap *ap=&wlan_pick_snapshot.ap[i];
        unsigned y=142+i*76;
        char name[NW_SSID_DISPLAY_SIZE],detail[96];
        if(!nw_display_ssid(ap,name))memcpy(name,"Invalid SSID",13);
        lv_obj_t *label=lv_label_create(content,NULL);
        lv_label_set_recolor(label,false);lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
        lv_obj_set_width(label,710);lv_obj_set_pos(label,24,y);lv_label_set_text(label,name);
        s_printf(detail,"%02X:%02X:%02X:%02X:%02X:%02X | %d MHz | %s",
            ap->bssid[0],ap->bssid[1],ap->bssid[2],ap->bssid[3],ap->bssid[4],ap->bssid[5],
            ap->mhz,nw_display_security(ap->security));
        label=lv_label_create(content,NULL);
        lv_label_set_recolor(label,false);lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
        lv_obj_set_width(label,710);lv_obj_set_pos(label,24,y+28);lv_label_set_text(label,detail);
        bool enabled=ws_open_ap(ap);
        wlan_pick_buttons[i]=_exo_wlan_key_button(content,750,y,224,
            enabled?"Add to draft":"Unavailable",enabled?_exo_wlan_pick_select:NULL);
        lv_obj_set_click(wlan_pick_buttons[i],enabled);
        lv_btn_set_state(wlan_pick_buttons[i],enabled?LV_BTN_STATE_REL:LV_BTN_STATE_INA);
    }
    lv_page_set_scrl_height(content,MAX(540,142+wlan_pick_snapshot.count*76));
    if(wlan_pick_snapshot.count>5)exo_detail_enable_scroll(wlan_pick_win);
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_add(lv_obj_t *btn)
{
    (void)btn;
    enum wd_state state=wd_state(&wlan_draft);
    if(!wlan_draft_win||wlan_add_win||_exo_detail_window_target()!=wlan_draft_win||
       exo_detail_count>=EXO_DETAIL_LIMIT||
       (state!=WD_CLEAN&&state!=WD_DIRTY))return LV_RES_OK;
    wlan_add_entry=(struct wd_ssid_entry){0};
    wlan_add_win=exo_create_detail_window("Wireless / Add Open Profile",NULL);
    lv_obj_t *content=lv_win_get_content(wlan_add_win);
    lv_page_set_scrl_layout(content,LV_LAYOUT_OFF);
    lv_page_set_scrl_fit(content,false,false);
    lv_page_set_scrl_height(content,500);
    lv_obj_t *hint=lv_label_create(content,NULL);
    lv_obj_set_width(hint,950);lv_obj_set_pos(hint,24,12);
    lv_label_set_long_mode(hint,LV_LABEL_LONG_BREAK);
    lv_label_set_text(hint,"Open network metadata only. Enter SSID, not a password. No association.");
    wlan_add_name=lv_label_create(content,NULL);
    lv_label_set_recolor(wlan_add_name,false);
    lv_label_set_long_mode(wlan_add_name,LV_LABEL_LONG_DOT);
    lv_obj_set_width(wlan_add_name,680);lv_obj_set_pos(wlan_add_name,24,60);
    _exo_wlan_key_button(content,720,48,254,"From scan cache",_exo_wlan_pick);
    for(unsigned i=0;i<WK_KEYS;i++)
        wlan_add_keys[i]=_exo_wlan_key_button(content,24+(i%10)*96,104+(i/10)*58,90,"",_exo_wlan_add_key);
    static const char *const controls[]={"abc","ABC","Symbols","Backspace","Clear"};
    for(unsigned i=0;i<5;i++)
        wlan_add_controls[i]=_exo_wlan_key_button(content,24+i*192,352,184,controls[i],_exo_wlan_add_key);
    wlan_add_submit=_exo_wlan_key_button(content,24,414,240,"Add to draft",_exo_wlan_add_commit);
    wlan_add_status=lv_label_create(content,NULL);
    lv_label_set_long_mode(wlan_add_status,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(wlan_add_status,680);lv_obj_set_pos(wlan_add_status,280,420);
    exo_status_set(wlan_add_status,EXO_STATUS_NEUTRAL,"Public SSID only. Not saved.");
    _exo_wlan_add_update();
    return LV_RES_OK;
}
static lv_res_t _exo_wlan_review(lv_obj_t *btn)
{
    (void)btn;
    if(!wlan_draft_win||_exo_detail_window_target()!=wlan_draft_win||
       exo_detail_count>=EXO_DETAIL_LIMIT)return LV_RES_OK;
    struct wd_diff diff;
    if(!wd_review(&wlan_draft,&diff))return LV_RES_OK;
    lv_obj_t *win=exo_create_detail_window("Wireless / Review Changes",NULL);
    lv_obj_t *content=lv_win_get_content(win);
    exo_ui_page(content,"Pending profile changes","RAM comparison only. No SD writes or credential changes.");
    char summary[112];
    s_printf(summary,"Added: %d | Removed: %d | Modified: %d",
        diff.added,diff.removed,diff.modified);
    lv_obj_t *label=lv_label_create(content,NULL);
    lv_obj_set_width(label,950);lv_obj_set_pos(label,24,88);
    lv_label_set_text(label,summary);
    for(unsigned i=0;i<diff.count;i++){
        const struct wd_delta *c=&diff.item[i];
        const struct wp_profile *old=c->before<0?NULL:&wlan_draft.original.item[c->before];
        const struct wp_profile *next=c->after<0?NULL:&wlan_draft.list.item[c->after];
        const struct wp_profile *p=next?next:old;
        struct nw_ap ap={.ssid_len=p->len};memcpy(ap.ssid,p->ssid,32);
        char name[NW_SSID_DISPLAY_SIZE],detail[192];
        if(!nw_display_ssid(&ap,name))continue;
        unsigned y=126+i*90;
        label=lv_label_create(content,NULL);
        lv_label_set_recolor(label,false);lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);
        lv_obj_set_width(label,950);lv_obj_set_pos(label,24,y);lv_label_set_text(label,name);
        if(old&&next)
            s_printf(detail,"Modified | Priority %d -> %d | Auto %s -> %s%s%s%s",
                old->priority,next->priority,old->automatic?"on":"off",next->automatic?"on":"off",
                c->flags&WDC_NETWORK?" | Network changed":"",
                c->flags&WDC_REFERENCE?" | Reference changed":"",
                c->flags&WDC_ORDER?" | Order changed":"");
        else s_printf(detail,"%s | Priority %d | Auto %s",
            next?"Added":"Removed metadata",p->priority,p->automatic?"on":"off");
        label=lv_label_create(content,NULL);
        lv_label_set_recolor(label,false);lv_label_set_long_mode(label,LV_LABEL_LONG_BREAK);
        lv_obj_set_width(label,950);lv_obj_set_pos(label,24,y+28);
        lv_label_set_text(label,detail);
        _exo_divider(content,24,y+80,950);
    }
    lv_page_set_scrl_height(content,MAX(540,126+diff.count*90));
    if(diff.count>4)exo_detail_enable_scroll(win);
    return LV_RES_OK;
}

static lv_res_t _exo_wlan_edit(lv_obj_t *btn)
{
    (void)btn;
    if(wlan_draft_win||exo_detail_count>=EXO_DETAIL_LIMIT)return LV_RES_OK;
    struct wp_list list={0};enum wp_source source=WP_ABSENT;
    bool mounted_here=!sd_get_card_mounted();
    enum wp_io state=WP_ERROR;
    if(!mounted_here||sd_mount()==0){
        state=wp_committed(&list,&source);
        if(mounted_here)sd_unmount();
    }
    wlan_draft_win=exo_create_detail_window("Wireless Profile Draft",NULL);
    lv_obj_t *content=lv_win_get_content(wlan_draft_win);
    exo_ui_page(content,"Edit saved network policies",source==WP_RECOVERED?
        "Backup snapshot. RAM only; no connection or credential changes.":
        source==WP_PRIMARY?"Saved profile snapshot. RAM only; no connection changes.":
        "No committed profiles loaded. RAM only; no connection changes.");
    if(state!=WP_OK&&state!=WP_MISSING){
        lv_obj_t *status=lv_label_create(content,NULL);
        lv_label_set_long_mode(status,LV_LABEL_LONG_BREAK);
        lv_obj_set_width(status,950);lv_obj_set_pos(status,24,96);
        exo_status_set(status,EXO_STATUS_WARNING,state==WP_INVALID?
            "Profile record invalid. No changes made; editing disabled.":
            "SD or profile read error. No changes made; editing disabled.");
        return LV_RES_OK;
    }
    if(!wd_begin(&wlan_draft,&list))return LV_RES_OK;
    wlan_draft_title=lv_label_create(content,NULL);
    lv_obj_set_style(wlan_draft_title,&exo_row_text);
    lv_label_set_recolor(wlan_draft_title,false);
    lv_label_set_long_mode(wlan_draft_title,LV_LABEL_LONG_DOT);
    lv_obj_set_width(wlan_draft_title,950);lv_obj_set_pos(wlan_draft_title,24,90);
    wlan_draft_meta=lv_label_create(content,NULL);
    lv_label_set_recolor(wlan_draft_meta,false);
    lv_label_set_long_mode(wlan_draft_meta,LV_LABEL_LONG_DOT);
    lv_obj_set_width(wlan_draft_meta,950);lv_obj_set_pos(wlan_draft_meta,24,124);
    const char *names[WD_ACTIONS]={"Previous","Next","Priority -1","Priority +1","Toggle auto","Remove","Reset draft"};
    for(unsigned i=0;i<WD_ACTIONS;i++)
        wlan_draft_buttons[i]=_exo_wlan_key_button(content,24+(i%3)*318,170+(i/3)*62,306,names[i],_exo_wlan_draft_action);
    wlan_draft_status=lv_label_create(content,NULL);
    lv_label_set_long_mode(wlan_draft_status,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(wlan_draft_status,950);lv_obj_set_pos(wlan_draft_status,24,376);
    _exo_wlan_key_button(content,342,294,306,"Review changes",_exo_wlan_review);
    _exo_wlan_key_button(content,660,294,306,"Add open profile",_exo_wlan_add);
    lv_obj_t *save=_exo_wlan_key_button(content,24,436,306,"Save to SD (unavailable)",NULL);
    lv_obj_set_click(save,false);lv_btn_set_state(save,LV_BTN_STATE_INA);
    lv_obj_t *gate=lv_label_create(content,NULL);
    lv_obj_set_style(gate,&hint_small_style_white);
    lv_label_set_long_mode(gate,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(gate,620);lv_obj_set_pos(gate,350,436);
    lv_label_set_text(gate,"SD writes unavailable: storage hardware qualification pending.");
    _exo_wlan_draft_update();return LV_RES_OK;
}

static void _create_tab_usb(lv_obj_t *parent)
{
	exo_ui_page(parent, "Connectivity",
	            "USB services and wireless network status.");
	exo_ui_row(parent, 0, 0, "SD Mass Storage (read-only)",
	           EXO_HELP_READ "Host can read SD, not write.", action_ums_sd_read_only);
	exo_ui_row(parent, 0, 1, "USB Tools",
	           EXO_HELP_MENU "Choose device and access mode.", exo_open_usb_tools);
	exo_ui_row(parent, 0, 2, "SD Mass Storage (read/write)",
	           EXO_HELP_WRITE "Host can change SD. Eject first.", action_ums_sd);
	lv_obj_t *runtime = exo_ui_row(parent, 0, 3, "Persistent USB Runtime",
	           EXO_HELP_UNAVAILABLE "No OS handoff support.", NULL);
	lv_obj_set_click(runtime, false);
	lv_btn_set_state(runtime, LV_BTN_STATE_INA);
	exo_ui_row(parent, 0, 4, "Wireless Networks", EXO_HELP_MENU "View cached scan results; driver unavailable.", _exo_wlan_networks);
    exo_ui_row(parent, 0, 5, "Wi-Fi Keyboard Preview",
               EXO_HELP_MENU "Test masked text input; no credentials retained.", _exo_wlan_keyboard);
    exo_ui_row(parent,0,6,"Saved Wireless Networks",
        EXO_HELP_READ "View public profiles; connection unavailable.",_exo_wlan_saved);
    exo_ui_row(parent,0,7,"Edit Wireless Profiles",
        EXO_HELP_MENU "Temporary policy draft; no SD save.",_exo_wlan_edit);
    lv_page_set_scrl_height(parent,592);
}


static void _create_tab_home(lv_theme_t *th, lv_obj_t *parent)
{
	(void)th;
	exo_ui_page(parent, "EXOBOOT  |  Firmware Boot Menu",
	            "Select a boot source or configure the platform");

	exo_ui_row(parent, 0, 0, "Boot Manager", EXO_HELP_BOOT "Start a configured boot entry.", _uefi_boot_manager);
	exo_ui_row(parent, 0, 1, "Additional Boot Entries", EXO_HELP_BOOT "Boot an entry from extra INI files.", _uefi_more_entries);
	exo_ui_row(parent, 0, 2, "Boot Payload From SD", EXO_HELP_EXTERNAL "Run native payload, not generic EFI.", _create_mbox_payloads);
	exo_ui_row(parent, 0, 3, "Setup Utility", EXO_HELP_MENU "Edit boot and platform settings.", _uefi_setup);
}

static int _exo_run_r227(lv_obj_t *label,u32 *snapshot)
{
    static u8 image[0x200000] __attribute__((aligned(4096)));
    static const u8 expected_sha[32] = {
        0x51,0xf2,0x9d,0xd5,0x79,0x31,0x81,0xd8,0xad,0xce,0xdb,0x88,0xb0,0x49,0x88,0xec,
        0x46,0x16,0xd7,0x24,0xf4,0x3c,0x00,0xc3,0xb0,0xb2,0x2e,0x78,0xdc,0x03,0x43,0x22
    };
    bool mounted_here = !sd_get_card_mounted();
    if (mounted_here && sd_mount()) {
        if (label) lv_label_set_static_text(label, "SD mount failed. No CPU launch.");
        return -1;
    }
    FIL f;
    UINT got = 0;
    FRESULT open_res = f_open(&f, "skrillex/ccplex-real-cpu.bin", FA_READ | FA_OPEN_EXISTING);
    FRESULT read_res = FR_OK, close_res = FR_OK;
    u32 file_len = 0;
    if (open_res == FR_OK) {
        file_len = f_size(&f);
        if (file_len == sizeof image)
            read_res = f_read(&f, image, sizeof image, &got);
        close_res = f_close(&f);
    }
    u32 runtime_got = got;
    bool valid = open_res == FR_OK && file_len == sizeof image &&
        read_res == FR_OK && runtime_got == sizeof image && close_res == FR_OK;
    static u8 guest[160256] __attribute__((aligned(16)));
    static const u8 guest_sha[32] = {
        0x08,0xa9,0x0d,0xd9,0x95,0x3a,0xdf,0x1e,0x8d,0xa6,0x2c,0x8c,0x71,0x50,0x5e,0x35,
        0xbb,0xa1,0xe1,0xf1,0x07,0xbf,0x5c,0x3f,0xd0,0xfe,0xf1,0x15,0x05,0x5d,0x00,0x35
    };
    bool guest_valid = false;
    memset(guest, 0, sizeof guest);
    if (f_open(&f, "skrillex/BOOTX64.EFI", FA_READ | FA_OPEN_EXISTING) == FR_OK) {
        guest_valid = f_size(&f) == sizeof guest && f_read(&f, guest, sizeof guest, &got) == FR_OK && got == sizeof guest;
        if (f_close(&f) != FR_OK) guest_valid = false;
    }
    if (mounted_here) sd_unmount();
    u8 sha[32] __attribute__((aligned(16)));
    if (!valid) {
        char detail[192];
        s_printf(detail, "A57 image read FAILED. No CPU launch.\nOPEN=%d READ=%d CLOSE=%d\nSIZE=%d READ_BYTES=%d EXPECT=%d",
            open_res, read_res, close_res, file_len, runtime_got, (u32)sizeof image);
        if (label) lv_label_set_text(label, detail);
        return -1;
    }
    int hash_res = se_sha_hash_256_oneshot(sha, image, sizeof image);
    if (hash_res) {
        char detail[96];
        s_printf(detail, "A57 SHA256 engine FAILED: %d. No CPU launch.", hash_res);
        if (label) lv_label_set_text(label, detail);
        return -1;
    }
    if (memcmp(sha, expected_sha, sizeof sha)) {
        static const char digits[] = "0123456789abcdef";
        char hex[65], detail[192];
        for (u32 i = 0; i < sizeof sha; i++) {
            hex[2*i] = digits[sha[i] >> 4];
            hex[2*i+1] = digits[sha[i] & 15];
        }
        hex[64] = 0;
        s_printf(detail, "A57 SHA256 mismatch. No CPU launch.\nACTUAL=%s", hex);
        if (label) lv_label_set_text(label, detail);
        return -1;
    }
    /* Raw x86 instructions supplied to the A57 runtime after hash verification.
     * Wire format: little-endian 64-bit values, no pointer to BPMP objects. */
    if (!guest_valid || se_sha_hash_256_oneshot(sha, guest, sizeof guest) || memcmp(sha, guest_sha, sizeof sha)) {
        if (label) lv_label_set_static_text(label, "Missing/invalid pinned BOOTX64.EFI. No CPU launch.");
        return -1;
    }
    memcpy(image + 0x150000, guest, sizeof guest);
    *(volatile u32 *)(image + 0x1040) = sizeof guest;
    volatile u32 *m = (volatile u32 *)(image + 0x2000);
    m[0] = 0; m[1] = 0;
    *(volatile u32 *)(image + 0x1084) = 6;
    m[64] = 0;
    bpmp_mmu_maintenance(BPMP_MMU_MAINT_CLN_INV_WAY, false);
    ccplex_boot_cpu0((u32)image, false);
    msleep(3000);
    ccplex_powergate_cpu0();
    bpmp_mmu_maintenance(BPMP_MMU_MAINT_INVALID_WAY, false);
    volatile u32 *r = (volatile u32 *)(image + 0x1000);
    if (snapshot) for (u32 i=0;i<87;i++) snapshot[i]=r[i];
    u32 done = r[0], status = r[4], pc = r[8], pchi = r[9];
    u32 count = r[10];
    bool pass = done == 0x534B523B && status == 4 && pc == 0x4d0282 && !pchi &&
        r[17] == 10 && r[18] == 12 && !r[19] && r[30] == 1 &&
        count == 384 && r[11] == 55040 && r[31] == 75 && r[32] == 230 &&
        r[39] == 15 && r[40] == 13 && r[49] == 78 && r[50] == 7 &&
        r[57] == 28 && r[69] == 16 && r[64] == 0x08628b44 &&
        r[72] == 3 && r[73] == 3 && r[74] == 0x80000000 &&
        r[75] == 6 && r[76] == 0 && r[78] == 7 &&
        r[79] == 0x69726b53 && r[80] == 0x21555043 && r[81] == 0x78656c6c &&
        r[82] == 3 && r[83] == 1 && r[84] == 1000000 && !r[85] && r[86] == 1;
    char line[720];
    s_printf(line, "%s\nOriginal systemd-boot 262.2 (not booted)\nMAILBOX=%08X STOP=%08X PC=%08X\nDISPATCHES=%d GENERATED=%d HITS=%d JIT=%d\nCALLS=%d RETS=%d EFI_CALLS=%d\nCPUID=%d RDTSC=%d STALL=%d DIV=%d\nVIRTUAL_TICKS=%08X%08X\nVENDOR=%08X %08X %08X\nSECTIONS=%d RELOCS=%d RSP=%08X\nBYTES=%08X %08X\nSTAGE=%d EL=%d EXC=%08X\nESR=%08X%08X ELR_REL=%08X%08X\nExpected stop: missing ConOut Mode",
        pass ? "SKRILLEX A57 CPU TRACE PASS / STOP" : "SKRILLEX A57 CPU TRACE DIFFERENT",
        done, status, pc, count, r[11], r[31], r[32], r[39], r[40], r[72],
        r[75], r[82], r[83], r[86], r[85], r[84], r[79], r[81], r[80],
        r[50], r[49], r[43], r[64], r[65], r[17], r[18] >> 2, r[19],
        r[21], r[20], r[23], r[22]);
    if (label) lv_label_set_text(label, line);
    return 0;
}
#include "../../../exoboot/remote/usb_command.h"
#ifdef EXO_LD16_SD_TRIAL
#include "../../../exoboot/remote/meapi_admin.h"
static bool exo_ld16_sd_quarantined;
#endif
#ifdef EXO_R228_PROFILE7_LAB
#include "../../../exoboot/remote/r228_profile7.h"
#include "../../../exoboot/remote/meapi_admin.h"
#include <soc/bpmp_p0_observe.h>
#endif
#ifdef EXO_R228_PROFILE14_LAB
#include "../../../exoboot/remote/linux_direct14_assets.h"
#include "../../../exoboot/remote/linux_direct14.h"
#include "../../../exoboot/remote/linux_direct14_lab.h"
#include "../../../exoboot/remote/linux_direct14_transaction.h"
#ifdef EXO_R228_PROFILE14_DIAGNOSTIC
#include "../../../exoboot/remote/linux_direct14_diagnostic.h"
#endif
#include "../../../exoboot/remote/meapi_admin.h"
#include "../../../exoboot/core/sha256_stream.h"
#include "../../../bootloader/skrillex_r228_profile13_platform_ownership.h"
#include <soc/bpmp_p0_observe.h>
#endif
#include <net/meapi_pcie_resource.h>
#include <net/meapi_pcie_phy.h>
#include <net/meapi_pcie_power.h>
#include <net/meapi_pcie_power_bdk.h>
#include <net/meapi_pcie_handoff.h>
extern int exo_usb_command_session(u16 vid,u16 pid,u32 *action,void (*maintenance)(bool),
                                   int (*probe)(u32 *),void (*notify)(const char *));
static lv_obj_t *exo_remote_status;
static bool exo_passive_trial,exo_passive_live,exo_mux_trial;
#include "widgets/status_links.h"
static void _exo_status_update_links(void)
{
	_exo_status_set_text(exo_status_links, exo_link_service_label(
		exo_link_service_state(exo_passive_trial, exo_passive_live, exo_mux_trial)));
}
static u16 exo_passive_vid,exo_passive_pid;
static u32 exo_passive_last;
#ifdef EXO_R228_PROFILE14_LAB
static bool exo_ld14_trial_active;
#endif
#ifdef EXO_R228_PROFILE7_LAB
struct exo_r228_profile7_job {
    u32 state,run_id,verdict,error,elapsed_ms,mailbox_words,timeout_ms;
    u8 runtime_sha[32],loader_sha[32],snapshot_sha[32];
    struct exo_p0_ccplex_report start_power,stop_power;
    u32 mailbox[R228_PROFILE7_MAILBOX_WORDS];
};
/* arm-none-eabi uses the AAPCS compact enum representation here.  The wire
 * record remains six explicitly serialized u32 values per report. */
_Static_assert(sizeof(struct exo_p0_ccplex_report)==16,
    "R228 checked-power target ABI changed; update the bounded job lease");
_Static_assert(offsetof(struct exo_p0_ccplex_report,phase)==0,
    "R228 checked-power phase offset changed");
_Static_assert(offsetof(struct exo_p0_ccplex_report,result)==1,
    "R228 checked-power result offset changed");
_Static_assert(offsetof(struct exo_p0_ccplex_report,repair_wait)==2,
    "R228 checked-power wait offset changed");
_Static_assert(offsetof(struct exo_p0_ccplex_report,failures)==4,
    "R228 checked-power failures offset changed");
_Static_assert(offsetof(struct exo_p0_ccplex_report,mutations)==8,
    "R228 checked-power mutations offset changed");
_Static_assert(offsetof(struct exo_p0_ccplex_report,release_attempted)==12,
    "R228 checked-power release flag offset changed");
_Static_assert(offsetof(struct exo_p0_ccplex_report,stop_attempted)==13,
    "R228 checked-power stop flag offset changed");
_Static_assert(sizeof(struct exo_r228_profile7_job)==1436,
    "R228 lab job layout changed; update the linker lease and wire contract");
_Static_assert(offsetof(struct exo_r228_profile7_job,state)==0,
    "R228 job state offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,run_id)==4,
    "R228 job run id offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,verdict)==8,
    "R228 job verdict offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,error)==12,
    "R228 job error offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,elapsed_ms)==16,
    "R228 job elapsed offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,mailbox_words)==20,
    "R228 job word-count offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,timeout_ms)==24,
    "R228 job timeout offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,runtime_sha)==28,
    "R228 job runtime hash offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,loader_sha)==60,
    "R228 job loader hash offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,snapshot_sha)==92,
    "R228 job snapshot hash offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,start_power)==124,
    "R228 job start report offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,stop_power)==140,
    "R228 job stop report offset changed");
_Static_assert(offsetof(struct exo_r228_profile7_job,mailbox)==156,
    "R228 job mailbox offset changed");
static u8 exo_r228_image[R228_PROFILE7_RUNTIME_SIZE]
    __attribute__((section(".r228_lab_bss.image"),aligned(4096)));
static struct exo_r228_profile7_job exo_r228_job
    __attribute__((section(".r228_lab_bss.job"),aligned(16)));
static bool exo_r228_trial_active;
static bool exo_r228_quarantined;

static void _exo_r228_fail(u32 error)
{
    exo_r228_job.error=error;
    exo_r228_job.verdict=R228_PROFILE7_ERROR;
    /* Commit state last. USB is still quiesced and cannot observe a partial
     * checked-power report; a later quarantine session is status-only. */
    __asm__ volatile("":::"memory");
    exo_r228_job.state=R228_PROFILE7_FAILED;
}

static int _exo_r228_read_file(const char *path,void *destination,u32 size,
    const u8 expected[32],u8 actual[32],u32 read_error,u32 hash_error)
{
    FIL f;UINT got=0;FRESULT fr=f_open(&f,path,FA_READ|FA_OPEN_EXISTING);
    if(fr!=FR_OK){_exo_r228_fail(read_error);return 0;}
    if(f_size(&f)!=size)fr=FR_INVALID_PARAMETER;
    else fr=f_read(&f,destination,size,&got);
    FRESULT close_fr=f_close(&f);
    if(fr!=FR_OK||close_fr!=FR_OK||got!=size){
        _exo_r228_fail(read_error);return 0;
    }
    if(se_sha_hash_256_oneshot(actual,destination,size)||
       memcmp(actual,expected,32)){
        _exo_r228_fail(hash_error);return 0;
    }
    return 1;
}

static bool _exo_r228_can_start(void)
{
    return exo_r228_trial_active&&exo_r228_job.state==R228_PROFILE7_IDLE&&
        !sd_get_card_mounted()&&exo_passive_trial&&exo_mux_trial&&
        !do_auto_reload&&!nyx_options_get_ini_changes_made()&&!exo_interface_dirty();
}

static bool _exo_r228_is_quarantined(void)
{
    return exo_r228_quarantined;
}

static size_t _exo_r228_status(u8 *out,size_t capacity)
{
    if(!out||capacity<R228_PROFILE7_STATUS_BYTES)return 0;
    const u32 fields[]={R228_PROFILE7_VERSION,exo_r228_job.state,
        exo_r228_job.run_id,exo_r228_job.verdict,exo_r228_job.error,
        exo_r228_job.elapsed_ms,exo_r228_job.mailbox_words,
        exo_r228_job.timeout_ms};
    for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++)
        exo_cmd_put(out+4*i,fields[i]);
    memcpy(out+32,exo_r228_job.runtime_sha,32);
    memcpy(out+64,exo_r228_job.loader_sha,32);
    memcpy(out+96,exo_r228_job.snapshot_sha,32);
    const struct exo_p0_ccplex_report *reports[]={
        &exo_r228_job.start_power,&exo_r228_job.stop_power};
    for(unsigned j=0;j<2;j++){
        const struct exo_p0_ccplex_report *r=reports[j];
        u32 fields[]={r->result,r->phase,r->repair_wait,r->failures,
            r->mutations,(u32)r->release_attempted|((u32)r->stop_attempted<<1)};
        for(unsigned i=0;i<sizeof fields/sizeof fields[0];i++)
            exo_cmd_put(out+128+24*j+4*i,fields[i]);
    }
    return R228_PROFILE7_STATUS_BYTES;
}

static size_t _exo_r228_read(u32 run_id,u32 offset,u32 words,u8 *out,size_t capacity)
{
    if(!out||exo_r228_job.state!=R228_PROFILE7_COMPLETE||
       !run_id||run_id!=exo_r228_job.run_id||
       !words||words>R228_PROFILE7_READ_WORDS||
       offset>R228_PROFILE7_MAILBOX_WORDS||
       words>R228_PROFILE7_MAILBOX_WORDS-offset||capacity<4u*words)
        return 0;
    for(u32 i=0;i<words;i++)exo_cmd_put(out+4*i,exo_r228_job.mailbox[offset+i]);
    return 4u*words;
}

static int _exo_r228_cache_maintenance(u32 op,u32 failure)
{
    enum exo_p0_wait_result result=bpmp_p0_cache_maintenance_checked(op,
        R228_PROFILE7_CACHE_BUDGET_US,R228_PROFILE7_CACHE_MAX_READS);
    if(result==EXO_P0_WAIT_READY)return 1;
    /* A cache request may still be pending after either independent bound.
     * Publish status, but admit no further mutation before manual reset. */
    exo_r228_quarantined=true;
    _exo_r228_fail(failure);
    return 0;
}

static void _exo_r228_execute(void)
{
    exo_r228_quarantined=false;
    exo_r228_job.state=R228_PROFILE7_RUNNING;
    exo_r228_job.run_id=1;
    exo_r228_job.verdict=R228_PROFILE7_NO_VERDICT;
    exo_r228_job.error=R228_PROFILE7_ERROR_NONE;
    exo_r228_job.elapsed_ms=0;
    exo_r228_job.mailbox_words=0;
    exo_r228_job.timeout_ms=R228_PROFILE7_TIMEOUT_MS;
    memset(exo_r228_job.runtime_sha,0,sizeof exo_r228_job.runtime_sha);
    memset(exo_r228_job.loader_sha,0,sizeof exo_r228_job.loader_sha);
    memset(exo_r228_job.snapshot_sha,0,sizeof exo_r228_job.snapshot_sha);
    memset(&exo_r228_job.start_power,0,sizeof exo_r228_job.start_power);
    memset(&exo_r228_job.stop_power,0,sizeof exo_r228_job.stop_power);
    memset(exo_r228_job.mailbox,0,sizeof exo_r228_job.mailbox);
    if(!exo_r228_trial_active){_exo_r228_fail(R228_PROFILE7_ERROR_NOT_TRIAL);return;}
    if(!exo_passive_trial||!exo_mux_trial||do_auto_reload||
       nyx_options_get_ini_changes_made()||exo_interface_dirty()){
        _exo_r228_fail(R228_PROFILE7_ERROR_PRECONDITION);return;
    }
    if(exo_usb_gadget_session.owner!=EXO_USB_NONE||
       exo_usb_gadget_session.phase!=EXO_USB_IDLE||
       !usb_device_dma_is_quiesced()){
        _exo_r228_fail(R228_PROFILE7_ERROR_USB_BUSY);return;
    }
    uintptr_t image=(uintptr_t)exo_r228_image;
    if((image&0xfffu)||image>UINT32_MAX||
       image+R228_PROFILE7_RUNTIME_SIZE<image||
       image+R228_PROFILE7_RUNTIME_SIZE>UINT32_C(0x82000000)){
        _exo_r228_fail(R228_PROFILE7_ERROR_ADDRESS);return;
    }
    if(sd_get_card_mounted()||sd_mount()){
        _exo_r228_fail(R228_PROFILE7_ERROR_SD_MOUNT);return;
    }
    int runtime_ok=_exo_r228_read_file("exoboot/usb-skrillex.bin",
        exo_r228_image,R228_PROFILE7_RUNTIME_SIZE,r228_profile7_runtime_sha256,
        exo_r228_job.runtime_sha,R228_PROFILE7_ERROR_RUNTIME_READ,
        R228_PROFILE7_ERROR_RUNTIME_HASH);
    int loader_ok=runtime_ok&&_exo_r228_read_file("skrillex/BOOTX64.EFI",
        exo_r228_image+R228_PROFILE7_LOADER_OFFSET,R228_PROFILE7_LOADER_SIZE,
        r228_profile7_loader_sha256,exo_r228_job.loader_sha,
        R228_PROFILE7_ERROR_LOADER_READ,R228_PROFILE7_ERROR_LOADER_HASH);
    sd_unmount();
    if(!loader_ok)return;
    *(volatile u32 *)(exo_r228_image+0x1040)=R228_PROFILE7_LOADER_SIZE;
    *(volatile u32 *)(exo_r228_image+0x1084)=7;
    volatile u32 *machine=(volatile u32 *)(exo_r228_image+0x2000);
    machine[0]=machine[1]=0;machine[64]=0;
    if(!_exo_r228_cache_maintenance(BPMP_MMU_MAINT_CLN_INV_WAY,
        R228_PROFILE7_ERROR_CACHE_CLEAN))return;
    u32 started=get_tmr_ms();
    enum exo_p0_ccplex_result power=ccplex_boot_cpu0_checked(
        (u32)image,&exo_r228_job.start_power);
    if(power!=EXO_P0_CCPLEX_OK){
        exo_r228_job.elapsed_ms=(u32)(get_tmr_ms()-started);
        exo_r228_quarantined=power==EXO_P0_CCPLEX_UNCERTAIN||
            exo_r228_job.start_power.phase==EXO_P0_CCPLEX_QUARANTINED;
        if(!exo_r228_quarantined&&exo_r228_job.start_power.stop_attempted&&
           !_exo_r228_cache_maintenance(BPMP_MMU_MAINT_INVALID_WAY,
               R228_PROFILE7_ERROR_CACHE_INVALID))return;
        _exo_r228_fail(R228_PROFILE7_ERROR_POWER_START);return;
    }
    msleep(R228_PROFILE7_TIMEOUT_MS);
    power=ccplex_powergate_cpu0_checked(&exo_r228_job.stop_power);
    exo_r228_job.elapsed_ms=(u32)(get_tmr_ms()-started);
    if(power!=EXO_P0_CCPLEX_OK){
        exo_r228_quarantined=true;
        _exo_r228_fail(R228_PROFILE7_ERROR_POWER_STOP);return;
    }
    if(!_exo_r228_cache_maintenance(BPMP_MMU_MAINT_INVALID_WAY,
        R228_PROFILE7_ERROR_CACHE_INVALID))return;
    volatile u32 *mailbox=(volatile u32 *)(exo_r228_image+0x1000);
    for(unsigned i=0;i<R228_PROFILE7_MAILBOX_WORDS;i++)
        exo_r228_job.mailbox[i]=mailbox[i];
    exo_r228_job.mailbox_words=R228_PROFILE7_MAILBOX_WORDS;
    if(se_sha_hash_256_oneshot(exo_r228_job.snapshot_sha,
        exo_r228_job.mailbox,sizeof exo_r228_job.mailbox)){
        _exo_r228_fail(R228_PROFILE7_ERROR_SNAPSHOT_HASH);return;
    }
    exo_r228_job.verdict=r228_profile7_verify(exo_r228_job.mailbox,
        R228_PROFILE7_MAILBOX_WORDS)?R228_PROFILE7_PASS:R228_PROFILE7_DIFFERENT;
    __asm__ volatile("":::"memory");
    exo_r228_job.state=R228_PROFILE7_COMPLETE;
}
#endif
#ifdef EXO_R228_PROFILE14_LAB
#include "linux_direct14_lab_job.h"
static bool _exo_ld14_assets_can_stage(void)
{
    return exo_ld14_trial_active&&exo_passive_trial&&exo_mux_trial&&
        exo_linux_direct14_job.state==LINUX_DIRECT14_LAB_IDLE&&
        !exo_linux_direct14_quarantined&&
        nyx_payload_chainloader_is_inactive()&&!do_auto_reload&&
        !nyx_options_get_ini_changes_made()&&!exo_interface_dirty()&&
        !touchpad.touch&&(u32)(get_tmr_ms()-exo_local_input_at)>=250u&&
        exo_usb_admin_input_idle();
}
#endif
/* Read-only, explicit pilot provisioning. Normal firmware stays on the
 * hardware-accepted manual path unless the owner provisions the pilot. */
static const void *_exo_screen_source(void)
{
    if(!disp_init_done||do_auto_reload||!exo_passive_trial||!exo_mux_trial)return NULL;
    bpmp_mmu_maintenance(BPMP_MMU_MAINT_INVALID_WAY,false);
    return (const void*)NYX_FB2_ADDRESS;
}
static u32 _exo_admin_route(void)
{
	if (exo_shared_nav_active()) return exo_shared_nav_legacy();
    return exo_tabview?lv_tabview_get_tab_act(exo_tabview):0xffffffffu;
}
/* Fixed, read-only register evidence. No PADCTL, PCIe aperture, or arbitrary
 * addresses. A failed sample is denied rather than filled with zeros. */
static bool _exo_admin_pcie_evidence(u32 words[8])
{
    if(!disp_init_done||do_auto_reload||!exo_passive_trial||!exo_mux_trial)return false;
    struct pr_power_evidence e;
    struct pr_board_profile board;
    if(!pr_bdk_power_evidence(&e)||!pr_bdk_board_profile(e.chip,&board))return false;
    words[0]=e.chip;words[1]=e.flags;words[2]=board.board;
    words[3]=e.clamp_raw;words[4]=e.plle_base;words[5]=e.plle_misc;
    words[6]=e.plle_aux;words[7]=e.decoded;
    return true;
}


static bool _exo_admin_pcie_supplies(u32 words[8])
{
    if(!disp_init_done||do_auto_reload||!exo_passive_trial||!exo_mux_trial)return false;
    struct pr_board_profile board;
    struct pr_supply_evidence e;
    if(!pr_bdk_board_profile(GP_HIDREV_MAJOR_T210B01,&board)||
       !pr_supply_capture(up_bdk_snapshot,up_bdk_supply,NULL,&e))return false;
    words[0]=board.chip;words[1]=e.flags;words[2]=board.board;
    for(unsigned i=0;i<PR_SUPPLY_COUNT;i++)words[3+i]=e.raw[i];
    return true;
}

static bool _exo_admin_uphy_clock(u32 words[4])
{
    if(!disp_init_done||do_auto_reload||!exo_passive_trial||!exo_mux_trial)return false;
    struct ub_clock_evidence e;struct pr_board_profile b;
    if(!ub_clock_capture(up_bdk_snapshot,up_bdk_clock,NULL,&e)||
       !pr_bdk_board_profile(e.resource.chip,&b))return false;
    words[0]=e.resource.chip;words[1]=e.resource.flags;words[2]=b.board;words[3]=e.raw;
    return true;
}

static bool _exo_admin_pcie_fps(u32 words[8])
{
    if(!disp_init_done||do_auto_reload||!exo_passive_trial||!exo_mux_trial)return false;
    struct pr_fps_evidence e;struct pr_board_profile b;
    if(!pr_fps_capture(up_bdk_snapshot,up_bdk_fps,NULL,&e)||
       !pr_bdk_board_profile(GP_HIDREV_MAJOR_T210B01,&b))return false;
    words[0]=b.chip;words[1]=e.flags;words[2]=b.board;
    for(unsigned i=0;i<PR_FPS_COUNT;i++)words[3+i]=e.raw[i];
    return true;
}
static bool _exo_admin_power_allowed(void)
{
    return !do_auto_reload&&!nyx_options_get_ini_changes_made()&&!exo_interface_dirty();
}
static int _exo_admin_interface_write_allowed(void)
{
    return disp_init_done&&!do_auto_reload;
}
#ifdef EXO_LD16_SD_TRIAL
static bool _exo_ld16_sd_eligible(struct exo_ld16_ui_sample *sample)
{
#ifdef EXO_LD16_WINDOW
    if(sample){
        sample->activity=exo_ld16_last_activity;
        sample->age_ms=get_tmr_ms()-exo_local_input_at;
        sample->passed=(disp_init_done?1u:0u)|(exo_passive_trial?2u:0u)|
            (exo_mux_trial?4u:0u)|(!exo_ld16_sd_quarantined?8u:0u)|
            (_exo_admin_route()==EXO_ROOT_HOME?16u:0u)|(_exo_admin_power_allowed()?32u:0u)|
            (!touchpad.touch?64u:0u)|(sample->age_ms>=250u?128u:0u);
        return sample->passed==255u;
    }
#else
    (void)sample;
#endif
    return disp_init_done && exo_passive_trial && exo_mux_trial &&
        !exo_ld16_sd_quarantined && _exo_admin_route() == EXO_ROOT_HOME &&
        _exo_admin_power_allowed() && !touchpad.touch &&
        (u32)(get_tmr_ms() - exo_local_input_at) >= 250u;
}
#endif
static void _exo_passive_load(void)
{
    bool mounted_here=!sd_get_card_mounted();
    if(mounted_here&&sd_mount())return;
    FIL f;u8 ids[4];UINT got=0;
    FRESULT r=f_open(&f,"exoboot/usb-mux-test.bin",FA_READ|FA_OPEN_EXISTING);
    exo_mux_trial=r==FR_OK;
    if(r==FR_NO_FILE)r=f_open(&f,"exoboot/usb-passive-test.bin",FA_READ|FA_OPEN_EXISTING);
    if(r==FR_OK){
        r=f_size(&f)==sizeof ids?f_read(&f,ids,sizeof ids,&got):FR_INVALID_PARAMETER;
        FRESULT close_r=f_close(&f);
        if(r==FR_OK)r=close_r;
    }
    u8 key[32];UINT key_got=0;
    FRESULT key_r=f_open(&f,"exoboot/meapi-admin.key",FA_READ|FA_OPEN_EXISTING);
    if(key_r==FR_OK){
        key_r=f_size(&f)==sizeof key?f_read(&f,key,sizeof key,&key_got):FR_INVALID_PARAMETER;
        FRESULT close_r=f_close(&f);if(key_r==FR_OK)key_r=close_r;
    }
    if(mounted_here)sd_unmount();
    if(r!=FR_OK||got!=sizeof ids)return;
    if(exo_mux_trial&&key_r==FR_OK&&key_got==sizeof key)exo_usb_admin_set_key(key);
    memset(key,0,sizeof key);
    exo_passive_vid=ids[0]|((u16)ids[1]<<8);
    exo_passive_pid=ids[2]|((u16)ids[3]<<8);
    exo_passive_trial=exo_passive_vid&&exo_passive_pid&&exo_passive_vid!=0xffff&&exo_passive_pid!=0xffff;
    exo_usb_screen_set_source(exo_passive_trial&&exo_mux_trial?_exo_screen_source:NULL);
    exo_passive_last=get_tmr_ms()-2000;
    if(exo_remote_status&&exo_passive_trial)exo_status_set(exo_remote_status, EXO_STATUS_BUSY, "MEAPI USB provisioned; connecting.");
}
static int _exo_ab_confirm_mount(void *ctx)
{
    bool *here=ctx;
    *here=!sd_get_card_mounted();
    return !*here||!sd_mount();
}
static void _exo_ab_confirm_unmount(void *ctx)
{
    if(*(bool *)ctx)sd_unmount();
}
static void _exo_boot_confirm_tick(void)
{
    static bool done,started;
    static u32 at;
    static struct ab_confirm_job job;
#ifdef EXO_R228_PROFILE14_LAB
    /* The profile14 stager can hold the sole FatFS ticket across requests.
     * Keep the confirmation job from attempting an independent SD mount. */
    if(!exo_usb_linux_direct14_assets_idle())return;
#endif
    const struct ab_confirm_ops ops={_exo_ab_confirm_mount,_exo_ab_confirm_unmount,
        ab_load,ab_commit};
    if(done)return;
    if(!disp_init_done||do_auto_reload){started=false;return;}
    u32 now=get_tmr_ms();
    if(job.result==AB_CONFIRM_WAIT){
        bool here=false;
        done=ab_confirm_tick(&job,&ops,&here,nyx_str->rsdv0[AB_RUNTIME_OFFSET],now)!=AB_CONFIRM_WAIT;
        return;
    }
    if(!started){started=true;at=now;return;}
    if((u32)(now-at)<NB_WAIT_MS)return;
    done=true;
    struct nb_state handoff,records[2],next;
    for(unsigned i=0;i<sizeof handoff;i++){
        ((u8 *)&handoff)[i]=nyx_str->rsdv0[i];nyx_str->rsdv0[i]=0;
    }
    struct ab_state ab;
    for(unsigned i=0;i<sizeof ab;i++){
        ((u8 *)&ab)[i]=nyx_str->rsdv0[AB_HANDOFF_OFFSET+i];
        nyx_str->rsdv0[AB_HANDOFF_OFFSET+i]=0;
    }
    if(ab_valid(&ab)&&ab.trial!=AB_NONE){
        bool here=false;u32 marker=nyx_str->rsdv0[AB_RUNTIME_OFFSET];
#ifdef EXO_AB_TRIAL_HOLD
        if(!ab_auto_confirm_allowed(&ab,marker,0u)){
#ifdef EXO_LD16_SD_TRIAL
            exo_usb_ld16_sd_bind(&ab,marker,_exo_ld16_sd_eligible);
#endif
#ifdef EXO_R228_PROFILE7_LAB
            /* This hardware stage is intentionally narrower than the generic
             * trial hold: only unconfirmed A may run while confirmed B stays
             * available for the next boot. */
            if(r228_profile7_trial_allowed(ab.good,ab.trial,marker)){
                exo_r228_trial_active=true;
                if(exo_r228_job.state==R228_PROFILE7_DISABLED)
                    exo_r228_job.state=R228_PROFILE7_IDLE;
            }
#endif
#ifdef EXO_R228_PROFILE14_LAB
            if(linux_direct14_asset_trial_allowed(ab.good,ab.trial,marker)&&
               linux_direct14_lab_trial_allowed(ab.good,ab.trial,marker)){
                exo_ld14_trial_active=true;
                exo_linux_direct14_trial_active=true;
                if(exo_linux_direct14_job.state==
                   LINUX_DIRECT14_LAB_DISABLED)
                    exo_linux_direct14_job.state=LINUX_DIRECT14_LAB_IDLE;
            }
#endif
            if(exo_remote_status)exo_status_set(exo_remote_status,EXO_STATUS_BUSY,
                "A/B trial active; confirmed slot retained.");
            return;
        }
#endif
        if(ab_confirm_begin(&job,&ab,marker,now))
            done=ab_confirm_tick(&job,&ops,&here,marker,now)!=AB_CONFIRM_WAIT;
        return;
    }
    if(!nb_valid(&handoff)||!handoff.pending)return;
    bool mounted_here=!sd_get_card_mounted();
    if(mounted_here&&sd_mount())return;
    int i=nb_load(records);
    if(i>=0&&nb_confirm(&next,&records[i],&handoff))
        nb_store(i==0?1:0,&next);
    if(mounted_here)sd_unmount();
}
static void _exo_passive_tick(void)
{
    if(!exo_passive_trial)return;
    u32 now=get_tmr_ms();
    if(btn_read_vol()==(BTN_VOL_UP|BTN_VOL_DOWN)){
        exo_usb_screen_set_source(NULL);
        exo_usb_admin_set_key(NULL);
        exo_usb_passive_quiesce();
        exo_passive_trial=exo_passive_live=false;
        if(exo_remote_status)exo_status_set(exo_remote_status, EXO_STATUS_NEUTRAL, "Passive discovery stopped until restart.");
        return;
    }
    if(exo_passive_live){
        if((u32)(now-exo_passive_last)<4)return;
        exo_passive_last=now;
        if(!exo_usb_passive_poll()){
            exo_passive_live=false;
            if(exo_remote_status)exo_status_set(exo_remote_status, EXO_STATUS_BUSY, "Passive discovery: reconnecting.");
        }
        u32 action=exo_usb_admin_take_action();
        if(action){
            exo_usb_passive_quiesce();
#ifdef EXO_LD16_SD_TRIAL
            if(action==MA_LD16_SD_ACTION){
                exo_passive_live=false;
                if(!exo_usb_ld16_sd_finish()){
                    exo_ld16_sd_quarantined=true;
                    exo_passive_trial=false;
                }
                exo_passive_last=get_tmr_ms();
                return;
            }
#endif
#ifdef EXO_R228_PROFILE7_LAB
            if(action==MA_R228_ACTION){
                exo_passive_live=false;
                _exo_r228_execute();
                if(exo_r228_quarantined){
                    exo_usb_screen_set_source(NULL);
                    if(exo_remote_status)exo_status_set(exo_remote_status,
                        EXO_STATUS_UNAVAILABLE,
                        "Hardware maintenance uncertain; MEAPI status only; manually reset.");
                }
                exo_passive_last=get_tmr_ms()-2000;
                return;
            }
#endif
#ifdef EXO_R228_PROFILE14_LAB
            if(action==MA_LINUX_DIRECT14_ACTION){
                exo_passive_live=false;
                _exo_linux_direct14_execute();
                if(exo_linux_direct14_quarantined){
                    exo_usb_screen_set_source(NULL);
                    if(exo_remote_status)exo_status_set(exo_remote_status,
                        EXO_STATUS_UNAVAILABLE,
                        "Profile14 cleanup uncertain; status only; manually reset.");
                }
                exo_passive_last=get_tmr_ms()-2000;
                return;
            }
#endif
            if(action==EXO_RELOAD)reload_nyx(NULL,false);
            else if(action==EXO_REBOOT)power_set_state(POWER_OFF_REBOOT);
            else if(action==EXO_POWEROFF)power_set_state(POWER_OFF_RESET);
        }
    }else if((u32)(now-exo_passive_last)>=2000){
        exo_passive_last=now;
        int r=exo_mux_trial?exo_usb_mux_begin(exo_passive_vid,exo_passive_pid,true):
            exo_usb_passive_begin(exo_passive_vid,exo_passive_pid,true);
        exo_passive_live=r==USB_RES_OK;
        if(exo_passive_live&&exo_remote_status)
#if defined(EXO_R228_PROFILE7_LAB)
            exo_status_set(exo_remote_status,
                exo_r228_quarantined?EXO_STATUS_UNAVAILABLE:EXO_STATUS_ACTIVE,
                exo_r228_quarantined?"MEAPI status only; manually reset with PicoFly.":
                exo_mux_trial?"MEAPI USB active: diagnostics and screen viewing.":"Passive discovery active (read only).");
#elif defined(EXO_R228_PROFILE14_LAB)
            exo_status_set(exo_remote_status,
                exo_linux_direct14_quarantined?EXO_STATUS_UNAVAILABLE:
                EXO_STATUS_ACTIVE,
                exo_linux_direct14_quarantined?
                "Profile14 status only; manually reset with PicoFly.":
                exo_mux_trial?"MEAPI USB active: profile14 lab ready.":
                "Passive discovery active (read only).");
#else
            exo_status_set(exo_remote_status, EXO_STATUS_ACTIVE, exo_mux_trial?"MEAPI USB active: diagnostics and screen viewing.":"Passive discovery active (read only).");
#endif
    }
}
static int _exo_remote_probe(u32 *snapshot) { return _exo_run_r227(NULL,snapshot); }
static void _exo_remote_notify(const char *message)
{
    if(exo_remote_status) exo_status_set(exo_remote_status, EXO_STATUS_NEUTRAL, message);
    lv_refr_now();
}
static lv_res_t _exo_remote_start(lv_obj_t *btn)
{
    (void)btn;
    bool mounted_here=!sd_get_card_mounted();
    if(mounted_here&&sd_mount()){
        _exo_remote_notify("SD mount failed. Session not started.");
        return LV_RES_OK;
    }
    FIL f; u8 ids[4]; UINT got=0;
    FRESULT fr=f_open(&f,"exoboot/usb-id.bin",FA_READ|FA_OPEN_EXISTING);
    if(fr==FR_OK){
        if(f_size(&f)!=sizeof ids)fr=FR_INVALID_PARAMETER;
        else fr=f_read(&f,ids,sizeof ids,&got);
        FRESULT close_fr=f_close(&f);
        if(fr==FR_OK)fr=close_fr;
    }
    if(mounted_here)sd_unmount();
    if(fr!=FR_OK||got!=sizeof ids){
        _exo_remote_notify("Missing USB identity file: exoboot/usb-id.bin.");
        return LV_RES_OK;
    }
    u16 vid=ids[0]|((u16)ids[1]<<8),pid=ids[2]|((u16)ids[3]<<8);
    u32 action=0;
    _exo_remote_notify("Waiting for USB host. Press VOL+ and VOL- together to cancel.");
    int result=exo_usb_command_session(vid,pid,&action,manual_system_maintenance,
                                       _exo_remote_probe,_exo_remote_notify);
    if(!result){
        switch(action){
        case EXO_RELOAD: reload_nyx(NULL,false);break;
        case EXO_REBOOT: power_set_state(POWER_OFF_REBOOT);break;
        case EXO_POWEROFF: power_set_state(POWER_OFF_RESET);break;
        default:break;
        }
    }
    char message[96];
    s_printf(message,"Session ended. Result %08X / action %08X.",result,action);
    _exo_remote_notify(message);
    return LV_RES_OK;
}
static void _create_tab_management(lv_obj_t *parent)
{
	exo_ui_page(parent, "Remote Management", "Authenticated MEAPI and manual preboot control");
	exo_ui_row(parent, 0, 0, "Start USB control session", EXO_HELP_SESSION "USB control; VOL+/VOL- cancels.", _exo_remote_start);
	exo_ui_row(parent, 0, 1, "IPMI Settings", EXO_HELP_MENU "Local management configuration draft.", _exo_ipmi_settings);
    exo_remote_status=lv_label_create(parent,NULL);
	lv_obj_set_style(exo_remote_status,&exo_sub);
	lv_label_set_long_mode(exo_remote_status,LV_LABEL_LONG_BREAK);
	lv_obj_set_width(exo_remote_status,980);
	lv_obj_set_pos(exo_remote_status,24,224);
	exo_status_set(exo_remote_status, EXO_STATUS_NEUTRAL, "MEAPI USB not connected.");
	lv_obj_t *hint=lv_label_create(parent,NULL);
	lv_obj_set_style(hint,&exo_sub);
	lv_label_set_long_mode(hint,LV_LABEL_LONG_BREAK);
	lv_obj_set_width(hint,980);
	lv_obj_set_pos(hint,24,292);
	lv_label_set_static_text(hint,"VOL+ and VOL- cancel USB management. Staged updates require activation.");
	lv_obj_t *wlan=lv_label_create(parent,NULL);
	lv_obj_set_style(wlan,&exo_sub);
	lv_label_set_long_mode(wlan,LV_LABEL_LONG_BREAK);
	lv_obj_set_width(wlan,980);
	lv_obj_set_pos(wlan,24,372);
	/* Do not perform optional hardware sampling while constructing the UI.
	 * Explicit authenticated MEAPI queries own the diagnostic path. */
#ifdef EXO_WLAN_CANDIDATE
    exo_status_set(wlan, EXO_STATUS_UNAVAILABLE,
        "WPA2 client linked (offline candidate). Radio unavailable.");
#else
	exo_status_set(wlan, EXO_STATUS_UNAVAILABLE, "WLAN unavailable. PCIe diagnostics on request via MEAPI.");
#endif
    lv_obj_t *startup=lv_label_create(parent,NULL);
    lv_label_set_long_mode(startup,LV_LABEL_LONG_BREAK);lv_obj_set_width(startup,980);
    lv_obj_set_pos(startup,24,440);
    exo_status_set(startup,ipmi_boot_source==IM_BOOT_DEFAULT_INVALID||
        ipmi_boot_source==IM_BOOT_DEFAULT_IO?EXO_STATUS_WARNING:EXO_STATUS_NEUTRAL,
        _exo_ipmi_boot_message());

}

static void _create_tab_power(lv_obj_t *parent)
{
	exo_ui_page(parent, "Power", "Restart or shut down the device");
	exo_ui_row(parent, 0, 0, "Reboot", EXO_HELP_POWER "Restart; unsaved changes may be lost.", _create_mbox_reboot);
	exo_ui_row(parent, 0, 1, "Power Off", EXO_HELP_POWER "Shut down the console.", _create_mbox_poweroff);
}

static lv_res_t _exo_credits(lv_obj_t *btn)
{
	(void)btn;
	lv_obj_t *win = exo_create_detail_window("Overview / Credits", NULL);
	lv_obj_t *content = lv_win_get_content(win);
	lv_win_set_layout(win, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(content, false, false);
	lv_page_set_scrl_height(content, 1100);
	exo_detail_enable_scroll(win);
	_create_tab_about(lv_theme_get_current(), content);
	return LV_RES_OK;
}

static lv_res_t _uefi_home(lv_obj_t *btn);
static void _create_tab_overview(lv_obj_t *parent)
{
	exo_ui_page(parent, "Overview", "Exoboot firmware and platform entry points");
	exo_ui_row(parent, 0, 0, "System Overview", EXO_HELP_READ "Read model, SoC and battery.", exo_open_platform_overview);
	exo_ui_row(parent, 0, 1, "Boot", EXO_HELP_MENU "Choose a boot source.", _uefi_home);
	exo_ui_row(parent, 0, 2, "Credits", EXO_HELP_READ "View project acknowledgements.", _exo_credits);
}

static void _create_tab_maintenance(lv_obj_t *parent)
{
	exo_ui_page(parent, "Maintenance", "Firmware reload and native service tools");
	exo_ui_row(parent, 0, 0, "Reload Exoboot", EXO_HELP_BOOT "Reload Exoboot; not an OS boot.", _create_mbox_reload);
	exo_ui_row(parent, 0, 1, "Storage Maintenance", EXO_HELP_MENU "Repair, calibrate or export.", exo_open_storage_maintenance);
}

static lv_res_t _uefi_home(lv_obj_t *btn)
{
	(void)btn;
	if (exo_shared_nav_active()) {
		(void)exo_shared_nav_open_legacy(EXO_PAGE_BOOT);
		return LV_RES_OK;
	}
	lv_tabview_set_tab_act(exo_tabview, EXO_PAGE_BOOT, false);
	return LV_RES_OK;
}

static bool _exo_shared_navigation_admit(void)
{
	/* Close only a live migrated detail through its original callback.
	 * A nested legacy tool/modal must be closed by its own controls. */
	/* A single sidebar click unwinds nested details through their own
	 * close callbacks. A disabled/occluded close stops the transition. */
	for (unsigned attempt = 0; _exo_detail_window_target(); ++attempt) {
		if (attempt >= EXO_DETAIL_LIMIT) return false;
		lv_obj_t *detail = _exo_detail_window_target();
		lv_obj_t *target = _exo_find_live(detail, _exo_detail_back_target());
		if(!target||!_exo_selectable(target))return false;
		lv_area_t a;
		lv_obj_get_coords(target, &a);
		if(_exo_live_hit((a.x1+a.x2)/2,(a.y1+a.y2)/2)!=target)return false;
		lv_action_t close = lv_btn_get_action(target, LV_BTN_ACTION_CLICK);
		unsigned before = exo_detail_count;
		close(target);
		if (exo_detail_count >= before) return false;
	}
	return !do_auto_reload;
}

static lv_res_t _exo_sidebar_route(lv_obj_t *btn)
{
	unsigned page = ((lv_btn_ext_t *)lv_obj_get_ext_attr(btn))->idx;
	if(page >= EXO_PAGE_COUNT)return LV_RES_OK;
	if (exo_shared_nav_active()) {
		(void)exo_shared_nav_open_legacy(page);
		return LV_RES_OK;
	}
	if (!_exo_shared_navigation_admit()) return LV_RES_OK;
	lv_tabview_set_tab_act(exo_tabview, page, false);
	return LV_RES_OK;
}

static void _exo_nav_highlight(unsigned page)
{
	page = exo_root_for_page(page);
	for (unsigned i = EXO_ROOT_HOME; i < EXO_PAGE_COUNT; ++i)
	{
		if (!exo_nav[i]) continue;
		lv_btn_set_state(exo_nav[i], i == page ? LV_BTN_STATE_TGL_REL : LV_BTN_STATE_REL);
		lv_style_t *style = i == page ? &exo_nav_selected_label : &exo_nav_label;
		if (exo_nav_text[i]) lv_obj_set_style(exo_nav_text[i], style);
		if (exo_nav_icon[i]) lv_obj_set_style(exo_nav_icon[i], style);
	}
}

/* R01 vector commands feed every renderer. Nyx caches the final requested
 * size; no earlier 24px bitmap is enlarged. */
static bool _exo_vector_design(lv_obj_t *obj, const lv_area_t *mask, lv_design_mode_t mode)
{
	if (mode == LV_DESIGN_COVER_CHK) return false;
	if (mode != LV_DESIGN_DRAW_MAIN) return true;
	const exv_asset *asset = ExvGet((exv_id)lv_obj_get_free_num(obj));
	if (!asset) return true;
	lv_color_t color = lv_obj_get_style(obj)->text.color;
	const struct exv_raster *raster = exv_cache_get(&exo_vector_cache, asset,
		lv_obj_get_width(obj), lv_obj_get_height(obj), lv_color_to32(color) & 0xffffffu);
	if (!raster) return true; /* Text/route remain usable on allocation failure. */
	lv_area_t area;
	lv_obj_get_coords(obj, &area);
	lv_style_t style;
	lv_style_copy(&style, &lv_style_plain);
	lv_opa_t opacity = lv_obj_get_opa_scale(obj);
#if LV_COLOR_DEPTH == 32
	/* Little-endian BGRA matches straight 0xAARRGGBB. This descriptor exists
	 * only for this draw; no LVGL object retains a cache pointer. */
	const lv_img_dsc_t image = {
		.header = { .cf = LV_IMG_CF_TRUE_COLOR_ALPHA, .w = raster->width, .h = raster->height },
		.data_size = raster->width * raster->height * 4, .data = (const u8 *)raster->pixels
	};
	style.image.opa = LV_OPA_COVER;
	style.image.intense = 0;
	lv_draw_img(&area, mask, &image, &style, opacity);
#else
	/* Preserve coverage and brand RGB on alternate-depth profiles. */
	style.body.radius = 0;
	style.body.border.width = 0;
	style.body.shadow.width = 0;
	style.body.empty = 0;
	for (unsigned y = 0; y < raster->height; ++y)
		for (unsigned x = 0; x < raster->width;)
		{
			unsigned start = x;
			uint32_t pixel = raster->pixels[y * raster->width + x++];
			while (x < raster->width && raster->pixels[y * raster->width + x] == pixel) ++x;
			if (pixel >> 24)
			{
				lv_area_t run = {area.x1 + start, area.y1 + y, area.x1 + x - 1, area.y1 + y};
				style.body.main_color = LV_COLOR_HEX(pixel & 0xffffffu);
				style.body.grad_color = style.body.main_color;
				style.body.opa = pixel >> 24;
				lv_draw_rect(&run, mask, &style, opacity);
			}
		}
#endif
	return true;
}

static lv_obj_t *_exo_vector_create(lv_obj_t *parent, exv_id id, int x, int y, int width, int height)
{
	if (!ExvGet(id)) return NULL;
	lv_obj_t *obj = lv_obj_create(parent, NULL);
	if (!obj) return NULL;
	lv_obj_set_style(obj, &exo_row_text);
	lv_obj_set_size(obj, width, height);
	lv_obj_set_pos(obj, x, y);
	lv_obj_set_free_num(obj, id);
	lv_obj_set_design_func(obj, _exo_vector_design);
	lv_obj_set_click(obj, false);
	return obj;
}
static lv_obj_t *_exo_menu_icon_create(lv_obj_t *parent, unsigned id, int x, int y)
{
	if (id >= EXO_PAGE_COUNT) return NULL;
	return _exo_vector_create(parent, exv_route_icons[id], x, y, EXD_ICON_ROW, EXD_ICON_ROW);
}
static void _exo_menu_icon_update(lv_obj_t *object, unsigned id)
{
    if (!object || id >= EXO_PAGE_COUNT) return;
    /* The shared route stores a legacy icon ID. This renderer owns the
     * corresponding vector ID and the cache representation. */
    lv_obj_set_free_num(object, exv_route_icons[id]);
    lv_obj_invalidate(object);
}

static void _exo_create_sidebar(lv_obj_t *scr)
{
	static const struct { unsigned page; const char *name; } routes[] = {
#define EXO_ROOT_ENTRY(page, name, description) { page, name },
		EXO_ROOT_ROUTES(EXO_ROOT_ENTRY)
#undef EXO_ROOT_ENTRY
	};
	_Static_assert(sizeof(routes) / sizeof(routes[0]) == EXO_ROOT_COUNT, "exactly five sidebar routes");
	static lv_style_t rail_style, nav_normal, nav_press, nav_selected;
	lv_style_copy(&rail_style, &lv_style_plain_color);
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		rail_style.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_CHROME) : EXO_CHROME);
	else
		rail_style.body.main_color = lv_theme_get_current()->win.header->body.main_color;
	rail_style.body.grad_color = rail_style.body.main_color;
	_exo_theme_style(&rail_style,EXUI_THEME_CHROME,NO_THEME_ROLE,NO_THEME_ROLE);
	lv_obj_t *rail = lv_cont_create(scr, NULL);
	lv_cont_set_style(rail, &rail_style);
	lv_cont_set_fit(rail, false, false);
	lv_obj_set_size(rail, EXO_RAIL_W, EXO_VIEW_H);
	lv_obj_set_pos(rail, 0, EXO_HEADER_H);
	lv_obj_set_click(rail, false);
	lv_style_copy(&exo_nav_label, &exo_sub);
	exo_nav_label.text.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_TEXT) : EXO_TEXT);
	exo_nav_label.text.letter_space = 0;
	lv_style_copy(&exo_nav_selected_label, &exo_nav_label);
	exo_nav_selected_label.text.color = exo_heading.text.color;
	lv_style_copy(&nav_normal, &exo_normal);
	nav_normal.body.opa = LV_OPA_TRANSP;
	nav_normal.body.border.width = 0;
	nav_normal.body.radius = 0;
	lv_style_copy(&nav_press, &exo_pressed);
	nav_press.body.radius = 0;
	lv_style_copy(&nav_selected, &nav_press);
	nav_selected.body.border.part = LV_BORDER_LEFT;
	nav_selected.body.border.width = 4;
	_exo_theme_style(&exo_nav_label,NO_THEME_ROLE,EXUI_THEME_TEXT,NO_THEME_ROLE);
	_exo_theme_style(&exo_nav_selected_label,NO_THEME_ROLE,EXUI_THEME_ACCENT,NO_THEME_ROLE);
	_exo_theme_style(&nav_normal,EXUI_THEME_SURFACE,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
	_exo_theme_style(&nav_press,EXUI_THEME_ACTIVE,EXUI_THEME_ACCENT,EXUI_THEME_ACCENT);
	_exo_theme_style(&nav_selected,EXUI_THEME_ACTIVE,EXUI_THEME_ACCENT,EXUI_THEME_ACCENT);
	lv_obj_t *edge = lv_cont_create(scr, NULL);
	lv_cont_set_fit(edge, false, false);
	lv_cont_set_style(edge, &exo_rule);
	lv_obj_set_size(edge, 1, EXO_VIEW_H);
	lv_obj_set_pos(edge, EXO_RAIL_W - 1, EXO_HEADER_H);
	lv_obj_set_click(edge, false);
	for (unsigned i = 0; i < sizeof(routes) / sizeof(routes[0]); ++i)
	{
		lv_obj_t *button = lv_btn_create(scr, NULL);
		lv_btn_set_fit(button, false, false);
		lv_btn_set_layout(button, LV_LAYOUT_OFF);
		lv_btn_set_style(button, LV_BTN_STYLE_REL, &nav_normal);
		lv_btn_set_style(button, LV_BTN_STYLE_PR, &nav_press);
		lv_btn_set_style(button, LV_BTN_STYLE_TGL_REL, &nav_selected);
		lv_btn_set_style(button, LV_BTN_STYLE_TGL_PR, &nav_press);
		/* Five touching zones cover the entire rail, remainder pixels too. */
		int y = EXO_HEADER_H + (int)(i * EXO_VIEW_H / EXO_ROOT_COUNT);
		int height = (int)((i + 1) * EXO_VIEW_H / EXO_ROOT_COUNT) -
		             (int)(i * EXO_VIEW_H / EXO_ROOT_COUNT);
		lv_obj_set_size(button, EXO_RAIL_W - 1, height);
		lv_obj_set_pos(button, 0, y);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx = routes[i].page;
		lv_btn_set_action(button, LV_BTN_ACTION_CLICK, _exo_sidebar_route);
		exo_nav_icon[routes[i].page] = _exo_vector_create(button,
			exv_route_icons[routes[i].page], (EXO_RAIL_W - EXD_ICON_NAV) / 2,
			(height - EXD_ICON_NAV - 32) / 2, EXD_ICON_NAV, EXD_ICON_NAV);
		lv_obj_t *label = lv_label_create(button, NULL);
		lv_obj_set_style(label, &exo_nav_label);
		lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
		lv_obj_set_width(label, EXO_RAIL_W - 20);
		lv_label_set_static_text(label, routes[i].name);
		lv_label_set_align(label, LV_LABEL_ALIGN_CENTER);
		lv_obj_set_pos(label, 10, (height - EXD_ICON_NAV - 32) / 2 + EXD_ICON_NAV + 8);
		lv_obj_set_click(label, false);
		exo_nav[routes[i].page] = button;
		exo_nav_text[routes[i].page] = label;
	}
	_exo_nav_highlight(EXO_ROOT_HOME);
}

/* R01: the root landing page owns the middle list and the right summary.
 * Existing leaf pages keep their geometry and original action handlers
 * until each is migrated, so no native tool disappears. */
static lv_obj_t *_exo_root_text(lv_obj_t *parent, const char *text,
                                lv_style_t *style, int x, int y, int width)
{
	lv_obj_t *label = lv_label_create(parent, NULL);
	lv_obj_set_style(label, style);
	lv_label_set_long_mode(label, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(label, width);
	lv_label_set_text(label, text);
	lv_obj_set_pos(label, x, y);
	lv_obj_set_click(label, false);
	return label;
}

/* Read-only metadata; opening a section still uses its original click
 * handler. The inspector never calls any device or configuration action. */
static const char *_exo_root_detail(unsigned id)
{
	switch (id)
	{
	case EXO_PAGE_BOOT: return "Choose a configured OS or payload, inspect additional INI entries, or open boot setup. A selection alone does not start a system.";
	case EXO_PAGE_VIRTUAL: return "Inspect optical images and virtual disks, or manage emuMMC. Guest execution and guest USB attachment are unavailable in this firmware.";
	case EXO_PAGE_HARDWARE: return "Inspect system, SoC, memory, battery and storage hardware information.";
	case EXO_PAGE_TOOLS: return "Access SD and eMMC service tools, backup, restore and partition management. Some operations modify storage.";
	case EXO_PAGE_DIAGNOSTICS: return "Open diagnostic tests and export tools. Exporting a frame requires an explicit action.";
	case EXO_PAGE_POWER: return "Restart or shut down the console. Unsaved changes may be lost. Requires explicit activation.";
	case EXO_PAGE_USB: return "USB device services and wireless network configuration. Read/write storage access and unavailable drivers are indicated in the section.";
	case EXO_PAGE_MANAGEMENT: return "USB control session and IPMI configuration. Remote access and network services depend on available providers.";
	case EXO_PAGE_SETUP: return "Boot policies, interface settings and system options. Existing save and discard controls remain available.";
	case EXO_PAGE_SECURITY: return "Security policies and native recovery controls. Changes may affect boot behavior.";
	case EXO_PAGE_MAINTENANCE: return "Reload Exoboot or open native maintenance and storage service tools.";
	case EXO_PAGE_ABOUT: return "System overview and project acknowledgements.";
	default: return NULL;
	}
}

/* The inspector has its own content coordinates and scroll range.
 * Reflow only when the selected item's text actually changes. */
static void _exo_inspector_reflow(unsigned slot)
{
	lv_obj_t *page = exo_root_inspector[slot].page;
	if (!page) return;
	lv_obj_t *labels[] = {
		exo_root_inspector[slot].title, exo_root_inspector[slot].summary,
		exo_root_inspector[slot].details, exo_root_inspector[slot].count,
		exo_root_inspector[slot].hint
	};
	int y = 8;
	for (unsigned i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i)
	{
		if (!labels[i]) continue;
		lv_obj_set_pos(labels[i], 12, y);
		y += lv_obj_get_height(labels[i]) + (i == 2 ? 32 : 20);
	}
	lv_obj_t *scrl = lv_page_get_scrl(page);
#if USE_LV_ANIMATION
	lv_anim_del(scrl, (lv_anim_fp_t)lv_obj_set_y);
#endif
	/* New item starts at the beginning; revisiting the same item keeps
	 * the reader's position because the selection path is idempotent. */
	lv_page_set_scrl_height(page, y + 8);
	lv_obj_set_y(scrl, 0);
}

static lv_obj_t *_exo_inspector_page(lv_obj_t *parent)
{
	static lv_style_t flat;
	lv_style_copy(&flat, &lv_style_transp);
	flat.body.padding.hor = 0;
	flat.body.padding.ver = 0;
	flat.body.padding.inner = 0;
	lv_obj_t *page = lv_page_create(parent, NULL);
	if (!page) return NULL;
	lv_page_set_style(page, LV_PAGE_STYLE_BG, &flat);
	lv_page_set_style(page, LV_PAGE_STYLE_SCRL, &flat);
	lv_page_set_scrl_layout(page, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(page, false, false);
	lv_obj_set_size(page, 420, EXO_VIEW_H - 108);
	lv_obj_set_pos(page, 610, 96);
	_exo_scroll_page(page);
	lv_page_set_scroll_propagation(page, false);
	return page;
}

static void _exo_root_select(unsigned root, unsigned id)
{
	if (root < EXO_ROOT_HOME || root >= EXO_PAGE_COUNT ||
	    id >= EXO_LEGACY_COUNT || exo_root_for_page(id) != root)
		return;
	unsigned slot = root - EXO_ROOT_HOME;
	if (!exo_root_inspector[slot].title || !exo_root_inspector[slot].summary ||
	    !exo_root_inspector[slot].details || !exo_root_rows[id])
		return;
	if (exo_root_last[slot] == id + 1)
		return; /* Avoid invalidating unchanged labels on repeated input. */
	const char *name = NULL, *summary = NULL;
	switch (id)
	{
#define EXO_PREVIEW_ENTRY(root_id, page_id, label, description) \
		case page_id: name = label; summary = description; break;
		EXO_CHILD_ROUTES(EXO_PREVIEW_ENTRY)
#undef EXO_PREVIEW_ENTRY
	default: return;
	}
	const char *detail = _exo_root_detail(id);
	if (!detail) return;
	unsigned previous = exo_root_last[slot];
	if (previous && previous <= EXO_LEGACY_COUNT &&
	    exo_root_for_page(previous - 1) == root && exo_root_rows[previous - 1])
		lv_btn_set_style(exo_root_rows[previous - 1], LV_BTN_STYLE_REL, &exo_root_row_normal);
	lv_btn_set_style(exo_root_rows[id], LV_BTN_STYLE_REL, &exo_root_row_selected);
	exo_root_last[slot] = id + 1;
	lv_label_set_text(exo_root_inspector[slot].title, name);
	lv_label_set_text(exo_root_inspector[slot].summary, summary);
	lv_label_set_text(exo_root_inspector[slot].details, detail);
	_exo_inspector_reflow(slot);
}

static bool _exo_shell_target_live(lv_obj_t *target);
static lv_res_t _exo_root_press_preview(lv_obj_t *row)
{
	if (!exo_tabview || close_btn || _exo_detail_window_target() ||
	    !_exo_shell_target_live(row))
		return LV_RES_OK;
	for (unsigned id = 0; id < EXO_LEGACY_COUNT; ++id)
		if (exo_root_rows[id] == row)
		{
			_exo_root_select(lv_tabview_get_tab_act(exo_tabview), id);
			break;
		}
	return LV_RES_OK;
}

static struct exo_home_history exo_home_history;
static lv_obj_t *exo_home_graph[EXO_HOME_METRICS], *exo_home_value[EXO_HOME_METRICS];
static lv_obj_t *exo_home_heap, *exo_home_perf, *exo_home_poll;
static u32 exo_home_last_frame;
static lv_obj_t *exo_home_hw, *exo_home_storage, *exo_connections_telemetry;

static void _exo_link_render(void)
{
    if (!exo_connections_telemetry || !exo_tabview ||
        lv_tabview_get_tab_act(exo_tabview) != EXO_ROOT_CONNECTIONS) return;
    static exo_usb_link_stats_t previous;
    static u32 stamp, rx_rate = EXO_LINK_RATE_NA, tx_rate = EXO_LINK_RATE_NA;
    static bool have;
    exo_usb_link_stats_t stats;
    exo_usb_link_stats(&stats);
    u32 now = get_tmr_ms(), elapsed = now - stamp;
    if (!have || elapsed >= 1000u) {
        rx_rate = have ? exo_link_rate(previous.rx_bytes, stats.rx_bytes, elapsed) : EXO_LINK_RATE_NA;
        tx_rate = have ? exo_link_rate(previous.tx_bytes, stats.tx_bytes, elapsed) : EXO_LINK_RATE_NA;
        previous = stats;
        stamp = now;
        have = true;
    }
    char text[512], rx[24], tx[24], wifi[48], errors[24];
    if (rx_rate == EXO_LINK_RATE_NA) s_printf(rx, "N/A"); else s_printf(rx, "%u B/s", rx_rate);
    if (tx_rate == EXO_LINK_RATE_NA) s_printf(tx, "N/A"); else s_printf(tx, "%u B/s", tx_rate);
    if (stats.bulk_errors > UINT32_MAX) s_printf(errors, ">4294967295");
    else s_printf(errors, "%u", (u32)stats.bulk_errors);
    const struct nw_cache *cache = nw_runtime_cache();
    enum nw_view_state wlan = nw_view_state(cache, now);
    if (wlan == NW_VIEW_AVAILABLE || wlan == NW_VIEW_EMPTY)
        s_printf(wifi, "%s: %u AP", exo_link_wlan_label(wlan), nw_count(cache, now));
    else s_printf(wifi, "%s", exo_link_wlan_label(wlan));
    s_printf(text, "USB owner: %s | %s\nPassive USB enumeration: %s\nMEAPI HELLO: %s (not authentication)\nPassive USB RX: %s | TX: %s\nBulk poll failures (since boot): %s\nWLAN observations: %s\nIP address / RTT: unavailable",
        exo_link_owner_label(exo_usb_gadget_session.owner),
        exo_link_phase_label(exo_usb_gadget_session.phase),
        stats.enumerated ? "complete" : "not confirmed",
        stats.mux_hello ? "received" : "not confirmed", rx, tx, errors, wifi);
    _exo_status_set_text(exo_connections_telemetry, text);
}

/* The MC size is configured DRAM, not a physical probe or a free-memory count. */
static void _exo_home_media_text(char *out, bool ready, u32 sectors)
{
	if (!ready || !sectors) s_printf(out, "N/A");
	else s_printf(out, "%u MiB", sectors >> 11);
}

static void _exo_home_io_text(char *out, u32 controller, unsigned slot, u32 now)
{
    static sdmmc_io_totals_t prev[2];
    static u32 stamp[2], read_rate[2], write_rate[2];
    static bool have[2];
    sdmmc_io_totals_t current;
    if (!sdmmc_storage_io_totals(controller, &current)) {
        s_printf(out, "N/A");
        return;
    }
    u32 elapsed = now - stamp[slot];
    if (!have[slot] || elapsed >= 1000u) {
        read_rate[slot] = have[slot] ?
            exo_storage_rate(prev[slot].read_sectors, current.read_sectors, elapsed) : EXO_STORAGE_RATE_NA;
        write_rate[slot] = have[slot] ?
            exo_storage_rate(prev[slot].write_sectors, current.write_sectors, elapsed) : EXO_STORAGE_RATE_NA;
        prev[slot] = current;
        stamp[slot] = now;
        have[slot] = true;
    }
    if (read_rate[slot] == EXO_STORAGE_RATE_NA || write_rate[slot] == EXO_STORAGE_RATE_NA)
        s_printf(out, "N/A");
    else s_printf(out, "%u/%u", read_rate[slot], write_rate[slot]);
}

static void _exo_home_render_storage(void)
{
	if (!exo_home_storage) return;
	char text[256], sd[32], emmc[32], ram[24], sd_io[32], emmc_io[32];
	u32 configured_mib = MC(MC_EMEM_CFG);
	if (configured_mib && configured_mib <= 8192u) s_printf(ram, "%u MiB", configured_mib);
	else s_printf(ram, "N/A");
	bool inserted = sdmmc_get_sd_inserted();
	bool sd_ready = inserted && sd_get_card_initialized() && sd_storage.initialized;
	_exo_home_media_text(sd, sd_ready, sd_storage.sec_cnt);
	_exo_home_media_text(emmc, emmc_storage.initialized, emmc_storage.sec_cnt);
	u32 now = get_tmr_ms();
    _exo_home_io_text(sd_io, SDMMC_1, 0, now);
    _exo_home_io_text(emmc_io, SDMMC_4, 1, now);
    s_printf(text, "Configured DRAM: %s | VPR: %u MiB\nSD: %s | %s\neMMC user area (cached): %s\nLogical R/W KiB/s: SD %s | eMMC %s", ram,
             MC(MC_VIDEO_PROTECT_SIZE_MB), sd,
             !inserted ? "absent" : !sd_ready ? "not initialized" : sd_get_card_mounted() ? "mounted" : "initialized", emmc, sd_io, emmc_io);
	_exo_status_set_text(exo_home_storage, text);
}
static u32 exo_home_cpu_khz, exo_home_sclk_khz, exo_home_emc_khz;
static int32_t exo_home_pcb = EXO_HOME_MISSING;
static u32 exo_home_fan_rpm, exo_home_fan_stamp, exo_home_fan_duty;
static bool exo_home_fan_valid;

static void _exo_home_fan_tick(bool enabled)
{
	fan_telemetry_poll(enabled);
	exo_home_fan_valid = fan_telemetry_rpm(&exo_home_fan_rpm) &&
		fan_telemetry_duty(&exo_home_fan_duty);
	if (exo_home_fan_valid) exo_home_fan_stamp = get_tmr_us();
}

static void _exo_home_format_clock(char *out, u32 khz)
{
	if (!khz) s_printf(out, "N/A");
	else s_printf(out, "%u kHz", khz);
}

static bool _exo_home_graph_design(lv_obj_t *obj, const lv_area_t *mask, lv_design_mode_t mode)
{
	if (mode == LV_DESIGN_COVER_CHK) return false;
	if (mode != LV_DESIGN_DRAW_MAIN) return true;
	unsigned metric = lv_obj_get_free_num(obj);
	if (metric >= EXO_HOME_METRICS) return true;
	static const int32_t low[] = {0,-20000,0}, high[] = {100,20000,50000};
	lv_area_t a;
	lv_obj_get_coords(obj, &a);
	int width = lv_obj_get_width(obj), height = lv_obj_get_height(obj);
	lv_style_t pen;
	lv_style_copy(&pen, &lv_style_plain);
	pen.line.width = 1;
	pen.line.color = exo_rule.body.main_color;
	pen.line.opa = LV_OPA_COVER;
	for (int i = 0; i < 3; ++i)
	{
		int y = a.y1 + i*(height-1)/2;
		lv_point_t left = {a.x1,y}, right = {a.x2,y};
		lv_draw_line(&left, &right, mask, &pen, lv_obj_get_opa_scale(obj));
	}
	pen.line.width = 2;
	pen.line.color = exo_heading.text.color;
	lv_point_t previous = {0,0};
	bool have_previous = false;
	for (unsigned i = 0; i < EXO_HOME_POINTS; ++i)
	{
		int32_t value = exo_home_at(&exo_home_history, i, metric);
		int y = exo_home_y(value, low[metric], high[metric], height);
		if (y < 0) { have_previous = false; continue; }
		lv_point_t point = {a.x1 + (int)i*(width-1)/(EXO_HOME_POINTS-1), a.y1+y};
		if (have_previous) lv_draw_line(&previous, &point, mask, &pen, lv_obj_get_opa_scale(obj));
		else {
			lv_point_t dot = {point.x, point.y+1 <= a.y2 ? point.y+1 : point.y-1};
			lv_draw_line(&point, &dot, mask, &pen, lv_obj_get_opa_scale(obj));
		}
		previous = point;
		have_previous = true;
	}
	return true;
}

static void _exo_home_render(void)
{
	if (!exo_tabview || lv_tabview_get_tab_act(exo_tabview) != EXO_ROOT_HOME ||
	    !exo_home_heap || !exo_home_perf || !exo_home_poll) return;
	char text[192];
	static const char *unit[] = {"C","mW","us"};
	for (unsigned i=0;i<EXO_HOME_METRICS;++i)
	{
		int32_t v = exo_home_at(&exo_home_history, EXO_HOME_POINTS-1, i);
		if (v == EXO_HOME_MISSING) s_printf(text, "No sample");
		else s_printf(text, "%d %s", (int)v, unit[i]);
		_exo_status_set_text(exo_home_value[i], text);
		if (exo_home_graph[i]) lv_obj_invalidate(exo_home_graph[i]);
	}
	heap_monitor_t heap;
	heap_monitor(&heap, false);
	s_printf(text, "Firmware heap: %u KiB used\n%u KiB tracked span\n%u live allocations",
	         heap.used / 1024, heap.total / 1024, heap.nodes_used);
	_exo_status_set_text(exo_home_heap, text);
	s_printf(text, "Presented updates: %u\nVIC failures: %u\nWork >16.667 ms: %u / %u\nPeak work: %u us",
	         disp_stats.frames, disp_stats.failures, (unsigned)disp_work.over_budget,
	         (unsigned)disp_work.count, (unsigned)disp_work.max_us);
	_exo_status_set_text(exo_home_perf, text);
	s_printf(text, "Input poll gap (us)\nPad: %u | touch: %u\nRemote: %u",
	         (unsigned)pad_poll_timing.gap_us, (unsigned)touch_poll_timing.gap_us,
	         (unsigned)remote_poll_timing.gap_us);
	_exo_status_set_text(exo_home_poll, text);
	_exo_home_render_storage();
	if (exo_home_hw)
	{
		char cpu[24], sys[24], emc[24], pcb[24], fan[24], rpm[24];
		u32 duty;
		bool duty_valid = fan_telemetry_duty(&duty);
		if (duty_valid) s_printf(fan, "%u%%", (duty * 100u + 118u) / 236u);
		else s_printf(fan, "N/A");
		if (exo_home_fan_valid && duty_valid && duty == exo_home_fan_duty &&
		    (u32)(get_tmr_us() - exo_home_fan_stamp) < 100000u)
			s_printf(rpm, "%u", exo_home_fan_rpm);
		else s_printf(rpm, "N/A");
		_exo_home_format_clock(cpu, exo_home_cpu_khz);
		_exo_home_format_clock(sys, exo_home_sclk_khz);
		_exo_home_format_clock(emc, exo_home_emc_khz);
		if (exo_home_pcb == EXO_HOME_MISSING) s_printf(pcb, "N/A");
		else s_printf(pcb, "%d C", (int)exo_home_pcb);
		s_printf(text, "CPU: %s | SCLK: %s\nEMC: %s | PCB temp: %s\nFan command: %s | RPM: %s\nSampler: %u us | peak %u us", cpu, sys, emc, pcb, fan, rpm,
		         (unsigned)exo_telemetry_engine.last_us,
		         (unsigned)exo_telemetry_engine.peak_us);
		_exo_status_set_text(exo_home_hw, text);
	}
}

/* Share the existing five-second status cadence; checked I2C reads
 * distinguish missing samples from genuine zero. No fan policy changes. */
static int32_t _exo_tm_u64(u64 value)
{
    return value <= INT32_MAX ? (int32_t)value : EXO_TM_NA;
}
#ifdef EXO_ACTMON_DIAG_EXPERIMENTAL
static struct exo_actmon_service exo_actmon_monitor;
static void _exo_actmon_tick(void)
{
    unsigned allowed=disp_init_done&&!do_auto_reload&&
        ((exo_tabview&&lv_tabview_get_tab_act(exo_tabview)==EXO_ROOT_HOME)||
         (exo_passive_live&&exo_mux_trial));
    exo_actmon_step(&exo_actmon_monitor,&exo_telemetry,get_tmr_ms(),allowed);
}
#endif

static void _exo_tm_passive_sample(u32 now)
{
    static sdmmc_io_totals_t prev[2];
    static exo_usb_link_stats_t old_usb;
    static u32 stamp;
    static bool have, have_disk[2];
    u32 elapsed=now-stamp;
    heap_monitor_t heap;
    heap_monitor(&heap,false);
#define TM(id,value) exo_tm_publish(&exo_telemetry,id,now,value)
    TM(EXO_TM_HEAP_USED_KIB,_exo_tm_u64(heap.used/1024));
    TM(EXO_TM_HEAP_SPAN_KIB,_exo_tm_u64(heap.total/1024));
    u32 ram=MC(MC_EMEM_CFG);
    TM(EXO_TM_DRAM_CONFIG_MIB,ram&&ram<=8192?(int32_t)ram:EXO_TM_NA);
    TM(EXO_TM_VPR_MIB,_exo_tm_u64(MC(MC_VIDEO_PROTECT_SIZE_MB)));
    bool inserted=sdmmc_get_sd_inserted();
    TM(EXO_TM_SD_MIB,inserted&&sd_get_card_initialized()&&sd_storage.initialized&&sd_storage.sec_cnt?
        _exo_tm_u64(sd_storage.sec_cnt>>11):EXO_TM_NA);
    TM(EXO_TM_EMMC_MIB,emmc_storage.initialized&&emmc_storage.sec_cnt?
        _exo_tm_u64(emmc_storage.sec_cnt>>11):EXO_TM_NA);
    u32 duty=0;
    bool duty_valid=fan_telemetry_duty(&duty);
    TM(EXO_TM_FAN_PERCENT,duty_valid?(int32_t)((duty*100u+118u)/236u):EXO_TM_NA);
    TM(EXO_TM_FAN_RPM,exo_home_fan_valid&&duty_valid&&duty==exo_home_fan_duty&&
        (u32)(get_tmr_us()-exo_home_fan_stamp)<100000u?_exo_tm_u64(exo_home_fan_rpm):EXO_TM_NA);
    for(unsigned i=0;i<2;i++){
        sdmmc_io_totals_t current;
        unsigned base=i?EXO_TM_EMMC_READ_KIB_S:EXO_TM_SD_READ_KIB_S;
        bool ok=sdmmc_storage_io_totals(i?SDMMC_4:SDMMC_1,&current);
        TM(base,ok&&have_disk[i]?_exo_tm_u64(exo_storage_rate(prev[i].read_sectors,current.read_sectors,elapsed)):EXO_TM_NA);
        TM(base+1,ok&&have_disk[i]?_exo_tm_u64(exo_storage_rate(prev[i].write_sectors,current.write_sectors,elapsed)):EXO_TM_NA);
        if(ok)prev[i]=current;
        have_disk[i]=ok;
    }
    exo_usb_link_stats_t usb;
    exo_usb_link_stats(&usb);
    TM(EXO_TM_USB_RX_B_S,have?_exo_tm_u64(exo_link_rate(old_usb.rx_bytes,usb.rx_bytes,elapsed)):EXO_TM_NA);
    TM(EXO_TM_USB_TX_B_S,have?_exo_tm_u64(exo_link_rate(old_usb.tx_bytes,usb.tx_bytes,elapsed)):EXO_TM_NA);
    TM(EXO_TM_USB_ERRORS,_exo_tm_u64(usb.bulk_errors));
    TM(EXO_TM_SAMPLER_LAST_US,exo_telemetry_engine.started?_exo_tm_u64(exo_telemetry_engine.last_us):EXO_TM_NA);
    TM(EXO_TM_SAMPLER_PEAK_US,exo_telemetry_engine.started?_exo_tm_u64(exo_telemetry_engine.peak_us):EXO_TM_NA);
    TM(EXO_TM_SAMPLER_OVERRUNS,_exo_tm_u64(exo_telemetry_engine.overruns));
#ifndef EXO_ACTMON_DIAG_EXPERIMENTAL
    u32 act_count=0;
    int act_ok=actmon_read_existing_count(ACTMON_DEV_CPU,&act_count);
    TM(EXO_TM_ACTMON_CPU_COUNT,act_ok?(int32_t)act_count:EXO_TM_NA);
    act_ok=actmon_read_existing_count(ACTMON_DEV_MC_ALL,&act_count);
    TM(EXO_TM_ACTMON_MC_COUNT,act_ok?(int32_t)act_count:EXO_TM_NA);
    act_ok=actmon_read_existing_count(ACTMON_DEV_BPMP,&act_count);
    TM(EXO_TM_ACTMON_BPMP_COUNT,act_ok?(int32_t)act_count:EXO_TM_NA);
#endif
    old_usb=usb;stamp=now;have=true;
#undef TM
}

static void _exo_home_sample(void)
{
	u8 temp = 0;
	u32 now = get_tmr_ms();
	struct exo_tm_sample soc = exo_tm_read(&exo_telemetry, EXO_TM_SOC_CENTIC, now);
	struct exo_tm_sample battery = exo_tm_read(&exo_telemetry, EXO_TM_BAT_MW, now);
	int32_t t = soc.state == EXO_TM_VALID ? soc.value / 100 : EXO_HOME_MISSING;
	int32_t p = battery.state == EXO_TM_VALID ? battery.value : EXO_HOME_MISSING;
	int32_t w = EXO_HOME_MISSING;
	if (disp_stats.frames != exo_home_last_frame && disp_work.count)
	{
		u32 sample = disp_work.work_us[(disp_work.next+EXO_UI_TIMING_SAMPLES-1)%EXO_UI_TIMING_SAMPLES];
		w = sample > INT32_MAX ? INT32_MAX : (int32_t)sample;
		exo_home_last_frame = disp_stats.frames;
	}
	exo_tm_publish(&exo_telemetry, EXO_TM_UI_US, now, w);
	exo_home_push(&exo_home_history, t, p, w);
	/* Optional acquisition is shared between Home and the active MEAPI
	 * service. No remote request directly accesses the hardware. */
	bool allowed = exo_tabview && lv_tabview_get_tab_act(exo_tabview) == EXO_ROOT_HOME;
	allowed = allowed || (exo_passive_live && exo_mux_trial);
#ifdef EXO_R228_PROFILE7_LAB
	allowed = allowed && !exo_r228_quarantined;
#endif
#ifdef EXO_R228_PROFILE14_LAB
	allowed = allowed && !exo_linux_direct14_quarantined && exo_usb_linux_direct14_assets_idle();
#endif
	unsigned id = exo_tm_engine_pick(&exo_telemetry_engine, &exo_telemetry, now, allowed);
	if (id != EXO_TM_COUNT)
	{
		u32 started = get_tmr_us();
		u32 clock = 0;
		int32_t value = EXO_TM_NA;
		switch (id) {
		case EXO_TM_PCB_C:
			if (!i2c_recv_buf_small(&temp, 1, I2C_1, TMP451_I2C_ADDR, TMP451_PCB_TEMP_REG) && temp <= 127)
				value = temp;
			break;
		case EXO_TM_CPU_KHZ: clock = clock_get_dev_freq(CLK_PTO_CCLK_G); break;
		case EXO_TM_SCLK_KHZ: clock = clock_get_dev_freq(CLK_PTO_SCLK); break;
		case EXO_TM_EMC_KHZ: clock = clock_get_dev_freq(CLK_PTO_EMC); break;
		default: break;
		}
		if (clock && clock <= INT32_MAX) value = (int32_t)clock;
		exo_tm_publish(&exo_telemetry, id, get_tmr_ms(), value);
		exo_tm_engine_complete(&exo_telemetry_engine, get_tmr_ms(), get_tmr_us()-started);
	}
	now = get_tmr_ms();
	struct exo_tm_sample pcb = exo_tm_read(&exo_telemetry, EXO_TM_PCB_C, now);
	struct exo_tm_sample cpu = exo_tm_read(&exo_telemetry, EXO_TM_CPU_KHZ, now);
	struct exo_tm_sample sys = exo_tm_read(&exo_telemetry, EXO_TM_SCLK_KHZ, now);
	struct exo_tm_sample emc = exo_tm_read(&exo_telemetry, EXO_TM_EMC_KHZ, now);
	exo_home_pcb = pcb.state == EXO_TM_VALID ? pcb.value : EXO_HOME_MISSING;
	exo_home_cpu_khz = cpu.state == EXO_TM_VALID ? (u32)cpu.value : 0;
	exo_home_sclk_khz = sys.state == EXO_TM_VALID ? (u32)sys.value : 0;
	exo_home_emc_khz = emc.state == EXO_TM_VALID ? (u32)emc.value : 0;
	if (allowed) _exo_tm_passive_sample(now);
	_exo_home_render();
}

static void _exo_home_create(lv_obj_t *parent, const char *version)
{
	static const char *names[] = {
		"SoC temperature (0..100 C)", "Battery net power (-20..+20 W)",
		"Last UI work (0..50 ms)"
	};
	for (unsigned i=0;i<EXO_HOME_METRICS;++i)
	{
		int y=92+i*125;
		_exo_root_text(parent, names[i], &exo_row_text, 24, y, 550);
		exo_home_value[i] = _exo_root_text(parent, "No sample", &exo_sub, 24, y+32, 550);
		lv_obj_t *graph = lv_obj_create(parent, NULL);
		exo_home_graph[i] = graph;
		if (!graph) continue;
		lv_obj_set_size(graph, 550, 58);
		lv_obj_set_pos(graph, 24, y+64);
		lv_obj_set_free_num(graph, i);
		lv_obj_set_click(graph, false);
		lv_obj_set_design_func(graph, _exo_home_graph_design);
	}
	_exo_root_text(parent, "60 samples / nominal 5 s; gaps = no sample", &exo_sub, 24, 470, 550);
	exo_home_storage = _exo_root_text(parent, "Storage / DRAM: waiting for sample", &exo_row_text, 24, 510, 550);
	_exo_vector_create(parent, EXV_BRAND_EXOBOOT, 622, 96, 100, 76);
	_exo_root_text(parent, version, &exo_row_text, 738, 105, 260);
	_exo_root_text(parent, h_cfg.t210b01 ? "Tegra T210B01 (Mariko)" : "Tegra T210 (Erista)", &exo_sub, 738, 140, 260);
	exo_home_heap = _exo_root_text(parent, "Heap: waiting for sample", &exo_row_text, 622, 180, 376);
	exo_home_perf = _exo_root_text(parent, "UI: waiting for sample", &exo_row_text, 622, 265, 376);
	exo_home_poll = _exo_root_text(parent, "Input: waiting for sample", &exo_row_text, 622, 380, 376);
	exo_home_hw = _exo_root_text(parent, "Clocks / PCB: waiting for sample", &exo_row_text, 622, 465, 376);
	_exo_root_text(parent, "CPU/GPU load and total RAM usage: unavailable. Battery power is not total system power.", &exo_sub, 622, 575, 376);
}

static void _exo_create_root_page(lv_obj_t *parent, unsigned root,
                                  const char *name, const char *summary, const char *version)
{
	static const struct { unsigned root, page; const char *name, *summary; } children[] = {
#define EXO_CHILD_ENTRY(root, page, name, description) { root, page, name, description },
		EXO_CHILD_ROUTES(EXO_CHILD_ENTRY)
#undef EXO_CHILD_ENTRY
	};
	_Static_assert(sizeof(children) / sizeof(children[0]) == EXO_LEGACY_COUNT, "all legacy routes required");
	_exo_menu_row_palette(&exo_root_row_normal, &exo_root_row_selected);

	exo_ui_page(parent, name, summary);
	lv_page_set_scrl_height(parent, lv_obj_get_height(parent));
	/* Vertical boundary between the list and inspector. */
	lv_obj_t *line = lv_cont_create(parent, NULL);
	lv_cont_set_fit(line, false, false);
	lv_cont_set_style(line, &exo_rule);
	lv_obj_set_size(line, 1, 470);
	lv_obj_set_pos(line, 600, 96);
	lv_obj_set_click(line, false);

	if (root == EXO_ROOT_HOME)
	{
		_exo_home_create(parent, version);
		return;
	}

	unsigned count = 0;
	for (unsigned i = 0; i < sizeof(children) / sizeof(children[0]); ++i)
	{
		if (children[i].root != root) continue;
		int y = 92 + count * 84;
		lv_obj_t *row = lv_btn_create(parent, NULL);
		lv_btn_set_fit(row, false, false);
		lv_btn_set_layout(row, LV_LAYOUT_OFF);
		lv_btn_set_style(row, LV_BTN_STYLE_REL, &exo_root_row_normal);
		lv_btn_set_style(row, LV_BTN_STYLE_PR, &exo_root_row_selected);
		lv_obj_set_size(row, 565, 78);
		lv_obj_set_pos(row, 24, y);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(row))->idx = children[i].page;
		lv_btn_set_action(row, LV_BTN_ACTION_CLICK, _exo_sidebar_route);
		lv_btn_set_action(row, LV_BTN_ACTION_PR, _exo_root_press_preview);
		exo_root_rows[children[i].page] = row;
		_exo_menu_icon_create(row, children[i].page, 12, 27);
		_exo_root_text(row, children[i].name, &exo_row_text, 48, 8, 472);
		lv_obj_t *description = _exo_root_text(row, children[i].summary, &exo_sub, 48, 39, 472);
		/* Keep a true two-line row. Full metadata remains in the Inspector. */
		lv_label_set_long_mode(description, LV_LABEL_LONG_DOT);
		lv_obj_set_size(description, 472, 24);
		_exo_vector_create(row, EXV_CHEVRON_RIGHT, 538, 28, 20, 20);
		_exo_divider(parent, 24, y + 80, 565);
		++count;
	}
	if (root == EXO_ROOT_CONNECTIONS)
		exo_connections_telemetry = _exo_root_text(parent, "Link telemetry: waiting for sample", &exo_row_text, 24, 280, 550);
	char count_text[48];
	s_printf(count_text, "%u sections", count);
	unsigned slot = root - EXO_ROOT_HOME;
	lv_obj_t *inspector = _exo_inspector_page(parent);
	exo_root_inspector[slot].page = inspector;
	if (inspector)
	{
		exo_root_inspector[slot].title = _exo_root_text(inspector, name, &exo_heading, 12, 8, 376);
		exo_root_inspector[slot].summary = _exo_root_text(inspector, summary, &exo_sub, 12, 70, 376);
		exo_root_inspector[slot].details = _exo_root_text(inspector, "", &exo_sub, 12, 145, 376);
		exo_root_inspector[slot].count = _exo_root_text(inspector, count_text, &exo_row_text, 12, 365, 376);
		exo_root_inspector[slot].hint = _exo_root_text(inspector, "A / tap: open section", &exo_sub, 12, 405, 376);
	}
	else
	{
		/* Retain read-only preview if the nested page cannot be allocated. */
		exo_root_inspector[slot].title = _exo_root_text(parent, name, &exo_heading, 622, 100, 376);
		exo_root_inspector[slot].summary = _exo_root_text(parent, summary, &exo_sub, 622, 170, 376);
		exo_root_inspector[slot].details = _exo_root_text(parent, "", &exo_sub, 622, 245, 376);
		_exo_root_text(parent, count_text, &exo_row_text, 622, 465, 376);
		_exo_root_text(parent, "A / tap: open section", &exo_sub, 622, 505, 376);
	}
	unsigned first = exo_root_step(root, root, 1, 0, EXO_PAGE_COUNT);
	_exo_root_select(root, first);
}

/* Navigation is restricted to known shell objects and actual visible hits.
 * Legacy windows retain their native input path. Never synthesize A/click. */
static bool _exo_shell_target_live(lv_obj_t *target)
{
	if (!target || !_exo_find_live(lv_scr_act(), target) || !_exo_selectable(target))
		return false;
	lv_area_t a;
	lv_obj_get_coords(target, &a);
	return _exo_live_hit((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2) == target;
}

static unsigned _exo_shell_id(lv_obj_t *obj)
{
	if (!obj) return EXO_PAGE_COUNT;
	for (unsigned i = EXO_ROOT_HOME; i < EXO_PAGE_COUNT; ++i)
		if (exo_nav[i] == obj) return i;
	for (unsigned i = 0; i < EXO_LEGACY_COUNT; ++i)
		if (exo_root_rows[i] == obj) return i;
	return EXO_PAGE_COUNT;
}

/* Native stick mode is intentionally limited to the five root landing
 * pages. A live sidebar hit is required so a modal cannot be bypassed. */
static bool _exo_native_stick_scope(void)
{
	if (!exo_tabview || close_btn || _exo_detail_window_target()) return false;
	if (exo_shared_nav_active()) return exo_shared_nav_stick_scope();
	unsigned active = lv_tabview_get_tab_act(exo_tabview);
	return active >= EXO_ROOT_HOME && active < EXO_PAGE_COUNT &&
	       _exo_shell_target_live(exo_nav[active]);
}

static bool _exo_native_seed_focus(void)
{
	if (!_exo_native_stick_scope()) return false;
	lv_obj_t *current = _exo_live_hit(jc_drv_ctx.pos_x, jc_drv_ctx.pos_y);
	if (exo_shared_nav_active()) {
		if (exo_shared_nav_owns(current) && _exo_shell_target_live(current)) return true;
		lv_obj_t *nav = exo_shared_nav_root_target();
		if (!nav || !_exo_shell_target_live(nav)) return false;
		lv_area_t area;lv_obj_get_coords(nav, &area);
		jc_drv_ctx.pos_x = (area.x1 + area.x2) / 2;
		jc_drv_ctx.pos_y = (area.y1 + area.y2) / 2;
		jc_drv_ctx.dpad_focus = nav;
		return true;
	}
	unsigned id = _exo_shell_id(current);
	if (id < EXO_PAGE_COUNT && _exo_shell_target_live(current)) return true;
	unsigned active = lv_tabview_get_tab_act(exo_tabview);
	lv_obj_t *nav = exo_nav[active];
	lv_area_t a;
	lv_obj_get_coords(nav, &a);
	jc_drv_ctx.pos_x = (a.x1 + a.x2) / 2;
	jc_drv_ctx.pos_y = (a.y1 + a.y2) / 2;
	jc_drv_ctx.dpad_focus = nav;
	return true;
}

static void _exo_native_inspector_scroll(int step)
{
	if (!_exo_native_stick_scope()) return;
	if (exo_shared_nav_active()) {exo_shared_nav_scroll(0, step);return;}
	unsigned active = lv_tabview_get_tab_act(exo_tabview);
	lv_obj_t *page = exo_root_inspector[active - EXO_ROOT_HOME].page;
	if (!page || !_exo_find_live(lv_scr_act(), page)) return;
	lv_area_t a;
	lv_obj_get_coords(page, &a);
	lv_obj_t *hit = _exo_live_hit((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2);
	if (!hit || !_exo_find_live(page, hit)) return;
	lv_obj_t *scrl = lv_page_get_scrl(page);
	int range = lv_obj_get_height(scrl) - lv_obj_get_height(page);
	int current = -lv_obj_get_y(scrl);
	int next = exo_stick_scroll_clamp(current, step, range);
	if (next == current) return;
#if USE_LV_ANIMATION
	lv_anim_del(scrl, (lv_anim_fp_t)lv_obj_set_y);
#endif
	lv_obj_set_y(scrl, -next);
}

static bool _exo_root_dpad_target(lv_obj_t *current, int dx, int dy, lv_obj_t **target)
{
	*target = NULL;
	if (!exo_tabview || close_btn || _exo_detail_window_target())
		return false;
	if (exo_shared_nav_active()) return exo_shared_nav_move(current, dx, dy, target);
	unsigned active = lv_tabview_get_tab_act(exo_tabview);
	unsigned id = _exo_shell_id(current);
	if (id == EXO_PAGE_COUNT || !_exo_shell_target_live(current))
		return false;
	unsigned root = exo_root_for_page(id);
	if (root < EXO_ROOT_HOME || root >= EXO_PAGE_COUNT)
		return false;
	unsigned saved = exo_root_last[root - EXO_ROOT_HOME];
	unsigned next = exo_root_step(active, id, dx, dy, saved ? saved - 1 : EXO_PAGE_COUNT);
	if (next == EXO_PAGE_COUNT)
		return false;
	lv_obj_t *obj = next < EXO_LEGACY_COUNT ? exo_root_rows[next] : exo_nav[next];
	if (_exo_shell_target_live(obj))
		*target = obj;
	return true;
}

static bool _exo_root_focus_preview(lv_obj_t *target)
{
	if (exo_shared_nav_active()) return exo_shared_nav_focus(target);
	unsigned id = _exo_shell_id(target);
	if (id == EXO_PAGE_COUNT || !exo_tabview || close_btn || _exo_detail_window_target())
		return true; /* Legacy focus is unchanged. */
	if (!_exo_shell_target_live(target))
		return false;
	if (id >= EXO_ROOT_HOME)
	{
		if (lv_tabview_get_tab_act(exo_tabview) != id)
			lv_tabview_set_tab_act(exo_tabview, id, false);
		/* The existing load hook may present an unsaved-changes modal. */
		return lv_tabview_get_tab_act(exo_tabview) == id && _exo_shell_target_live(target);
	}
	unsigned root = exo_root_for_page(id);
	if (root == lv_tabview_get_tab_act(exo_tabview))
		_exo_root_select(root, id);
	return true;
}

static lv_res_t _save_options_action(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = {"\251", "\222OK!", "\251", ""};
	lv_obj_t * mbox = lv_mbox_create(lv_scr_act(), NULL);
	lv_mbox_set_recolor_text(mbox, true);

	bool main_pending = nyx_options_get_ini_changes_made();
	bool interface_pending = exo_interface_dirty();
	int main_failed = 0, interface_failed = 0;
	if (main_pending)
	{
		main_failed = sd_mount();
		if (!main_failed)
			main_failed = create_config_entry();
		if (!main_failed)
			nyx_options_clear_ini_changes_made();
		sd_unmount();
	}
	if (interface_pending)
		interface_failed = exo_interface_save();

	const char *main_status = !main_pending ? "Unchanged" : main_failed ? "FAILED" : "Saved";
	const char *interface_status = !interface_pending ? "Unchanged" : interface_failed ? "FAILED" : "Saved";
	char message[160];
	s_printf(message, "Exoboot Configuration\n\nBoot: %s\nInterface: %s", main_status, interface_status);
	lv_mbox_set_text(mbox, message);
	lv_mbox_add_btns(mbox, mbox_btn_map, NULL);
	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);
	return LV_RES_OK;
}

/* Boot-only presentation, not an exo_zr runtime or a second service owner.
 * The underlying root/row/scroll/draft objects remain alive. The generic
 * OS view uses the same four groups, with its existing right-third/chord
 * contract in zephyr_view; there is no installed OS binding here. */
static struct {
	lv_obj_t *scrim, *panel, *content, *back, *close, *previous_close, *previous_focus;
	lv_obj_t *group_buttons[EXO_ZP_GROUP_COUNT];
	lv_obj_t *status;
	lv_signal_func_t signal;
	int previous_x, previous_y;
} exo_drawer;
static struct exo_zs_registry exo_drawer_registry;
static struct exo_zcap_registry exo_drawer_caps;
static struct exo_zs_nav exo_drawer_nav = {EXO_ZS_NONE, EXO_ZS_NONE};
static unsigned exo_drawer_group, exo_drawer_page;
static bool exo_drawer_initialized;
static lv_style_t exo_drawer_normal, exo_drawer_selected, exo_drawer_disabled;
static void _exo_drawer_render(void);
static void _exo_drawer_refresh_status(void)
{
	if (!exo_drawer.status || !status_bar.time_temp || !status_bar.battery) return;
	/* Existing status-task labels are the source; opening a drawer performs
	 * no extra sensor, network or filesystem query. */
	char text[384];
	const char *clock = lv_label_get_text(status_bar.time_temp);
	const char *battery = lv_label_get_text(status_bar.battery);
	if (strlen(clock) > 160 || strlen(battery) > 160) return;
	s_printf(text, "%s\n%s", clock, battery);
	_exo_status_set_text(exo_drawer.status, text);
}

static lv_res_t _exo_drawer_signal(lv_obj_t *obj, lv_signal_t sign, void *param)
{
	lv_signal_func_t original = exo_drawer.signal;
	if (sign == LV_SIGNAL_CLEANUP)
	{
		if (close_btn == exo_drawer.back || close_btn == exo_drawer.close) close_btn = NULL;
		memset(&exo_drawer, 0, sizeof(exo_drawer));
	}
	return original ? original(obj, sign, param) : LV_RES_OK;
}

static lv_res_t _exo_drawer_close(lv_obj_t *button)
{
	(void)button;
	if (!exo_drawer.scrim) return LV_RES_OK;
	lv_obj_t *previous_close = exo_drawer.previous_close;
	lv_obj_t *previous_focus = exo_drawer.previous_focus;
	int x = exo_drawer.previous_x, y = exo_drawer.previous_y;
	lv_obj_t *scrim = exo_drawer.scrim;
	_exo_clear_focus();
	lv_obj_del(scrim); /* Signal clears only this presenter's pointers. */
	close_btn = _exo_find_live(lv_scr_act(), previous_close);
	jc_drv_ctx.pos_x = x; jc_drv_ctx.pos_y = y;
	/* Restoring an identity does not activate it. A modal or a deleted
	 * owner can veto restoration through the same live-hit guard. */
	lv_obj_t *live = _exo_find_live(lv_scr_act(), previous_focus);
	if (live && _exo_selectable(live) && _exo_live_hit(x, y) == live)
		jc_drv_ctx.dpad_focus = live;
	jc_drv_ctx.dpad_block_press = true;
	return LV_RES_INV;
}
static lv_res_t _exo_drawer_back(lv_obj_t *button)
{
	(void)button;
	if (exo_zp_back(&exo_drawer_nav, exo_drawer_group) > 0)
	{
		exo_drawer_page = 0;
		_exo_drawer_render();
		return LV_RES_OK;
	}
	return _exo_drawer_close(button);
}
static lv_res_t _exo_drawer_group_action(lv_obj_t *button)
{
	unsigned selected = ((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx;
	if (!exo_zp_select_group(&exo_drawer_registry, &exo_drawer_nav, &exo_drawer_group, selected))
	{
		exo_drawer_page = 0;
		_exo_drawer_render();
	}
	return LV_RES_OK;
}
static unsigned _exo_drawer_action_route(unsigned action)
{
	if (action == EXO_ZA_ISO || action == EXO_ZA_DISKS)
		return exo_zephyr_native_route(&exo_drawer_caps, EXO_ZEPHYR_MEDIA);
	return exo_zephyr_native_route(&exo_drawer_caps, action);
}
static void _exo_drawer_dispatch(unsigned action)
{
	unsigned page = _exo_drawer_action_route(action);
	if (page >= EXO_LEGACY_COUNT || !exo_root_rows[page]) return;
	_exo_drawer_close(NULL);
	/* Reuse the original route callback and its nested-detail close guard.
	 * Never call a callback through the just-deleted drawer row. */
	_exo_sidebar_route(exo_root_rows[page]);
    lv_obj_t *route_target = exo_shared_nav_active() ? exo_shared_nav_root_target() :
        exo_nav[exo_root_for_page(page)];
    if (lv_tabview_get_tab_act(exo_tabview) != page || _exo_detail_window_target() ||
        !_exo_shell_target_live(route_target)) return;
	if (action == EXO_ZA_ISO) _uefi_iso(NULL);
	else if (action == EXO_ZA_DISKS) _uefi_disks(NULL);
}
static lv_res_t _exo_drawer_row_action(lv_obj_t *button)
{
	unsigned row = ((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx;
	unsigned action;
	int result = exo_zp_select(&exo_drawer_registry, &exo_drawer_nav,
		exo_drawer_group, exo_drawer_page, row, &action);
	if (result == 1)
	{
		if (_exo_drawer_action_route(action) >= EXO_LEGACY_COUNT) return LV_RES_OK;
		_exo_drawer_dispatch(action);
		return LV_RES_INV;
	}
	if (!result) { exo_drawer_page = 0; _exo_drawer_render(); return LV_RES_INV; }
	return LV_RES_OK;
}
static lv_res_t _exo_drawer_quick_action(lv_obj_t *button)
{
	unsigned action = ((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx;
	if (_exo_drawer_action_route(action) >= EXO_LEGACY_COUNT) return LV_RES_OK;
	_exo_drawer_dispatch(action);
	return LV_RES_INV;
}
static lv_res_t _exo_drawer_page_action(lv_obj_t *button)
{
	unsigned page = ((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx;
	struct exo_zp_page view;
	if (!exo_zp_page(&exo_drawer_registry, &exo_drawer_nav, exo_drawer_group, page, &view))
	{
		exo_drawer_page = page; _exo_drawer_render(); return LV_RES_INV;
	}
	return LV_RES_OK;
}

static void _exo_drawer_render(void)
{
	if (!exo_drawer.content) return;
	_exo_clear_focus();
	lv_obj_clean(exo_drawer.content);
	for (unsigned i = 0; i < EXO_ZP_GROUP_COUNT; ++i)
		lv_btn_set_style(exo_drawer.group_buttons[i], LV_BTN_STYLE_REL,
			i == exo_drawer_group ? &exo_drawer_selected : &exo_drawer_normal);
	struct exo_zp_page view;
	if (exo_zp_page(&exo_drawer_registry, &exo_drawer_nav,
		exo_drawer_group, exo_drawer_page, &view))
	{
		_exo_root_text(exo_drawer.content, "Provider view unavailable", &exo_row_text, 0, 0, 590);
		return;
	}
	struct exo_zs_nav before = exo_drawer_nav;
	bool can_back = exo_zp_back(&before, exo_drawer_group) > 0;
	lv_obj_set_hidden(exo_drawer.back, !can_back);
	close_btn = can_back ? exo_drawer.back : exo_drawer.close;
	_exo_root_text(exo_drawer.content, view.title, &exo_heading, 0, 0, 590);
	if (!view.count)
		_exo_root_text(exo_drawer.content, "No functions are registered in this folder.", &exo_sub, 0, 56, 590);
	for (unsigned i = 0; i < view.count; ++i)
	{
		const struct exo_zp_item *item = &view.items[i];
		bool enabled = item->kind != EXO_ZP_ACTION || _exo_drawer_action_route(item->action) < EXO_LEGACY_COUNT;
		lv_obj_t *row = exo_ui_compact_action(exo_drawer.content, 0, 54 + i * 58, 590, 52,
			item->title, enabled ? _exo_drawer_row_action : NULL);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(row))->idx = i;
		lv_btn_set_style(row, LV_BTN_STYLE_REL, enabled ? &exo_drawer_normal : &exo_drawer_disabled);
		if (!enabled) lv_obj_set_click(row, false);
	}
	if (exo_drawer_page)
	{
		lv_obj_t *previous = exo_ui_compact_action(exo_drawer.content, 0, 352, 190, 40,
			"Previous page", _exo_drawer_page_action);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(previous))->idx = exo_drawer_page - 1;
	}
	if ((exo_drawer_page + 1) * EXO_ZP_ROWS < view.total)
	{
		lv_obj_t *next = exo_ui_compact_action(exo_drawer.content, 400, 352, 190, 40,
			"Next page", _exo_drawer_page_action);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(next))->idx = exo_drawer_page + 1;
	}
}

static lv_res_t _exo_drawer_open(lv_obj_t *button)
{
	if (exo_drawer.scrim) return LV_RES_OK;
	/* The header must actually own the hit. This cannot tunnel through an
	 * existing modal, remote focus, or a legacy fullscreen window. */
	if (!button || !_exo_shell_target_live(button)) return LV_RES_OK;
	if (!exo_drawer_initialized)
	{
		memset(&exo_drawer_registry, 0, sizeof(exo_drawer_registry));
		if (exo_zs_register_native(&exo_drawer_registry) || exo_zephyr_native_snapshot(&exo_drawer_caps))
			return LV_RES_OK;
		exo_zp_select_group(&exo_drawer_registry, &exo_drawer_nav, &exo_drawer_group, EXO_ZP_SYSTEM);
		exo_drawer_initialized = true;
	}
	static lv_style_t scrim_style, panel_style;
	lv_style_copy(&scrim_style, &lv_style_plain_color);
	scrim_style.body.main_color = scrim_style.body.grad_color = LV_COLOR_BLACK;
	scrim_style.body.opa = LV_OPA_40;
	scrim_style.body.border.width = scrim_style.body.shadow.width = 0;
	lv_style_copy(&panel_style, &exo_normal);
	panel_style.body.main_color = panel_style.body.grad_color =
		EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color) ? LV_COLOR_HEX(exd_obsidian.surface) :
		lv_theme_get_current()->win.header->body.main_color;
	panel_style.body.opa = LV_OPA_COVER;
	panel_style.body.radius = 0;
	panel_style.body.border.width = 0;
	panel_style.body.shadow.width = 0;
	lv_style_copy(&exo_drawer_normal, &exo_normal);
	lv_style_copy(&exo_drawer_selected, &exo_pressed);
	lv_style_copy(&exo_drawer_disabled, &exo_normal);
	exo_drawer_disabled.text.color = LV_COLOR_HEX(EXO_DISABLED_TEXT);
    _exo_theme_style(&panel_style,EXUI_THEME_SURFACE,EXUI_THEME_TEXT,NO_THEME_ROLE);
    _exo_theme_style(&exo_drawer_normal,EXUI_THEME_SURFACE,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
    _exo_theme_style(&exo_drawer_selected,EXUI_THEME_ACTIVE,EXUI_THEME_ACCENT,EXUI_THEME_ACCENT);
    _exo_theme_style(&exo_drawer_disabled,EXUI_THEME_SURFACE,EXUI_THEME_DISABLED_TEXT,EXUI_THEME_BORDER);
	exo_drawer.previous_close = close_btn;
	exo_drawer.previous_focus = jc_drv_ctx.dpad_focus;
	exo_drawer.previous_x = jc_drv_ctx.pos_x;
	exo_drawer.previous_y = jc_drv_ctx.pos_y;
	exo_drawer.scrim = lv_obj_create(lv_scr_act(), NULL);
	if (!exo_drawer.scrim) { memset(&exo_drawer, 0, sizeof(exo_drawer)); return LV_RES_OK; }
	exo_drawer.signal = lv_obj_get_signal_func(exo_drawer.scrim);
	lv_obj_set_signal_func(exo_drawer.scrim, _exo_drawer_signal);
	lv_obj_set_style(exo_drawer.scrim, &scrim_style);
	lv_obj_set_size(exo_drawer.scrim, EXO_SCREEN_W, EXO_SCREEN_H);
	lv_obj_set_pos(exo_drawer.scrim, 0, 0);
	lv_obj_set_click(exo_drawer.scrim, true);
	exo_drawer.panel = lv_cont_create(exo_drawer.scrim, NULL);
	if (!exo_drawer.panel) { _exo_drawer_close(NULL); return LV_RES_OK; }
	lv_cont_set_fit(exo_drawer.panel, false, false);
	lv_cont_set_layout(exo_drawer.panel, LV_LAYOUT_OFF);
	lv_obj_set_style(exo_drawer.panel, &panel_style);
	struct exo_zs_rect bounds = exo_zp_drawer_rect(EXO_SCREEN_W, EXO_SCREEN_H);
	lv_obj_set_pos(exo_drawer.panel, bounds.x, bounds.y);
	lv_obj_set_size(exo_drawer.panel, bounds.width, bounds.height);
	_exo_vector_create(exo_drawer.panel, EXV_BRAND_ZEPHYR, 20, 12, 36, 36);
	_exo_root_text(exo_drawer.panel, "Zephyr", &exo_heading, 70, 14, 210);
	exo_drawer.back = exo_ui_compact_action(exo_drawer.panel, 904, 12, 150, 40, "Back", _exo_drawer_back);
	exo_drawer.close = exo_ui_compact_action(exo_drawer.panel, 1070, 12, 190, 40, "Close drawer", _exo_drawer_close);
	static const exv_id group_icons[EXO_ZP_GROUP_COUNT] = {EXV_DEVICE, EXV_FOLDER, EXV_CONNECTIONS, EXV_SETTINGS};
	for (unsigned i = 0; i < EXO_ZP_GROUP_COUNT; ++i)
	{
		lv_obj_t *nav = exo_ui_compact_action(exo_drawer.panel, 16, 84 + i * 78, 230, 68,
			exo_zp_group_title(i), _exo_drawer_group_action);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(nav))->idx = i;
		_exo_vector_create(nav, group_icons[i], 12, 22, 24, 24);
		exo_drawer.group_buttons[i] = nav;
	}
	exo_drawer.content = lv_cont_create(exo_drawer.panel, NULL);
	if (!exo_drawer.content) { _exo_drawer_close(NULL); return LV_RES_OK; }
	lv_cont_set_style(exo_drawer.content, &lv_style_transp);
	lv_cont_set_fit(exo_drawer.content, false, false);
	lv_cont_set_layout(exo_drawer.content, LV_LAYOUT_OFF);
	lv_obj_set_pos(exo_drawer.content, 278, 72);
	lv_obj_set_size(exo_drawer.content, 602, 396);
	_exo_divider(exo_drawer.panel, 904, 72, 356);
	_exo_root_text(exo_drawer.panel, "Quick access", &exo_row_text, 918, 88, 330);
	static const struct { unsigned action; const char *title; exv_id icon; } quick[] = {
		{EXO_ZEPHYR_SETTINGS, "Brightness / appearance", EXV_BRIGHTNESS},
		{EXO_ZEPHYR_CONNECTIVITY, "Wi-Fi profiles / USB", EXV_WIFI},
		{EXO_ZEPHYR_MEAPI, "Remote control (IPMI)", EXV_IPMI}
	};
	for (unsigned i = 0; i < sizeof(quick) / sizeof(quick[0]); ++i)
	{
		lv_obj_t *row = exo_ui_compact_action(exo_drawer.panel, 918, 130 + i * 64, 330, 52,
			quick[i].title, _exo_drawer_quick_action);
		((lv_btn_ext_t *)lv_obj_get_ext_attr(row))->idx = quick[i].action;
		_exo_vector_create(row, quick[i].icon, 8, 16, 20, 20);
	}
	_exo_root_text(exo_drawer.panel, "Latest displayed status", &exo_sub, 918, 328, 330);
	exo_drawer.status = _exo_root_text(exo_drawer.panel, "No sample", &exo_row_text, 918, 360, 330);
	lv_label_set_recolor(exo_drawer.status, true);
	_exo_drawer_refresh_status();
	_exo_root_text(exo_drawer.panel, "Live Wi-Fi / OS providers unavailable", &exo_sub, 918, 432, 330);
	_exo_clear_focus();
	_exo_drawer_render();
#if USE_LV_ANIMATION
	/* LVGL deletes animations when their object is destroyed; no deferred
	 * callback can reopen the drawer or act on the underlying route. */
	lv_anim_t slide = {
		.var = exo_drawer.panel, .fp = (lv_anim_fp_t)lv_obj_set_y,
		.path = lv_anim_path_ease_out, .start = (int)bounds.y - (int)bounds.height,
		.end = bounds.y, .time = EXD_MOTION_PANEL_MS
	};
	lv_anim_create(&slide);
#endif
	return LV_RES_OK;
}

/* The top bar is part of the screen, not a full-screen overlay. A modal
 * remains above it and the existing setup save callback keeps ownership. */
static lv_obj_t *_exo_status_label(lv_obj_t *parent, int x, int width, const char *initial)
{
	lv_obj_t *label = lv_label_create(parent, NULL);
	lv_obj_set_style(label, &hint_small_style_white);
	lv_label_set_recolor(label, true);
	lv_label_set_long_mode(label, LV_LABEL_LONG_CROP);
	lv_obj_set_size(label, width, 24);
	lv_obj_set_pos(label, x, 4);
	lv_label_set_align(label, LV_LABEL_ALIGN_RIGHT);
	lv_label_set_text(label, initial);
	lv_obj_set_click(label, false);
	return label;
}

static void _create_status_bar(lv_obj_t *header)
{
	status_bar.bar_bg = header;
	lv_obj_t *zephyr = exo_ui_compact_action(header, 8, 1, 170, 30, "Zephyr", _exo_drawer_open);
	_exo_vector_create(zephyr, EXV_BRAND_ZEPHYR, 6, 3, 24, 24);
	_exo_vector_create(zephyr, EXV_CHEVRON_DOWN, 144, 5, 20, 20);
	/* Fixed-width telemetry slots avoid jumping when digits change. */
	/* WLAN is an offline candidate; BT and browser IPMI have no live
	 * provider here. Neither a saved profile nor USB readiness is login. */
	_exo_vector_create(header, EXV_WIFI_OFF, 356, 6, EXD_ICON_STATUS, EXD_ICON_STATUS);
	_exo_status_label(header, 380, 58, "--");
	_exo_vector_create(header, EXV_BLUETOOTH, 442, 6, EXD_ICON_STATUS, EXD_ICON_STATUS);
	_exo_status_label(header, 466, 28, "?");
	_exo_vector_create(header, EXV_USB, 498, 6, EXD_ICON_STATUS, EXD_ICON_STATUS);
	exo_status_links = _exo_status_label(header, 522, 122, "USB: ?");
	_exo_vector_create(header, EXV_IPMI, 648, 6, EXD_ICON_STATUS, EXD_ICON_STATUS);
	_exo_status_label(header, 672, 52, "?");
	status_bar.time_temp = _exo_status_label(header, 728, 168, "--:--");
	status_bar.battery_more = _exo_status_label(header, 900, 196, "-- mA (-- mV)");
	status_bar.battery = _exo_status_label(header, 1100, 168, "--%");
	_exo_status_update_links();
	status_bar.temp_symbol = NULL;
	status_bar.temp_degrees = NULL;

	lv_obj_t *btn_mid = exo_ui_compact_action(header, 186, 2, 166, 28,
	                                        "Save Options", _save_options_action);
	status_bar.mid = btn_mid;
	lv_obj_set_opa_scale_enable(btn_mid, true);
	lv_obj_set_opa_scale(btn_mid, LV_OPA_0);
	lv_obj_set_click(btn_mid, false);
}

static lv_res_t _create_mbox_save_changes_action(lv_obj_t *btns, const char * txt)
{
	int btn_idx = lv_btnm_get_pressed(btns);

	nyx_mbox_action(btns, txt);

	if (!btn_idx)
		_save_options_action(NULL);
	else if (btn_idx == 1)
		exo_setup_discard_changes();

	return LV_RES_INV;
}

void nyx_check_ini_changes()
{
	if (nyx_options_get_ini_changes_made() || exo_interface_dirty())
	{
		static const char * mbox_btn_map[] = { "Save", "Discard", "Keep editing", "" };
		lv_obj_t * mbox = exo_modal_create(LV_HOR_RES / 9 * 5);

		lv_mbox_set_text(mbox,
			"#FF8000 Exoboot configuration#\n\n"
			"You changed the configuration!\n\n"
			"Save, discard, or retain your pending changes?");

		lv_mbox_add_btns(mbox, mbox_btn_map, _create_mbox_save_changes_action);
		exo_modal_present(mbox);

	}
}

static lv_res_t _show_hide_save_button(lv_obj_t *tv, uint16_t tab_idx)
{
	(void)tv;
	exo_shared_nav_observe_legacy(tab_idx);
	_exo_nav_highlight(tab_idx);
	/* Every actual leaf transition updates the root selection, including
	 * direct routes that did not pass through the middle-list press handler. */
	if (tab_idx < EXO_LEGACY_COUNT)
		_exo_root_select(exo_root_for_page(tab_idx), tab_idx);
	if (tab_idx == EXO_ROOT_HOME) _exo_home_render();
	if (tab_idx == EXO_ROOT_CONNECTIONS) _exo_link_render();
	if (tab_idx == EXO_PAGE_SETUP) // Options.
	{
		lv_btn_set_action(status_bar.mid, LV_BTN_ACTION_CLICK, _save_options_action);
		lv_obj_set_opa_scale(status_bar.mid, LV_OPA_COVER);
		lv_obj_set_click(status_bar.mid, true);
	}
	else
	{
		lv_obj_set_opa_scale(status_bar.mid, LV_OPA_0);
		lv_obj_set_click(status_bar.mid, false);
	}

	if (tab_idx != EXO_PAGE_SETUP)
		nyx_check_ini_changes();

	return LV_RES_OK;
}

static void _nyx_set_default_styles(lv_theme_t * th)
{
	lv_style_copy(&mbox_darken, &lv_style_plain);
	mbox_darken.body.main_color = LV_COLOR_BLACK;
	mbox_darken.body.grad_color = mbox_darken.body.main_color;
	mbox_darken.body.opa = LV_OPA_30;

	lv_style_copy(&hint_small_style, th->label.hint);
	hint_small_style.text.letter_space = 1;
	hint_small_style.text.font = &interui_20;

	lv_style_copy(&hint_small_style_white, th->label.prim);
	hint_small_style_white.text.letter_space = 1;
	hint_small_style_white.text.font = &interui_20;

	lv_style_copy(&monospace_text, &lv_style_plain);
	monospace_text.body.main_color = COLOR_HOS_BG_DARKER;
	monospace_text.body.grad_color = COLOR_HOS_BG_DARKER;
	monospace_text.body.border.color = COLOR_HOS_BG_DARKER;
	monospace_text.body.border.width = 0;
	monospace_text.body.opa = LV_OPA_TRANSP;
	monospace_text.text.color = LV_COLOR_HEX(0xD8D8D8);
	monospace_text.text.font = &ubuntu_mono;
	monospace_text.text.letter_space = 0;
	monospace_text.text.line_space = 0;

	lv_style_copy(&btn_transp_rel, th->btn.rel);
	btn_transp_rel.body.main_color = LV_COLOR_HEX(0x444444);
	btn_transp_rel.body.grad_color = btn_transp_rel.body.main_color;
	btn_transp_rel.body.shadow.color = LV_COLOR_HEX(0x0F0F0F);
	btn_transp_rel.body.opa = LV_OPA_50;

	lv_style_copy(&btn_transp_pr, th->btn.pr);
	btn_transp_pr.body.main_color = LV_COLOR_HEX(0x888888);
	btn_transp_pr.body.grad_color = btn_transp_pr.body.main_color;
	btn_transp_pr.body.shadow.color = LV_COLOR_HEX(0x0F0F0F);
	btn_transp_pr.body.opa = LV_OPA_50;

	lv_style_copy(&btn_transp_tgl_rel, th->btn.tgl_rel);
	btn_transp_tgl_rel.body.main_color = LV_COLOR_HEX(0x444444);
	btn_transp_tgl_rel.body.grad_color = btn_transp_tgl_rel.body.main_color;
	btn_transp_tgl_rel.body.shadow.color = LV_COLOR_HEX(0x0F0F0F);
	btn_transp_tgl_rel.body.opa = LV_OPA_50;

	lv_style_copy(&btn_transp_tgl_pr, th->btn.tgl_pr);
	btn_transp_tgl_pr.body.main_color = LV_COLOR_HEX(0x888888);
	btn_transp_tgl_pr.body.grad_color = btn_transp_tgl_pr.body.main_color;
	btn_transp_tgl_pr.body.shadow.color = LV_COLOR_HEX(0x0F0F0F);
	btn_transp_tgl_pr.body.opa = LV_OPA_50;

	lv_style_copy(&btn_transp_ina, th->btn.ina);
	btn_transp_ina.body.main_color = LV_COLOR_HEX(0x292929);
	btn_transp_ina.body.grad_color = btn_transp_ina.body.main_color;
	btn_transp_ina.body.border.color = LV_COLOR_HEX(0x444444);
	btn_transp_ina.body.shadow.color = LV_COLOR_HEX(0x0F0F0F);
	btn_transp_ina.body.opa = LV_OPA_50;

	lv_style_copy(&ddlist_transp_bg, th->ddlist.bg);
	ddlist_transp_bg.body.main_color = LV_COLOR_HEX(0x2D2D2D);
	ddlist_transp_bg.body.grad_color = ddlist_transp_bg.body.main_color;
	ddlist_transp_bg.body.opa = 180; // 70.6%.

	lv_style_copy(&ddlist_transp_sel, th->ddlist.sel);
	ddlist_transp_sel.body.main_color = LV_COLOR_HEX(0x4D4D4D);
	ddlist_transp_sel.body.grad_color = ddlist_transp_sel.body.main_color;
	ddlist_transp_sel.body.opa = 180; // 70.6%.

	lv_style_copy(&tabview_btn_pr, th->tabview.btn.pr);
	tabview_btn_pr.body.main_color = LV_COLOR_HEX(0xFFFFFF);
	tabview_btn_pr.body.grad_color = tabview_btn_pr.body.main_color;
	tabview_btn_pr.body.opa = 35; // 13.7%.

	lv_style_copy(&tabview_btn_tgl_pr, th->tabview.btn.tgl_pr);
	tabview_btn_tgl_pr.body.main_color = LV_COLOR_HEX(0xFFFFFF);
	tabview_btn_tgl_pr.body.grad_color = tabview_btn_tgl_pr.body.main_color;
	tabview_btn_tgl_pr.body.opa = 35; // 13.7%.

	lv_color_t tmp_color = COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);
	if (!text_color) text_color = malloc(32);
	if (text_color) s_printf(text_color, "#%06X", (u32)(tmp_color.full & 0xFFFFFF));
}

static void _exo_interface_apply_theme(const exui_theme_values *values)
{
	int detail_x[EXO_DETAIL_LIMIT],detail_y[EXO_DETAIL_LIMIT];
	for (unsigned i=0;i<exo_detail_count;i++) {
		lv_obj_t *scroll=lv_page_get_scrl(lv_win_get_content(exo_details[i].win));
		detail_x[i]=lv_obj_get_x(scroll);detail_y[i]=lv_obj_get_y(scroll);
	}
	exo_shared_nav_scroll(0,0);
	lv_theme_hekate_set_interface_palette(values->value);
	lv_theme_t *theme=lv_theme_hekate_init(values->value[EXUI_THEME_LEGACY_BG],
		values->value[EXUI_THEME_LEGACY_HUE],NULL);
	_nyx_set_default_styles(theme);
	for (unsigned i=0;i<exo_theme_style_count;i++) _exo_theme_style_apply(i);
	hint_small_style.text.color=LV_COLOR_HEX(values->value[EXUI_THEME_MUTED]);
	hint_small_style_white.text.color=LV_COLOR_HEX(values->value[EXUI_THEME_TEXT]);
	monospace_text.text.color=LV_COLOR_HEX(values->value[EXUI_THEME_TEXT]);
	if (text_color) s_printf(text_color,"#%06X",(unsigned)values->value[EXUI_THEME_ACCENT]);
	lv_obj_report_style_mod(NULL);
	exo_shared_nav_palette_changed();
	if (exo_shared_nav_active()) for (unsigned i=0;i<exo_detail_count;i++) {
		lv_obj_t *content=lv_win_get_content(exo_details[i].win);
		lv_page_set_scrl_width(content,EXO_VIEW_W);
		lv_obj_set_pos(lv_page_get_scrl(content),detail_x[i],detail_y[i]);
	}
}

lv_task_t *task_bpmp_clock;
void first_time_bpmp_clock(void *param)
{
	// Remove task.
	lv_task_del(task_bpmp_clock);

	// Max clock seems fine. Save it.
	n_cfg.bpmp_clock = 1;
	create_nyx_config_entry(false);
}

static void _exo_shared_show_legacy(unsigned page)
{
	if (exo_tabview) lv_tabview_set_tab_act(exo_tabview, page, false);
}

static void _nyx_main_menu(lv_theme_t * th)
{
	if (exo_drawer.scrim) _exo_drawer_close(NULL);
	exv_cache_clear(&exo_vector_cache);
	exv_cache_init(&exo_vector_cache, 384u * 1024u);
	static lv_style_t no_padding;
	lv_style_copy(&no_padding, &lv_style_transp);
	no_padding.body.padding.hor = 0;

	// Initialize global styles.
	_nyx_set_default_styles(th);

	// Create screen container.
	lv_obj_t *scr = lv_cont_create(NULL, NULL);
	lv_scr_load(scr);
	lv_cont_set_style(scr, th->bg);

	// Create base background and add a custom one if exists.
	lv_obj_t *cnr = lv_cont_create(scr, NULL);
	static lv_style_t base_bg_style;
	lv_style_copy(&base_bg_style, &lv_style_plain_color);
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		base_bg_style.body.main_color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_BASE) : EXO_BASE);
	else
		base_bg_style.body.main_color = th->bg->body.main_color;
	base_bg_style.body.grad_color = base_bg_style.body.main_color;
	_exo_theme_style(&base_bg_style,EXUI_THEME_BASE,NO_THEME_ROLE,NO_THEME_ROLE);
	lv_cont_set_style(cnr, &base_bg_style);
	lv_obj_set_size(cnr, LV_HOR_RES, LV_VER_RES);
	if (hekate_bg)
	{
		lv_obj_t *img = lv_img_create(cnr, NULL);
		lv_img_set_src(img, hekate_bg);
	}

	// Hide the legacy horizontal tab strip; the vertical router owns navigation.
	lv_obj_t *tv = lv_tabview_create(scr, NULL);
	exo_tabview = tv;
	memset(exo_nav, 0, sizeof(exo_nav));
	memset(exo_nav_icon, 0, sizeof(exo_nav_icon));
	memset(exo_nav_text, 0, sizeof(exo_nav_text));
	memset(exo_root_rows, 0, sizeof(exo_root_rows));
	memset(exo_root_last, 0, sizeof(exo_root_last));
	memset(exo_root_inspector, 0, sizeof(exo_root_inspector));
	lv_tabview_set_style(tv, LV_TABVIEW_STYLE_BG, &base_bg_style);
	lv_tabview_set_sliding(tv, false);
	lv_tabview_set_btns_hidden(tv, true);
	lv_obj_set_size(tv, EXO_VIEW_W, EXO_VIEW_H);
	lv_obj_set_pos(tv, EXO_RAIL_W, EXO_HEADER_H);

	// Add all tabs content.
	char version[32];
	char rel = (nyx_str->version >> 24) & 0xFF;
	s_printf(version, "Exoboot %s%d.%d.%d%c%c",
			 rel ? "v" : "", nyx_str->version & 0xFF, (nyx_str->version >> 8) & 0xFF, (nyx_str->version >> 16) & 0xFF, rel > 'a' ? rel : 0,
			 (nyx_str->info_ex.rsvd_flags & RSVD_FLAG_DRAM_8GB) ? '*' : 0);
	lv_obj_t *tab_about = lv_tabview_add_tab(tv, version);

	lv_obj_t *tab_home = lv_tabview_add_tab(tv, "Boot Menu");

	lv_obj_t *tab_tools = lv_tabview_add_tab(tv, "Tools");
	lv_page_set_style(tab_tools, LV_PAGE_STYLE_BG, &no_padding);
	lv_page_set_style(tab_tools, LV_PAGE_STYLE_SCRL, &no_padding);

	lv_obj_t *tab_info = lv_tabview_add_tab(tv, "Hardware");
	lv_page_set_style(tab_info, LV_PAGE_STYLE_BG, &no_padding);
	lv_page_set_style(tab_info, LV_PAGE_STYLE_SCRL, &no_padding);

	lv_obj_t *tab_options = lv_tabview_add_tab(tv, "Setup Utility");
	lv_obj_t *tab_virtual = lv_tabview_add_tab(tv, "Virtual Platform");
	lv_obj_t *tab_usb = lv_tabview_add_tab(tv, "USB");
	lv_obj_t *tab_management = lv_tabview_add_tab(tv, "Remote Management");
	lv_obj_t *tab_maintenance = lv_tabview_add_tab(tv, "Maintenance");
	lv_obj_t *tab_diagnostics = lv_tabview_add_tab(tv, "Diagnostics");
	lv_obj_t *tab_security = lv_tabview_add_tab(tv, "Security");
	lv_obj_t *tab_power = lv_tabview_add_tab(tv, "Power");
	lv_obj_t *pages[] = { tab_about, tab_home, tab_tools, tab_info, tab_options, tab_virtual, tab_usb, tab_management,
	                     tab_maintenance, tab_diagnostics, tab_security, tab_power };
	lv_obj_t *shared_pages[EXO_PAGE_COUNT] = {0};
	for (unsigned i = 0; i < EXO_LEGACY_COUNT; i++) shared_pages[i] = pages[i];
	_Static_assert(sizeof(pages) / sizeof(pages[0]) == EXO_LEGACY_COUNT, "legacy page registry mismatch");
	for (unsigned i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i)
	{
		lv_page_set_style(pages[i], LV_PAGE_STYLE_BG, &no_padding);
		lv_page_set_style(pages[i], LV_PAGE_STYLE_SCRL, &no_padding);
	}

	_create_tab_overview(tab_about);
	_create_tab_home(th, tab_home);
	create_tab_tools(th, tab_tools);
	create_tab_info(th, tab_info);
	create_tab_options(th, tab_options);
	_create_tab_virtual_platform(tab_virtual);
	_create_tab_usb(tab_usb);
	_create_tab_management(tab_management);
	_create_tab_maintenance(tab_maintenance);
	create_tab_diagnostics(th, tab_diagnostics);
	exo_ui_row(tab_diagnostics, 0, 3, "Export EXR Frame", EXO_HELP_EXPORT "Write a screenshot to SD.", _exo_save_frame);
	create_tab_security(th, tab_security);
	_create_tab_power(tab_power);
	for (unsigned i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i)
		_exo_scroll_page(pages[i]);

	/* Append roots after the existing route IDs; the legacy tab strip is
	 * hidden. Only these five roots are exposed in the persistent sidebar. */
#define EXO_ADD_ROOT(id, name, description) do { \
		lv_obj_t *page = lv_tabview_add_tab(tv, name); \
		shared_pages[id] = page; \
		lv_page_set_style(page, LV_PAGE_STYLE_BG, &no_padding); \
		lv_page_set_style(page, LV_PAGE_STYLE_SCRL, &no_padding); \
		_exo_create_root_page(page, id, name, description, version); \
		_exo_scroll_page(page); \
	} while (0);
	EXO_ROOT_ROUTES(EXO_ADD_ROOT)
#undef EXO_ADD_ROOT
	if (!exo_interface_ready()) _exo_create_sidebar(scr);
	static lv_style_t header_style;
	lv_style_copy(&header_style, &lv_style_plain_color);
	header_style.body.main_color = (exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)) ?
		LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_CHROME) : EXO_CHROME) : th->win.header->body.main_color;
	header_style.body.grad_color = header_style.body.main_color;
	header_style.body.border.width = 0;
	header_style.body.shadow.width = 0;
	_exo_theme_style(&header_style,EXUI_THEME_CHROME,EXUI_THEME_TEXT,EXUI_THEME_BORDER);
	lv_obj_t *header = lv_cont_create(scr, NULL);
	lv_cont_set_fit(header, false, false);
	lv_cont_set_style(header, &header_style);
	lv_obj_set_size(header, EXO_SCREEN_W, EXO_HEADER_H);
	lv_obj_set_pos(header, 0, 0);
	lv_obj_set_click(header, false);
	lv_tabview_set_tab_act(tv, EXO_ROOT_HOME, false);

	// Create status bar.
	_create_status_bar(header);

	// Create tasks.
	system_tasks.task.dram_periodic_comp = lv_task_create(minerva_periodic_training, EMC_PERIODIC_TRAIN_MS, LV_TASK_PRIO_HIGHEST, NULL);
	lv_task_ready(system_tasks.task.dram_periodic_comp);

	system_tasks.task.status_bar = lv_task_create(_update_status_bar, 5000, LV_TASK_PRIO_LOW, NULL);
	lv_task_ready(system_tasks.task.status_bar);

	lv_task_create(_check_sd_card_removed, 2000, LV_TASK_PRIO_LOWEST, NULL);

	task_emmc_errors = lv_task_create(_nyx_emmc_issues_warning, 2000, LV_TASK_PRIO_LOWEST, NULL);
	lv_task_ready(task_emmc_errors);

	// Header boundary belongs to the header, not the modal overlay layer.
	lv_obj_t *line = lv_cont_create(header, NULL);
	lv_cont_set_fit(line, false, false);

	static lv_style_t line_style;
	lv_style_copy(&line_style, &lv_style_plain_color);

	line_style.body.main_color = exo_rule.body.main_color;
	line_style.body.grad_color = line_style.body.main_color;
	line_style.body.shadow.width = 0;

	_exo_theme_style(&line_style,EXUI_THEME_BORDER,NO_THEME_ROLE,NO_THEME_ROLE);
	lv_cont_set_style(line, &line_style);
	lv_obj_set_size(line, EXO_SCREEN_W, 1);
	lv_obj_set_pos(line, 0, EXO_HEADER_H - 1);
	lv_obj_set_click(line, false);

	// Option save button.
	lv_tabview_set_tab_load_action(tv, _show_hide_save_button);
	if (exo_interface_ready()) {
		const exo_shared_nav_hooks hooks = {
            _exo_shared_navigation_admit, _exo_shell_target_live, _exo_menu_icon_create, _exo_menu_icon_update,
			_exo_shared_show_legacy, exo_setup_reveal_feature, exo_theme_editor_open
		};
		if (!exo_shared_nav_attach(scr, tv, shared_pages, EXO_PAGE_COUNT, &hooks))
			_exo_create_sidebar(scr);
	}

	// Check if Nyx was launched with a function set.
	if (nyx_str->cfg & NYX_CFG_UMS)
	{
		nyx_str->cfg &= ~(NYX_CFG_UMS);
		lv_task_t *task_run_ums = lv_task_create(nyx_run_ums, LV_TASK_ONESHOT, LV_TASK_PRIO_LOWEST, (void *)&nyx_str->cfg);
		lv_task_once(task_run_ums);
	}
	else if (n_cfg.home_screen)
		_create_window_home_launch(NULL);

	if (!n_cfg.timeoffset)
	{
		lv_task_t *task_run_clock = lv_task_create(first_time_clock_edit, LV_TASK_ONESHOT, LV_TASK_PRIO_MID, NULL);
		lv_task_once(task_run_clock);
	}

	if (!n_cfg.bpmp_clock)
		task_bpmp_clock = lv_task_create(first_time_bpmp_clock, 10000, LV_TASK_PRIO_LOWEST, NULL);
}

void nyx_load_and_run()
{
	memset(&system_tasks, 0, sizeof(system_maintenance_tasks_t));

	lv_init();
	gfx_con.fillbg = 1;

	// Initialize framebuffer drawing functions.
	lv_disp_drv_t disp_drv;
	lv_disp_drv_init(&disp_drv);
	disp_drv.disp_flush = _disp_fb_flush;
	lv_disp_drv_register(&disp_drv);
	lv_refr_set_monitor_cb(_disp_refresh_complete);

	// Initialize Joy-Con.
	if (!n_cfg.jc_disable)
	{
		lv_task_t *task_jc_init_hw = lv_task_create(jc_init_hw, LV_TASK_ONESHOT, LV_TASK_PRIO_LOWEST, NULL);
		lv_task_once(task_jc_init_hw);
	}
	lv_indev_drv_t indev_drv_jc;
	lv_indev_drv_init(&indev_drv_jc);
	indev_drv_jc.type = LV_INDEV_TYPE_POINTER;
	indev_drv_jc.read = _jc_virt_mouse_read;
	memset(&jc_drv_ctx, 0, sizeof(jc_lv_driver_t));
	jc_drv_ctx.indev_jc = lv_indev_drv_register(&indev_drv_jc);
	close_btn = NULL;

	// Initialize touch.
	touch_enabled = !touch_power_on();
	lv_indev_drv_t indev_drv_touch;
	lv_indev_drv_init(&indev_drv_touch);
	indev_drv_touch.type = LV_INDEV_TYPE_POINTER;
	indev_drv_touch.read = _fts_touch_read;
	jc_drv_ctx.indev_touch = lv_indev_drv_register(&indev_drv_touch);
	touchpad.touch = false;
    lv_indev_drv_t remote_drv;
    lv_indev_drv_init(&remote_drv);
    remote_drv.type=LV_INDEV_TYPE_POINTER;
    remote_drv.read=_exo_remote_pointer_read;
    remote_pointer_indev=lv_indev_drv_register(&remote_drv);

	// Initialize temperature sensor.
	tmp451_init();

	/* Initialize the owner before any shell styles borrow its palette. */
	(void)exo_interface_init();
	const exui_theme_snapshot *initial_theme=exo_interface_theme_snapshot();
	if (initial_theme) lv_theme_hekate_set_interface_palette(initial_theme->values.value);
	exo_theme_style_count=0;
	// Set hekate theme based on chosen hue.
	lv_theme_t *th = lv_theme_hekate_init(n_cfg.theme_bg, n_cfg.theme_color, NULL);
	lv_theme_set_current(th);

	// Create main menu
	_nyx_main_menu(th);
	static lv_style_t focus_style;
	lv_style_copy(&focus_style, &lv_style_transp);
	focus_style.body.empty = 0;
	focus_style.body.opa = LV_OPA_TRANSP;
	focus_style.body.radius = 0;
	focus_style.body.border.width = EXO_UI_FOCUS_WIDTH;
	focus_style.body.border.part = LV_BORDER_FULL;
	focus_style.body.border.opa = LV_OPA_COVER;
	if ((exo_interface_ready() || EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)))
		focus_style.body.border.color = LV_COLOR_HEX(exo_interface_ready() ? exo_interface_theme_rgb(EXUI_THEME_ACCENT) : EXO_ACCENT);
	else
		focus_style.body.border.color = COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);
	focus_style.body.shadow.width = 0;
	_exo_theme_style(&focus_style,NO_THEME_ROLE,NO_THEME_ROLE,EXUI_THEME_ACCENT);
	jc_drv_ctx.focus_ring = lv_obj_create(lv_layer_top(), NULL);
	lv_obj_set_style(jc_drv_ctx.focus_ring, &focus_style);
	lv_obj_set_click(jc_drv_ctx.focus_ring, false);
	lv_obj_set_hidden(jc_drv_ctx.focus_ring, true);

	jc_drv_ctx.cursor = lv_img_create(lv_scr_act(), NULL);
	lv_img_set_src(jc_drv_ctx.cursor, &touch_cursor);
	lv_obj_set_opa_scale(jc_drv_ctx.cursor, LV_OPA_TRANSP);
	lv_obj_set_opa_scale_enable(jc_drv_ctx.cursor, true);

	// Check if sd card issues.
	if (sd_get_mode() == SD_1BIT_HS25)
	{
		lv_task_t *task_run_sd_errors = lv_task_create(_nyx_sd_card_issues_warning, LV_TASK_ONESHOT, LV_TASK_PRIO_LOWEST, NULL);
		lv_task_once(task_run_sd_errors);
	}

	exo_interface_attach_renderer(_exo_interface_apply_theme);
	exo_interface_set_write_gate(_exo_admin_interface_write_allowed);
	exo_usb_admin_set_ui(_exo_admin_route,_exo_admin_power_allowed);
	exo_usb_admin_set_telemetry(_exo_telemetry_snapshot,_exo_telemetry_history);
	exo_usb_admin_set_pcie_evidence(_exo_admin_pcie_evidence);
	exo_usb_admin_set_pcie_supplies(_exo_admin_pcie_supplies);
	exo_usb_admin_set_uphy_clock(_exo_admin_uphy_clock);
	exo_usb_admin_set_pcie_fps(_exo_admin_pcie_fps);
#ifdef EXO_R228_PROFILE7_LAB
	exo_usb_admin_set_r228(_exo_r228_can_start,_exo_r228_is_quarantined,
		_exo_r228_status,_exo_r228_read);
#endif
#ifdef EXO_R228_PROFILE14_LAB
	exo_usb_linux_direct14_assets_set_gate(_exo_ld14_assets_can_stage);
	exo_usb_admin_set_linux_direct14(_exo_linux_direct14_can_start,
		_exo_linux_direct14_is_quarantined,
		_exo_linux_direct14_status,_exo_linux_direct14_read);
#endif
	_exo_passive_load();
	// Gui loop.
	if (h_cfg.t210b01)
	{
		// Minerva not supported on T210B01 yet. Slight power saving via spinlock.
		while (true)
		{
#ifdef EXO_LD16_SD_TRIAL
            if(exo_ld16_sd_quarantined){
                manual_system_maintenance(false);
                usleep(1000);
                continue;
            }
#endif
#ifdef EXO_R228_PROFILE14_LAB
            /* A guarded mount still admits direct FatFS calls. Run only the
             * two explicit DRAM-training and thermal-maintenance tasks while
             * the stager owns or distrusts its ticket. */
            if(exo_usb_linux_direct14_assets_idle()){
                lv_task_handler();
                exo_interface_tick();
                exo_shared_nav_tick();
            }else manual_system_maintenance(false);
#else
			lv_task_handler();
            exo_interface_tick();
            exo_shared_nav_tick();
#endif
            _exo_boot_confirm_tick();
            _exo_passive_tick();
			bool tach_allowed = exo_tabview && lv_tabview_get_tab_act(exo_tabview) == EXO_ROOT_HOME;
#ifdef EXO_R228_PROFILE14_LAB
			tach_allowed = tach_allowed && exo_usb_linux_direct14_assets_idle();
#endif
			_exo_home_fan_tick(tach_allowed);
#ifdef EXO_ACTMON_DIAG_EXPERIMENTAL
			_exo_actmon_tick();
#endif
			usleep(400);
		}
	}
	else
	{
		// Alternate DRAM frequencies. Total stall < 1ms. Saves 300+ mW.
		while (true)
		{
#ifdef EXO_LD16_SD_TRIAL
            if(exo_ld16_sd_quarantined){
                manual_system_maintenance(false);
                usleep(1000);
                continue;
            }
#endif
			minerva_change_freq(FREQ_1600);  // Takes 295 us.

#ifdef EXO_R228_PROFILE14_LAB
            if(exo_usb_linux_direct14_assets_idle()){
                lv_task_handler();
                exo_interface_tick();
                exo_shared_nav_tick();
            }else manual_system_maintenance(false);
#else
			lv_task_handler();
            exo_interface_tick();
            exo_shared_nav_tick();
#endif
            _exo_boot_confirm_tick();
            _exo_passive_tick();
			bool tach_allowed = exo_tabview && lv_tabview_get_tab_act(exo_tabview) == EXO_ROOT_HOME;
#ifdef EXO_R228_PROFILE14_LAB
			tach_allowed = tach_allowed && exo_usb_linux_direct14_assets_idle();
#endif
			_exo_home_fan_tick(tach_allowed);
#ifdef EXO_ACTMON_DIAG_EXPERIMENTAL
			_exo_actmon_tick();
#endif

			minerva_change_freq(FREQ_800);   // Takes 80 us.
			usleep(125); // Min 20us.
		}
	}
}
