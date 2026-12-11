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

#include "gui.h"
#include "gui_emummc_tools.h"
#include "gui_tools.h"
#include "gui_info.h"
#include "gui_options.h"
#include <libs/lvgl/lv_themes/lv_theme_hekate.h>
#include <libs/lvgl/lvgl.h>
#include "../gfx/logos-gui.h"

#include "../config.h"
#include <libs/fatfs/ff.h>
#include "../../../exoboot/storage/fatfs_raw.h"
#include "../../../exoboot/storage/image_path.h"
#include "../../../exoboot/storage/el_torito.h"
#include "../../../exoboot/storage/qcow2_ro.h"
#include "../../../exoboot/storage/partition_inspect.h"
#include "../../../exoboot/remote/export.h"
#include "../../../exoboot/core/nyx_boot_sd.h"
#include "../../../bootloader/skrillex_route.h"

#include <exo_ui_theme.h>
#include <usb/usbd.h>

extern volatile boot_cfg_t *b_cfg;
extern volatile nyx_storage_t *nyx_str;

extern lv_res_t launch_payload(lv_obj_t *list);

static bool disp_init_done = false;
static bool do_auto_reload = false;

lv_style_t hint_small_style;
lv_style_t hint_small_style_white;
lv_style_t monospace_text;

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
// LV_INDEV_READ_PERIOD * JC_CAL_MAX_STEPS = 264 ms.
#define JC_CAL_MAX_STEPS 8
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
	lv_obj_t *focus_ring; /* Decorative only: never a pointer target. */
	u32 cursor_timeout;
	bool cursor_hidden;
	u32 console_timeout;
	u32 dpad_previous;
	u32 dpad_time;
	lv_obj_t *dpad_focus; /* Identity only; validate with live hit testing before use. */
	bool dpad_block_press;
	bool back_held;
} jc_lv_driver_t;

static jc_lv_driver_t jc_drv_ctx;

gui_status_bar_ctx status_bar;

/* EZ labels live with the firmware screen, not transient tool windows. */
static lv_obj_t *ez_temperature, *ez_battery, *ez_boot_default, *ez_boot_delay;

static void _nyx_disp_init()
{
	vic_surface_t vic_sfc;
	vic_sfc.src_buf  = NYX_FB2_ADDRESS;
	vic_sfc.dst_buf  = NYX_FB_ADDRESS;
	vic_sfc.width    = 1280;
	vic_sfc.height   = 720;
	vic_sfc.pix_fmt  = VIC_PIX_FORMAT_X8R8G8B8;
	vic_sfc.rotation = VIC_ROTATION_270;

	// Set hardware rotation via VIC.
	vic_init();
	vic_set_surface(&vic_sfc);

	// Turn off backlight to hide the transition.
	display_backlight_brightness(0, 1000);

	// Rotate and copy the first frame.
	vic_compose();
	vic_wait_idle();

	// Switch to new window configuration.
	display_init_window_a_pitch_vic();

	// Enable logging on window D.
	display_init_window_d_console();

	// Switch back the backlight.
	display_backlight_brightness(h_cfg.backlight - 20, 1000);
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

	// Rotate and copy to visible framebuffer.
	if (disp_init_done)
		vic_compose();

	// Check if display init was done. If it's the first big draw, init.
	if (!disp_init_done && ((x2 - x1 + 1) > 600))
	{
		disp_init_done = true;
		_nyx_disp_init();
	}

	lv_flush_ready();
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
static bool _exo_remote_pointer_read(lv_indev_data_t *data)
{
    u32 x=0,y=0;
    if(touchpad.touch||(u32)(get_tmr_ms()-exo_local_input_at)<200u)
        exo_usb_admin_cancel_pointer();
    int pressed=exo_usb_admin_pointer(&x,&y);
    data->point.x=x;data->point.y=y;
    data->state=pressed?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;
    return false;
}
static bool _fts_touch_read(lv_indev_data_t *data)
{
	if (!touch_enabled)
		return false;

	int res = touch_poll(&touchpad);

	// Take a screenshot if 3rd finger.
	if (touchpad.finger > 2)
	{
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

static bool _exo_dpad_move(const jc_gamepad_rpt_t *pad)
{
	u32 direction = pad->buttons & JC_BTNS_DIRECTION_PAD;
	u32 now = get_tmr_ms();
	bool changed = direction != jc_drv_ctx.dpad_previous;
	jc_drv_ctx.dpad_previous = direction;
	if (!direction || pad->a || pad->zl || pad->zr || pad->b)
		return false;
	if (!changed && (u32)(now - jc_drv_ctx.dpad_time) < 150)
		return false;
	jc_drv_ctx.dpad_time = now;
	int dx = (int)pad->right - (int)pad->left;
	int dy = (int)pad->down - (int)pad->up;
	if (dx && dy) dy = 0;
	if (!dx && !dy) return false;
	exo_focus_search_t q = {
		.x = jc_drv_ctx.pos_x, .y = jc_drv_ctx.pos_y,
		.dx = dx, .dy = dy, .score = 0x7FFFFFFF,
		.current = _exo_live_hit(jc_drv_ctx.pos_x, jc_drv_ctx.pos_y)
	};
	_exo_find_focus(lv_layer_top(), &q);
	_exo_find_focus(lv_scr_act(), &q);
	if (q.next)
	{
		jc_drv_ctx.pos_x = q.next_x;
		jc_drv_ctx.pos_y = q.next_y;
		jc_drv_ctx.dpad_focus = q.next;
	}
	else if (_exo_selectable(q.current))
	{
		/* Stop at an edge rather than jumping into a different control. */
		jc_drv_ctx.dpad_focus = q.current;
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

static bool _jc_virt_mouse_read(lv_indev_data_t *data)
{
	// Poll Joy-Con.
	jc_gamepad_rpt_t *jc_pad = joycon_poll();
    static bool virtual_last;
    jc_gamepad_rpt_t virtual_pad = {0};
    u16 axes[4];
    u32 remote_buttons=0,now=get_tmr_ms();
    bool physical_active=jc_pad&&((jc_pad->buttons&0x00ff3fffu)||
        (jc_pad->conn_l&&(jc_pad->lstick_x<0x500||jc_pad->lstick_x>0xb00||jc_pad->lstick_y<0x500||jc_pad->lstick_y>0xb00))||
        (jc_pad->conn_r&&(jc_pad->rstick_x<0x500||jc_pad->rstick_x>0xb00||jc_pad->rstick_y<0x500||jc_pad->rstick_y>0xb00)));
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
        jc_drv_ctx.dpad_block_press=false;
        jc_drv_ctx.back_held=false;
        _exo_clear_focus();
        virtual_last=false;
        data->state=LV_INDEV_STATE_REL;
        return false;
    }
    virtual_last=virtual_now;

	if (!jc_pad)
	{
		jc_drv_ctx.dpad_previous = 0;
		_exo_clear_focus();
		jc_drv_ctx.dpad_block_press = false;
		jc_drv_ctx.back_held = false;
		data->state = LV_INDEV_STATE_REL;
		return false;
	}

    if(!virtual_now&&jc_pad->buttons)exo_local_input_at=get_tmr_ms();
	// Take a screenshot if Capture button is pressed.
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

	// Calculate new cursor position.
	int old_x = jc_drv_ctx.pos_x, old_y = jc_drv_ctx.pos_y;
	if (!n_cfg.jc_force_right)
	{
		// Left stick X.
		if (jc_pad->lstick_x <= jc_drv_ctx.cx_max && jc_pad->lstick_x >= jc_drv_ctx.cx_min)
			jc_drv_ctx.pos_x += 0;
		else if (jc_pad->lstick_x > jc_drv_ctx.cx_max)
			jc_drv_ctx.pos_x += ((jc_pad->lstick_x - jc_drv_ctx.cx_max) / 30);
		else
			jc_drv_ctx.pos_x -= ((jc_drv_ctx.cx_min - jc_pad->lstick_x) / 30);

		// Left stick Y.
		if (jc_pad->lstick_y <= jc_drv_ctx.cy_max && jc_pad->lstick_y >= jc_drv_ctx.cy_min)
			jc_drv_ctx.pos_y += 0;
		else if (jc_pad->lstick_y > jc_drv_ctx.cy_max)
		{
			s16 val = (jc_pad->lstick_y - jc_drv_ctx.cy_max) / 30;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y -= val;
		}
		else
		{
			s16 val = (jc_drv_ctx.cy_min - jc_pad->lstick_y) / 30;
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
			jc_drv_ctx.pos_x += ((jc_pad->rstick_x - jc_drv_ctx.cx_max) / 30);
		else
			jc_drv_ctx.pos_x -= ((jc_drv_ctx.cx_min - jc_pad->rstick_x) / 30);

		// Right stick Y.
		if (jc_pad->rstick_y <= jc_drv_ctx.cy_max && jc_pad->rstick_y >= jc_drv_ctx.cy_min)
			jc_drv_ctx.pos_y += 0;
		else if (jc_pad->rstick_y > jc_drv_ctx.cy_max)
		{
			s16 val = (jc_pad->rstick_y - jc_drv_ctx.cy_max) / 30;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y -= val;
		}
		else
		{
			s16 val = (jc_drv_ctx.cy_min - jc_pad->rstick_y) / 30;
			// Hoag has inverted Y axis.
			if (jc_pad->sio_mode)
				val *= -1;
			jc_drv_ctx.pos_y += val;
		}
	}

	bool confirm = jc_pad->a || jc_pad->zl || jc_pad->zr;
	if (old_x != jc_drv_ctx.pos_x || old_y != jc_drv_ctx.pos_y)
	{
		if (jc_drv_ctx.dpad_focus && confirm)
		{
			/* A held confirm cannot retarget a different button. */
			jc_drv_ctx.pos_x = old_x;
			jc_drv_ctx.pos_y = old_y;
		}
		else
			_exo_clear_focus();
	}
	bool dpad_moved = _exo_dpad_move(jc_pad);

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

	// D-pad focus uses an outline; the analog stick retains its pointer.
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

	if (jc_pad->b && !jc_drv_ctx.back_held && close_btn && !confirm)
	{
		lv_obj_t *target = _exo_find_live(lv_scr_act(), close_btn);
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

	return false; // No buffering so no more data read.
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

/* Preserve the caller's layer and native parent-based close ownership.
 * The backdrop consumes pointer hits instead of forwarding them. */
lv_obj_t *exo_ui_modal_backdrop(lv_obj_t *parent)
{
	lv_obj_t *backdrop = lv_obj_create(parent, NULL);
	lv_obj_set_style(backdrop, &mbox_darken);
	lv_obj_set_pos(backdrop, 0, 0);
	lv_obj_set_size(backdrop, LV_HOR_RES, LV_VER_RES);
	lv_obj_set_click(backdrop, true);
	_exo_clear_focus();
	return backdrop;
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
		lv_obj_t *dark_bg = exo_ui_modal_backdrop(lv_scr_act());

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
	lv_obj_t *dark_bg = exo_ui_modal_backdrop(lv_scr_act());

	static const char * mbox_btn_map[] = { "\251", "\222OK", "\251", "" };
	lv_obj_t * mbox = lv_mbox_create(dark_bg, NULL);
	lv_mbox_set_recolor_text(mbox, true);

	lv_mbox_set_text(mbox,
		"#FF8000 SD Card Issues Warning#\n\n"
		"#FFDD00 The SD Card is initialized in 1-bit mode!#\n"
		"#FFDD00 This might mean detached or broken connector!#\n\n"
		"You might want to check\n#C7EA46 Console Info# -> #C7EA46 microSD#");

	lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action);
	lv_obj_set_width(mbox, LV_HOR_RES / 9 * 5);
	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);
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

lv_obj_t *nyx_create_standard_window(const char *win_title, lv_action_t close_action)
{
	static lv_style_t win_bg_style, header, idle, pressed;
	lv_theme_t *th = lv_theme_get_current();
	lv_style_copy(&win_bg_style, &lv_style_plain);
	win_bg_style.body.main_color = LV_COLOR_HEX(EXO_BASE);
	win_bg_style.body.grad_color = win_bg_style.body.main_color;
	win_bg_style.text.color = LV_COLOR_HEX(EXO_TEXT);

	/* Preserve native header metrics and button sizing. */
	lv_style_copy(&header, th->win.header);
	header.body.main_color = LV_COLOR_HEX(EXO_CHROME);
	header.body.grad_color = header.body.main_color;
	header.body.border.color = LV_COLOR_HEX(EXO_BORDER);
	header.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_style_copy(&idle, th->win.btn.rel);
	idle.text.color = LV_COLOR_HEX(EXO_ACCENT);
	lv_style_copy(&pressed, th->win.btn.pr);
	pressed.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
	pressed.body.grad_color = pressed.body.main_color;
	pressed.text.color = LV_COLOR_HEX(EXO_ACCENT);

	lv_obj_t *win = lv_win_create(lv_scr_act(), NULL);
	lv_win_set_title(win, win_title);
	lv_win_set_style(win, LV_WIN_STYLE_BG, &win_bg_style);
	lv_win_set_style(win, LV_WIN_STYLE_HEADER, &header);
	lv_win_set_style(win, LV_WIN_STYLE_BTN_REL, &idle);
	lv_win_set_style(win, LV_WIN_STYLE_BTN_PR, &pressed);
	lv_obj_set_size(win, LV_HOR_RES, LV_VER_RES);

	if (!close_action)
		close_btn = lv_win_add_btn(win, NULL, SYMBOL_CLOSE" Close", nyx_win_close_action);
	else
		close_btn = lv_win_add_btn(win, NULL, SYMBOL_CLOSE" Close", close_action);

	return win;
}

/* Native action styling: preserve fit, padding, object identity and callbacks. */
void exo_ui_style_tool_action(lv_obj_t *btn)
{
	static lv_style_t styles[5];
	static const lv_btn_style_t states[] = {
		LV_BTN_STYLE_REL, LV_BTN_STYLE_PR, LV_BTN_STYLE_TGL_REL,
		LV_BTN_STYLE_TGL_PR, LV_BTN_STYLE_INA
	};
	lv_theme_t *th = lv_theme_get_current();
	lv_style_t *sources[] = {th->btn.rel, th->btn.pr, th->btn.tgl_rel,
	                         th->btn.tgl_pr, th->btn.ina};
	for (unsigned i = 0; i < ARRAY_SIZE(states); i++)
	{
		lv_style_copy(&styles[i], sources[i]);
		bool active = i == 1 || i == 2 || i == 3;
		styles[i].body.main_color = LV_COLOR_HEX(i == 4 ? EXO_DISABLED : active ? EXO_ACTIVE : EXO_SURFACE);
		styles[i].body.grad_color = styles[i].body.main_color;
		styles[i].body.radius = 0;
		styles[i].body.empty = 0;
		styles[i].body.opa = LV_OPA_COVER;
		styles[i].body.border.color = LV_COLOR_HEX(active ? EXO_ACCENT : EXO_BORDER);
		styles[i].body.shadow.width = 0;
		styles[i].text.color = LV_COLOR_HEX(i == 4 ? EXO_MUTED : active ? EXO_ACCENT : EXO_TEXT);
		lv_btn_set_style(btn, states[i], &styles[i]);
	}
}

/* Full-width native service lists use the window's own scroll viewport.
 * Independent of the narrower sidebar page geometry. */
void exo_ui_service_page(lv_obj_t *win, const char *subtitle, unsigned rows)
{
	lv_obj_t *page = lv_win_get_content(win);
	lv_page_set_style(page, LV_PAGE_STYLE_BG, &lv_style_transp_tight);
	lv_page_set_style(page, LV_PAGE_STYLE_SCRL, &lv_style_transp_tight);
	lv_page_set_scrl_layout(page, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(page, false, false);
	lv_page_set_scrl_width(page, lv_obj_get_width(page));
	int height = 68 + rows * 84 + 16;
	if (height < lv_obj_get_height(page))
		height = lv_obj_get_height(page);
	lv_page_set_scrl_height(page, height);
	lv_obj_t *hint = lv_label_create(page, NULL);
	lv_obj_set_style(hint, &hint_small_style_white);
	lv_label_set_long_mode(hint, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(hint, lv_obj_get_width(page) - 96);
	lv_label_set_text(hint, subtitle);
	lv_obj_set_pos(hint, 48, 14);
}

static void _exo_service_place(lv_obj_t *win, lv_obj_t *btn, unsigned row)
{
	lv_obj_t *page = lv_win_get_content(win);
	lv_btn_set_fit(btn, false, false);
	lv_btn_set_layout(btn, LV_LAYOUT_OFF);
	exo_ui_style_tool_action(btn);
	lv_obj_set_size(btn, lv_obj_get_width(page) - 96, 72);
	lv_obj_set_pos(btn, 48, 68 + row * 84);
	lv_page_glue_obj(btn, true);
}

lv_obj_t *exo_ui_service_row(lv_obj_t *win, unsigned row, const char *title,
                            const char *detail, lv_action_t action)
{
	lv_obj_t *page = lv_win_get_content(win);
	lv_obj_t *btn = lv_btn_create(page, NULL);
	_exo_service_place(win, btn, row);
	if (detail)
	{
		lv_obj_t *sub = lv_label_create(btn, NULL);
		lv_obj_set_style(sub, &hint_small_style_white);
		lv_label_set_static_text(sub, detail);
		lv_obj_set_pos(sub, 20, 39);
	}
	/* Native backup callbacks read the newest child as the operation title. */
	lv_obj_t *label = lv_label_create(btn, NULL);
	lv_label_set_recolor(label, true);
	lv_label_set_static_text(label, title);
	lv_obj_set_pos(label, 20, detail ? 5 : 20);
	lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, action);
	return btn;
}

lv_obj_t *exo_ui_service_toggle(lv_obj_t *win, unsigned row, const char *title,
                               lv_action_t action)
{
	lv_obj_t *page = lv_win_get_content(win);
	lv_obj_t *btn = lv_btn_create(page, NULL);
	nyx_create_onoff_button(lv_theme_get_current(), page, btn, title, action, false);
	_exo_service_place(win, btn, row);
	lv_obj_t *state = lv_obj_get_child(btn, NULL);
	lv_obj_t *label = lv_obj_get_child(btn, state);
	lv_obj_align(label, NULL, LV_ALIGN_IN_LEFT_MID, 20, 0);
	lv_obj_align(state, NULL, LV_ALIGN_IN_RIGHT_MID, -24, 0);
	return btn;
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

static lv_res_t _exo_dialog_close(lv_obj_t *btn);

static lv_res_t _exo_reload_confirm(lv_obj_t *btn)
{
	_exo_dialog_close(btn);
	reload_nyx(NULL, false);
	return LV_RES_INV;
}

typedef struct {
	const char *label;
	lv_action_t action;
	bool disabled;
} exo_dialog_action_t;

static lv_res_t _exo_dialog_close(lv_obj_t *btn)
{
	lv_obj_t *panel = lv_obj_get_parent(btn);
	lv_obj_t *backdrop = lv_obj_get_parent(panel);
	_exo_clear_focus();
	lv_obj_del(backdrop);
	return LV_RES_INV;
}

/* The caller owns the backdrop; button actions never depend on label text.
 * Ordinary dialogs use the top layer so no status-bar action can leak through. */
static void _exo_dialog_panel(lv_obj_t *backdrop, const char *heading, const char *body,
                              bool warning, const exo_dialog_action_t *actions, unsigned count)
{
	static lv_style_t panel_style, heading_style, warning_style, text_style;
	static lv_style_t button_style, pressed_style, disabled_style;
	lv_style_copy(&panel_style, &lv_style_plain_color);
	panel_style.body.main_color = LV_COLOR_HEX(EXO_SURFACE);
	panel_style.body.grad_color = panel_style.body.main_color;
	panel_style.body.border.width = 1;
	panel_style.body.border.color = LV_COLOR_HEX(EXO_BORDER);
	panel_style.body.shadow.width = 0;
	panel_style.body.radius = 0;
	panel_style.body.padding.hor = panel_style.body.padding.ver = 0;
	panel_style.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_obj_t *panel = lv_obj_create(backdrop, NULL);
	lv_obj_set_style(panel, &panel_style);
	lv_obj_set_size(panel, 900, 340);
	lv_obj_align(panel, NULL, LV_ALIGN_CENTER, 0, 0);

	lv_style_copy(&heading_style, &hint_small_style_white);
	heading_style.text.font = &interui_30;
	heading_style.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_style_copy(&warning_style, &heading_style);
	warning_style.text.color = LV_COLOR_HEX(0xFFB44D);
	lv_obj_t *title = lv_label_create(panel, NULL);
	lv_obj_set_style(title, warning ? &warning_style : &heading_style);
	lv_label_set_text(title, heading);
	lv_obj_set_pos(title, 30, 30);
	lv_style_copy(&text_style, &hint_small_style_white);
	text_style.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_obj_t *message = lv_label_create(panel, NULL);
	lv_obj_set_style(message, &text_style);
	lv_label_set_long_mode(message, LV_LABEL_LONG_BREAK);
	lv_obj_set_width(message, 840);
	lv_label_set_text(message, body);
	lv_obj_set_pos(message, 30, 95);

	lv_style_copy(&button_style, &panel_style);
	button_style.body.main_color = LV_COLOR_HEX(EXO_CHROME);
	button_style.body.grad_color = button_style.body.main_color;
	button_style.text.font = &interui_20;
	lv_style_copy(&pressed_style, &button_style);
	pressed_style.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
	pressed_style.body.grad_color = pressed_style.body.main_color;
	pressed_style.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
	lv_style_copy(&disabled_style, &button_style);
	disabled_style.text.color = LV_COLOR_HEX(EXO_DISABLED_TEXT);
	disabled_style.body.main_color = LV_COLOR_HEX(EXO_DISABLED);
	disabled_style.body.grad_color = disabled_style.body.main_color;

	unsigned width = (840 - (count - 1) * 12) / count;
	for (unsigned i = 0; i < count; i++)
	{
		lv_obj_t *btn = lv_btn_create(panel, NULL);
		lv_btn_set_fit(btn, false, false);
		lv_btn_set_style(btn, LV_BTN_STYLE_REL, &button_style);
		lv_btn_set_style(btn, LV_BTN_STYLE_PR, &pressed_style);
		lv_btn_set_style(btn, LV_BTN_STYLE_INA, &disabled_style);
		lv_obj_set_size(btn, width, 58);
		lv_obj_set_pos(btn, 30 + i * (width + 12), 248);
		lv_obj_t *label = lv_label_create(btn, NULL);
		lv_label_set_text(label, actions[i].label);
		if (actions[i].disabled)
		{
			lv_btn_set_state(btn, LV_BTN_STATE_INA);
			lv_obj_set_click(btn, false);
		}
		else
			lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, actions[i].action);
	}
}

static lv_obj_t *exo_sd_dialog;

static lv_res_t _exo_sd_reboot(lv_obj_t *btn)
{
	(void)btn;
	power_set_state(h_cfg.rcm_patched ? POWER_OFF_REBOOT : REBOOT_RCM);
	return LV_RES_OK;
}

static lv_res_t _exo_sd_poweroff(lv_obj_t *btn)
{
	(void)btn;
	power_set_state(POWER_OFF_RESET);
	return LV_RES_OK;
}

static lv_res_t _exo_sd_ignore(lv_obj_t *btn)
{
	(void)btn;
	sd_end();
	do_auto_reload = false;
	lv_obj_del(exo_sd_dialog);
	exo_sd_dialog = NULL;
	return LV_RES_INV;
}

static void _check_sd_card_removed(void *params)
{
	(void)params;
	if (!do_auto_reload && sd_get_card_removed())
	{
		exo_sd_dialog = exo_ui_modal_backdrop(lv_layer_top());
		const exo_dialog_action_t actions[] = {
			{h_cfg.rcm_patched ? "Reboot" : "Reboot (RCM)", _exo_sd_reboot, false},
			{"Power off", _exo_sd_poweroff, false},
			{"Do not reload", _exo_sd_ignore, false}
		};
		_exo_dialog_panel(exo_sd_dialog, "SD card disconnected",
		                  "Reinsert the SD card to reload Exoboot.\n\nUse USB mass storage for host access without removing it.",
		                  true, actions, ARRAY_SIZE(actions));
		do_auto_reload = true;
	}
	if (do_auto_reload && !sd_get_card_removed())
	{
		reload_nyx(exo_sd_dialog, false);
		exo_sd_dialog = NULL;
	}
}

lv_task_t *task_emmc_errors;
static void _nyx_emmc_issues_warning(void *params)
{
	if (emmc_get_mode() < EMMC_MMC_HS400)
	{
		// Remove task.
		lv_task_del(task_emmc_errors);

		lv_obj_t *dark_bg = exo_ui_modal_backdrop(lv_scr_act());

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

static lv_res_t _exo_reboot_ofw_confirm(lv_obj_t *btn)
{
	_exo_dialog_close(btn);
	power_set_state(REBOOT_BYPASS_FUSES);
	return LV_RES_INV;
}

static lv_res_t _create_mbox_reboot_ofw(void)
{
	const exo_dialog_action_t actions[] = {
		{"Cancel", _exo_dialog_close, false}, {"Boot OFW", _exo_reboot_ofw_confirm, false}
	};
	_exo_dialog_panel(exo_ui_modal_backdrop(lv_layer_top()), "DRAM mismatch",
	                  "The real DRAM ID does not match the installed RAM. Density and rank differ.\n\nBooting OFW may degrade performance or cause crashes.",
	                  true, actions, ARRAY_SIZE(actions));
	return LV_RES_OK;
}

static bool _exo_reboot_8gb_t210(void)
{
	return !h_cfg.t210b01 && fuse_read_dramid(true) == LPDDR4_ICOSA_8GB_SAMSUNG_K4FBE3D4HM_MGXX;
}

static lv_res_t _exo_reboot_ofw(lv_obj_t *btn)
{
	bool t210_8gb_dramid = _exo_reboot_8gb_t210();
	if (t210_8gb_dramid || (!h_cfg.rcm_patched && h_cfg.autorcm_enabled))
		return LV_RES_OK;
	u8 dram_id = fuse_read_dramid(true);
	u8 dram_id_adj = fuse_read_dramid(false);
	bool unmatched_fuses = h_cfg.t210b01 && dram_id_adj == LPDDR4X_AULA_8GB_SAMSUNG_K4UBE3D4AA_MGCL && dram_id != dram_id_adj;
	_exo_dialog_close(btn);
	if (unmatched_fuses)
		_create_mbox_reboot_ofw();
	else
		power_set_state(REBOOT_BYPASS_FUSES);
	return LV_RES_INV;
}

static lv_res_t _exo_reboot_native(lv_obj_t *btn)
{
	bool t210_8gb_dramid = _exo_reboot_8gb_t210();
	_exo_dialog_close(btn);
	if (h_cfg.rcm_patched && !t210_8gb_dramid)
		power_set_state(POWER_OFF_REBOOT);
	else
		power_set_state(REBOOT_RCM);
	return LV_RES_INV;
}

static lv_res_t _exo_poweroff_confirm(lv_obj_t *btn)
{
	_exo_dialog_close(btn);
	power_set_state(POWER_OFF_RESET);
	return LV_RES_INV;
}

static lv_res_t _create_mbox_reload(lv_obj_t *btn)
{
	(void)btn;
	const exo_dialog_action_t actions[] = {
		{"Cancel", _exo_dialog_close, false}, {"Reload", _exo_reload_confirm, false}
	};
	_exo_dialog_panel(exo_ui_modal_backdrop(lv_layer_top()), "Reload Exoboot?",
	                  EXO_STORAGE_PROFILE==EXO_PROFILE_SAFE?"Safe IPL auto-update is disabled; use the matching payload.":"Restart the firmware and check bootloader/exoboot-update.bin for updates.",
	                  false, actions, ARRAY_SIZE(actions));
	return LV_RES_OK;
}

static lv_res_t _create_mbox_reboot(lv_obj_t *btn)
{
	(void)btn;
	bool t210_8gb_dramid = _exo_reboot_8gb_t210();
	bool normal = h_cfg.rcm_patched && !t210_8gb_dramid;
	const exo_dialog_action_t actions[] = {
		{"Cancel", _exo_dialog_close, false},
		{"OFW", _exo_reboot_ofw, t210_8gb_dramid || (!normal && h_cfg.autorcm_enabled)},
		{normal ? "Normal" : "RCM", _exo_reboot_native, false}
	};
	_exo_dialog_panel(exo_ui_modal_backdrop(lv_layer_top()), "Reboot console",
	                  "Choose a reboot destination. Unavailable boot modes are disabled.",
	                  false, actions, ARRAY_SIZE(actions));
	return LV_RES_OK;
}

static lv_res_t _create_mbox_poweroff(lv_obj_t *btn)
{
	(void)btn;
	const exo_dialog_action_t actions[] = {
		{"Cancel", _exo_dialog_close, false}, {"Power off", _exo_poweroff_confirm, false}
	};
	_exo_dialog_panel(exo_ui_modal_backdrop(lv_layer_top()), "Power off?",
	                  "Shut down the console.", true, actions, ARRAY_SIZE(actions));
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
	lv_page_set_scrl_layout(parent, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(parent, false, false);
	lv_obj_t * lbl_credits = lv_label_create(parent, NULL);

		lv_label_set_style(lbl_credits, &monospace_text);
	lv_label_set_recolor(lbl_credits, true);
	lv_label_set_static_text(lbl_credits,
		"#65CFFF Upstream acknowledgements#\n\n"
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

	lv_obj_set_pos(lbl_credits, EXO_UI_MARGIN, 164);
	lv_page_set_scrl_height(parent, 164 + lv_obj_get_height(lbl_credits) + 32);

	/* Product identity is separate from the upstream credit block above. */
	lv_obj_t *brand = lv_label_create(parent, NULL);
	lv_obj_set_style(brand, th->label.prim);
	lv_label_set_static_text(brand, "EXOBOOT  |  Firmware Environment");
	lv_obj_set_pos(brand, EXO_UI_MARGIN, 16);
	lv_obj_t *subtitle = lv_label_create(parent, NULL);
	lv_obj_set_style(subtitle, &hint_small_style_white);
	lv_label_set_static_text(subtitle, "OBSIDIAN  /  OPEN SOURCE FIRMWARE");
	lv_obj_set_pos(subtitle, EXO_UI_MARGIN, 54);

	char version[96];
	s_printf(version, "Frontend compatibility: %s%d.%d.%d%c",
	         NYX_VER_RL ? "v" : "", NYX_VER_MJ, NYX_VER_MN, NYX_VER_HF,
	         NYX_VER_RL > 'A' ? NYX_VER_RL : 0);
	lv_obj_t *details = lv_label_create(parent, NULL);
	lv_obj_set_style(details, &monospace_text);
	lv_label_set_text(details, version);
	lv_obj_set_pos(details, EXO_UI_MARGIN, 90);
	lv_obj_t *community = lv_label_create(parent, NULL);
	lv_obj_set_style(community, &hint_small_style_white);
	lv_label_set_static_text(community, "Community: switchbrew");
	lv_obj_set_pos(community, EXO_UI_MARGIN, 122);
}

static void _update_status_bar(void *params)
{
	static char *label = NULL;

	u16 soc_temp = 0;
	u32 batt_percent = 0;
	int charge_status = 0;
	int batt_volt = 0;
	int batt_curr = 0;
	rtc_time_t time;

	// Get sensor data.
	max77620_rtc_get_time_adjusted(&time);
	soc_temp = tmp451_get_soc_temp(false);
	bq24193_get_property(BQ24193_ChargeStatus, &charge_status);
	max17050_get_property(MAX17050_RepSOC, (int *)&batt_percent);
	max17050_get_property(MAX17050_VCELL, &batt_volt);
	max17050_get_property(MAX17050_Current, &batt_curr);

	// Enable fan if more than 41 oC.
	u32 soc_temp_dec = soc_temp >> 8;
	fan_set_from_temp(soc_temp_dec);

	if (!label)
		label = (char *)malloc(512);

	// Set time and SoC temperature.
	s_printf(label, "%02d:%02d "SYMBOL_DOT" "SYMBOL_TEMPERATURE" %02d.%d",
		time.hour, time.min, soc_temp_dec, (soc_temp & 0xFF) / 10);

	lv_label_set_text(status_bar.time_temp, label);

	lv_obj_realign(status_bar.temp_symbol);
	lv_obj_realign(status_bar.temp_degrees);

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

	lv_label_set_text(status_bar.battery, label);
	lv_obj_realign(status_bar.battery);

	// Set battery current draw and voltage.
	s_printf(label, "#%s%d", batt_curr >= 0 ? "96FF00 +" : "FF3C28 ", batt_curr / 1000);

	bool voltage_empty = batt_volt < 3200;
	s_printf(label + strlen(label), " mA# (%s%d mV%s)",
		voltage_empty ? "#FF8000 " : "", batt_volt,  voltage_empty ? " "SYMBOL_WARNING"#" : "");

	lv_label_set_text(status_bar.battery_more, label);
	lv_obj_realign(status_bar.battery_more);

	/* Reuse the existing 5-second sample; no second sensor poll or SD I/O. */
	if (ez_temperature && ez_battery && ez_boot_default && ez_boot_delay)
	{
		char value[64];
		if (soc_temp_dec <= 127 && (soc_temp & 0xFF) < 100)
		{
			s_printf(value, "%d.%d C", soc_temp_dec, (soc_temp & 0xFF) / 10);
			lv_label_set_text(ez_temperature, value);
		}
		else
			lv_label_set_text(ez_temperature, "Unavailable");
		if (batt_level <= 100 && batt_volt > 0)
		{
			s_printf(value, "%d.%d%%", batt_level, (batt_percent & 0xFF) / 26);
			lv_label_set_text(ez_battery, value);
		}
		else
			lv_label_set_text(ez_battery, "Unavailable");
		if (!h_cfg.autoboot)
			lv_label_set_static_text(ez_boot_default, "Disabled");
		else
		{
			s_printf(value, "%s / #%d", h_cfg.autoboot_list ? "Additional" : "Main", h_cfg.autoboot);
			lv_label_set_text(ez_boot_default, value);
		}
		s_printf(value, "%d s", h_cfg.bootwait);
		lv_label_set_text(ez_boot_delay, value);
	}
}

static lv_res_t _create_mbox_payloads(lv_obj_t *btn)
{
	lv_obj_t *dark_bg = exo_ui_modal_backdrop(lv_scr_act());

	static const char * mbox_btn_map[] = { "\251", "\222Cancel", "\251", "" };
	lv_obj_t *mbox = lv_mbox_create(dark_bg, NULL);
	lv_mbox_set_recolor_text(mbox, true);
	lv_obj_set_width(mbox, LV_HOR_RES * 5 / 9);

	lv_mbox_set_text(mbox, "Select a payload to launch:");

	// Create a list with all found payloads.
	//! TODO: SHould that be tabs with buttons? + Icon support?
	lv_obj_t *list = lv_list_create(mbox, NULL);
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

out_end:
	lv_mbox_add_btns(mbox, mbox_btn_map, nyx_mbox_action);

	lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
	lv_obj_set_top(mbox, true);

	return LV_RES_OK;
}
static lv_res_t _launch_more_cfg_action(lv_obj_t *btn)
{
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(btn);

	_launch_hos(ext->idx, 1);

	return LV_RES_OK;
}

static lv_res_t _win_launch_close_action(lv_obj_t *btn)
{
	lv_obj_del(lv_win_get_from_btn(btn));
	close_btn = NULL;
	return LV_RES_INV;
}

static lv_obj_t *create_window_launch(const char *win_title)
{
	return nyx_create_standard_window(win_title, _win_launch_close_action);
}

static lv_res_t _launch_action(lv_obj_t *btn)
{
	lv_btn_ext_t *ext = lv_obj_get_ext_attr(btn);

	_launch_hos(ext->idx, 0);

	return LV_RES_OK;
}

static lv_res_t logs_onoff_toggle(lv_obj_t *btn)
{
	launch_logs_enable = !launch_logs_enable;

	lv_obj_t *label_btn = lv_obj_get_child(btn, NULL);

	char label_text[64];
	strcpy(label_text, lv_label_get_text(label_btn));
	label_text[strlen(label_text) - 12] = 0;

	if (!launch_logs_enable)
	{
		strcat(label_text, "#D0D0D0 OFF#");
		lv_label_set_text(label_btn, label_text);
	}
	else
	{
		s_printf(label_text, "%s%s%s", label_text, text_color, " ON #");
		lv_label_set_text(label_btn, label_text);
	}

	return LV_RES_OK;
}


/* The same choice order and source-local indices used by native _launch_hos.
 * No icon filename or visible label can affect the selected boot entry. */
static u32 _boot_list_source(lv_obj_t *win, bool more_cfg, u32 count, u32 limit)
{
	LIST_INIT(sections);
	const char *path = more_cfg ? "bootloader/ini" : "bootloader/hekate_ipl.ini";
	if (ini_parse(&sections, path, more_cfg))
	{
		ini_free(&sections);
		return count;
	}

	static lv_style_t normal, pressed;
	lv_style_copy(&normal, lv_theme_get_current()->btn.rel);
	normal.body.main_color = LV_COLOR_HEX(EXO_SURFACE);
	normal.body.grad_color = normal.body.main_color;
	normal.body.radius = 0;
	normal.body.border.width = 1;
	normal.body.border.color = LV_COLOR_HEX(EXO_BORDER);
	normal.body.shadow.width = 0;
	normal.body.opa = LV_OPA_COVER;
	normal.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_style_copy(&pressed, &normal);
	pressed.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
	pressed.body.grad_color = pressed.body.main_color;
	pressed.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
	pressed.body.border.width = 2;

	u32 idx = 1;
	LIST_FOREACH_ENTRY(ini_sec_t, sec, &sections, link)
	{
		if (sec->type != INI_CHOICE || !sec->name || !strcmp(sec->name, "config"))
			continue;
		if (count >= limit)
			break;
		bool payload = false;
		struct skr_entry skr = {0};
		LIST_FOREACH_ENTRY(ini_kv_t, kv, &sec->kvs, link)
		{
			if (!strcmp(kv->key, "payload"))
				payload = true;
			skr_entry_add(&skr, kv->key, kv->val);
		}
		enum skr_route route = skr_entry_route(&skr);

		lv_obj_t *button = lv_btn_create(win, NULL);
		lv_btn_set_fit(button, false, false);
		lv_btn_set_layout(button, LV_LAYOUT_OFF);
		lv_btn_set_style(button, LV_BTN_STYLE_REL, &normal);
		lv_btn_set_style(button, LV_BTN_STYLE_PR, &pressed);
		lv_btn_set_style(button, LV_BTN_STYLE_INA, lv_theme_get_current()->btn.ina);
		lv_obj_set_size(button, 1160, 47);
		lv_obj_set_pos(button, 40, 12 + count * 52);
		lv_btn_ext_t *ext = lv_obj_get_ext_attr(button);
		ext->idx = idx++;
		lv_btn_set_action(button, LV_BTN_ACTION_CLICK,
		                  more_cfg ? _launch_more_cfg_action : _launch_action);
		lv_obj_t *name = lv_label_create(button, NULL);
		lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
		lv_obj_set_width(name, 790);
		lv_label_set_text(name, sec->name);
		lv_obj_align(name, NULL, LV_ALIGN_IN_LEFT_MID, 18, 0);
		lv_obj_t *source = lv_label_create(button, NULL);
		lv_label_set_static_text(source, route == SKR_INVALID ? "Invalid Skrillex entry" :
			route == SKR_PAYLOAD ? (more_cfg ? "Additional / Skrillex" : "Main / Skrillex") :
			more_cfg ? (payload ? "Additional / Payload" : "Additional / System") :
			(payload ? "Main / Payload" : "Main / System"));
		if (route == SKR_INVALID)
		{
			lv_obj_set_click(button, false);
			lv_btn_set_state(button, LV_BTN_STATE_INA);
		}
		lv_obj_align(source, NULL, LV_ALIGN_IN_RIGHT_MID, -18, 0);
		count++;
	}
	ini_free(&sections);
	return count;
}

static lv_res_t _open_boot_entries(bool more_cfg, bool combined_cfg, bool default_mode)
{
	lv_obj_t *win = create_window_launch(default_mode ? "Exoboot - Boot Manager" :
	                                    more_cfg ? "Additional Boot Entries" : "Boot Manager");
	lv_win_add_btn(win, NULL, SYMBOL_LIST" Logs #D0D0D0 OFF#", logs_onoff_toggle);
	launch_logs_enable = false;
	lv_cont_set_fit(lv_page_get_scrl(lv_win_get_content(win)), false, false);
	lv_page_set_scrl_height(lv_win_get_content(win), 572);
	u32 count = 0;
	u32 limit = n_cfg.entries_5_col ? 10 : 8;
	bool mount_failed = sd_mount();
	if (!mount_failed)
	{
		count = _boot_list_source(win, more_cfg, count, limit);
		if (combined_cfg && !more_cfg && count < limit)
			count = _boot_list_source(win, true, count, limit);
		sd_unmount();
	}
	if (!count)
	{
		lv_obj_t *error = lv_label_create(win, NULL);
		lv_label_set_static_text(error, mount_failed ? "SD mount failed." :
			"No boot entries found. Check bootloader/hekate_ipl.ini or bootloader/ini/.");
		lv_obj_set_pos(error, 40, 20);
	}
	return LV_RES_OK;
}

static lv_res_t _create_window_home_launch(lv_obj_t *btn)
{
	(void)btn;
	return _open_boot_entries(n_cfg.home_screen == 3, n_cfg.home_screen == 1, true);
}

static lv_res_t _uefi_boot_manager(lv_obj_t *btn)
{
	(void)btn;
	return _open_boot_entries(false, false, false);
}

static lv_res_t _uefi_more_entries(lv_obj_t *btn)
{
	(void)btn;
	return _open_boot_entries(true, false, false);
}

/* Keep these IDs in tab creation order: existing route and save semantics. */
enum exo_shell_route {
	EXO_ROUTE_ABOUT = 0,
	EXO_ROUTE_BOOT,
	EXO_ROUTE_TOOLS,
	EXO_ROUTE_HARDWARE,
	EXO_ROUTE_SETUP,
	EXO_ROUTE_VIRTUAL,
	EXO_ROUTE_USB,
	EXO_ROUTE_EZ,
	EXO_ROUTE_RECOVERY,
	EXO_ROUTE_STORAGE,
	EXO_ROUTE_EXIT,
    EXO_ROUTE_REMOTE,
	EXO_ROUTE_COUNT
};
static lv_obj_t *exo_tabview;
static lv_obj_t *exo_nav[EXO_ROUTE_COUNT];

/* Read-only, bounded media inventory. Never auto-boot or create files.
 * Existing emuMMC tools remain a separate native workflow. */
static lv_res_t _exo_media_inventory(int optical)
{
	lv_obj_t *win = nyx_create_standard_window(optical ? "Exoboot | ISO inventory" : "Exoboot | Virtual disk inventory", NULL);
	lv_obj_t *label = lv_label_create(win, NULL);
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
		s_printf(line, "%s  |  %d MiB file\n%s", info.fname, (u32)mib, status);
		lv_obj_t *entry = lv_label_create(win, NULL);
		lv_label_set_text(entry, line);
		lv_obj_set_pos(entry, 24, 48 + shown * 62);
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
	lv_tabview_set_tab_act(exo_tabview, EXO_ROUTE_SETUP, false);
	return LV_RES_OK;
}

static lv_res_t _uefi_tools(lv_obj_t *btn)
{
	(void)btn;
	lv_tabview_set_tab_act(exo_tabview, EXO_ROUTE_TOOLS, false);
	return LV_RES_OK;
}

static lv_res_t _uefi_storage(lv_obj_t *btn)
{
	(void)btn;
	lv_tabview_set_tab_act(exo_tabview, EXO_ROUTE_STORAGE, false);
	return LV_RES_OK;
}

static lv_res_t _uefi_hardware(lv_obj_t *btn)
{
	(void)btn;
	lv_tabview_set_tab_act(exo_tabview, EXO_ROUTE_HARDWARE, false);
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

static lv_style_t exo_normal, exo_pressed, exo_heading, exo_sub, exo_disabled;

void exo_ui_page(lv_obj_t *parent, const char *title, const char *subtitle)
{
	lv_theme_t *th = lv_theme_get_current();
	lv_page_set_scrl_layout(parent, LV_LAYOUT_OFF);
	lv_page_set_scrl_fit(parent, false, false);
	lv_page_set_scrl_height(parent, EXO_UI_CONTENT_HEIGHT);
	lv_style_copy(&exo_normal, th->btn.rel);
	exo_normal.body.main_color = LV_COLOR_HEX(EXO_SURFACE);
	exo_normal.body.grad_color = exo_normal.body.main_color;
	exo_normal.body.radius = EXO_UI_RADIUS;
	exo_normal.body.border.width = 1;
	exo_normal.body.border.color = LV_COLOR_HEX(EXO_BORDER);
	exo_normal.body.shadow.width = 0;
	exo_normal.body.opa = LV_OPA_COVER;
	exo_normal.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_style_copy(&exo_pressed, &exo_normal);
	exo_pressed.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
	exo_pressed.body.grad_color = exo_pressed.body.main_color;
	exo_pressed.body.border.width = EXO_UI_FOCUS_WIDTH;
	exo_pressed.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
	lv_style_copy(&exo_disabled, &exo_normal);
	exo_disabled.body.main_color = LV_COLOR_HEX(EXO_DISABLED);
	exo_disabled.body.grad_color = exo_disabled.body.main_color;
	exo_disabled.text.color = LV_COLOR_HEX(EXO_DISABLED_TEXT);
	lv_style_copy(&exo_heading, th->label.prim);
	exo_heading.text.color = LV_COLOR_HEX(EXO_TEXT);
	lv_style_copy(&exo_sub, &hint_small_style_white);
	exo_sub.text.color = LV_COLOR_HEX(EXO_MUTED);
	lv_obj_t *heading = lv_label_create(parent, NULL);
	lv_obj_set_style(heading, &exo_heading);
	lv_label_set_static_text(heading, title);
	lv_obj_set_pos(heading, EXO_UI_MARGIN, 16);
	lv_obj_t *hint = lv_label_create(parent, NULL);
	lv_obj_set_style(hint, &exo_sub);
	lv_label_set_static_text(hint, subtitle);
	lv_obj_set_pos(hint, EXO_UI_MARGIN, 54);
}

lv_obj_t *exo_ui_row(lv_obj_t *parent, int row, const char *label,
                    const char *description, lv_action_t action)
{
	int x = EXO_UI_MARGIN;
	int y = EXO_UI_ROW_Y + row * EXO_UI_ROW_STEP;
	lv_obj_t *button = lv_btn_create(parent, NULL);
	lv_btn_set_fit(button, false, false);
	lv_btn_set_layout(button, LV_LAYOUT_OFF);
	lv_btn_set_style(button, LV_BTN_STYLE_REL, &exo_normal);
	lv_btn_set_style(button, LV_BTN_STYLE_PR, &exo_pressed);
	lv_btn_set_style(button, LV_BTN_STYLE_TGL_REL, &exo_normal);
	lv_btn_set_style(button, LV_BTN_STYLE_TGL_PR, &exo_pressed);
	lv_btn_set_style(button, LV_BTN_STYLE_INA, &exo_disabled);
	lv_obj_set_size(button, EXO_UI_ROW_WIDTH, EXO_UI_ROW_HEIGHT);
	lv_obj_set_pos(button, x, y);
	lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);
	/* Keep the title as the newest child for native toggle callbacks. */
    lv_obj_t *cue=lv_label_create(button,NULL);
    lv_obj_set_style(cue,&exo_sub);
    lv_label_set_static_text(cue,">");
    lv_obj_align(cue,NULL,LV_ALIGN_IN_RIGHT_MID,-EXO_UI_ROW_INSET,0);
	if (description)
	{
		lv_obj_t *detail = lv_label_create(button, NULL);
		lv_obj_set_style(detail, &exo_sub);
		lv_label_set_static_text(detail, description);
		lv_obj_set_pos(detail, EXO_UI_ROW_INSET, 35);
	}
	lv_obj_t *text = lv_label_create(button, NULL);
	lv_label_set_recolor(text, true);
	lv_label_set_static_text(text, label);
	lv_obj_set_pos(text, EXO_UI_ROW_INSET, description ? 5 : 17);
	return button;
}


static void _create_tab_virtual_platform(lv_obj_t *parent)
{
	exo_ui_page(parent, "Virtual Platform",
	            "Image inspection is available. Guest execution is not qualified.");
	exo_ui_row(parent, 0, "Optical Images",
	           "Read-only ISO / El Torito inspection.", _uefi_iso);
	exo_ui_row(parent, 1, "Virtual Disks",
	           "Read-only partition and disk format inspection.", _uefi_disks);
	exo_ui_row(parent, 2, "emuMMC",
	           "Existing native emulated NAND manager.", create_win_emummc_tools);
	lv_obj_t *guest = exo_ui_row(parent, 3, "Skrillex Guest Execution",
	           "Not available in this frontend.", NULL);
	lv_obj_set_click(guest, false);
	lv_btn_set_state(guest, LV_BTN_STATE_INA);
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
extern int exo_usb_command_session(u16 vid,u16 pid,u32 *action,void (*maintenance)(bool),
                                   int (*probe)(u32 *),void (*notify)(const char *));
static lv_obj_t *exo_remote_status;
/* Read-only, explicit pilot provisioning. Normal firmware stays on the
 * hardware-accepted manual path unless the owner provisions the pilot. */
static bool exo_passive_trial,exo_passive_live,exo_mux_trial;
static u16 exo_passive_vid,exo_passive_pid;
static u32 exo_passive_last;
static const void *_exo_screen_source(void)
{
    if(!disp_init_done||do_auto_reload||!exo_passive_trial||!exo_mux_trial)return NULL;
    bpmp_mmu_maintenance(BPMP_MMU_MAINT_INVALID_WAY,false);
    return (const void*)NYX_FB2_ADDRESS;
}
static u32 _exo_admin_route(void)
{
    return exo_tabview?lv_tabview_get_tab_act(exo_tabview):0xffffffffu;
}
static bool _exo_admin_power_allowed(void)
{
    return !do_auto_reload&&!nyx_options_get_ini_changes_made();
}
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
}
static void _exo_boot_confirm_tick(void)
{
    static bool done,started;
    static u32 at;
    if(done)return;
    if(!disp_init_done||do_auto_reload){started=false;return;}
    u32 now=get_tmr_ms();
    if(!started){started=true;at=now;return;}
    if((u32)(now-at)<NB_WAIT_MS)return;
    done=true;
    struct nb_state handoff,records[2],next;
    for(unsigned i=0;i<sizeof handoff;i++){
        ((u8 *)&handoff)[i]=nyx_str->rsdv0[i];nyx_str->rsdv0[i]=0;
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
        if(exo_remote_status)lv_label_set_static_text(exo_remote_status,"Passive discovery stopped until restart.");
        return;
    }
    if(exo_passive_live){
        if((u32)(now-exo_passive_last)<4)return;
        exo_passive_last=now;
        if(!exo_usb_passive_poll()){
            exo_passive_live=false;
            if(exo_remote_status)lv_label_set_static_text(exo_remote_status,"Passive discovery: reconnecting.");
        }
        u32 action=exo_usb_admin_take_action();
        if(action){
            exo_usb_passive_quiesce();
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
            lv_label_set_static_text(exo_remote_status,exo_mux_trial?"MEAPI USB active: diagnostics and screen viewing.":"Passive discovery active (read only).");
    }
}
static int _exo_remote_probe(u32 *snapshot) { return _exo_run_r227(NULL,snapshot); }
static void _exo_remote_notify(const char *message)
{
    if(exo_remote_status) lv_label_set_text(exo_remote_status,message);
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
static void _create_tab_remote(lv_obj_t *parent)
{
    exo_ui_page(parent,"Remote Management","USB management and screen viewing. Connect only to a trusted host.");
    exo_ui_row(parent,0,"Start USB control session",
               "Allow diagnostics, staged uploads and power commands.",_exo_remote_start);
    exo_ui_row(parent,1,"Reload Exoboot","Restart the firmware locally.",_create_mbox_reload);
    exo_ui_row(parent,2,"Reboot","Restart the console locally.",_create_mbox_reboot);
    exo_ui_row(parent,3,"Power off","Shut down the console locally.",_create_mbox_poweroff);

    exo_remote_status=lv_label_create(parent,NULL);
    lv_obj_set_style(exo_remote_status,&exo_heading);
    lv_label_set_long_mode(exo_remote_status,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(exo_remote_status,EXO_UI_ROW_WIDTH);
    lv_obj_set_pos(exo_remote_status,EXO_UI_MARGIN,406);
    lv_label_set_static_text(exo_remote_status,exo_passive_trial?(exo_mux_trial?"MEAPI USB enabled: screen viewing on request.":"USB diagnostics enabled."):"USB management disabled.");
    lv_obj_t *hint=lv_label_create(parent,NULL);
    lv_obj_set_style(hint,&exo_sub);
    lv_label_set_long_mode(hint,LV_LABEL_LONG_BREAK);
    lv_obj_set_width(hint,EXO_UI_ROW_WIDTH);
    lv_obj_set_pos(hint,EXO_UI_MARGIN,496);
    lv_label_set_static_text(hint,"VOL+ and VOL- cancel an active session. Staged files are not activated automatically.");
}

static void _create_tab_usb(lv_obj_t *parent)
{
	exo_ui_page(parent, "USB Services",
	            "Native preboot USB sessions; not retained across OS handoff.");
	exo_ui_row(parent, 0, "SD Mass Storage (read-only)",
	           "Inspect files from a connected computer.", action_ums_sd_read_only);
	exo_ui_row(parent, 1, "USB Tools",
	           "Existing storage and HID services.", exo_open_usb_tools);
	exo_ui_row(parent, 2, "SD Mass Storage (read/write)",
	           "Safely eject before disconnecting.", action_ums_sd);
	lv_obj_t *runtime = exo_ui_row(parent, 3, "Persistent USB Runtime",
	           "OS handoff support is not implemented.", NULL);
	lv_obj_set_click(runtime, false);
	lv_btn_set_state(runtime, LV_BTN_STATE_INA);
}

static lv_res_t _uefi_usb(lv_obj_t *btn)
{
	(void)btn;
	lv_tabview_set_tab_act(exo_tabview, EXO_ROUTE_USB, false);
	return LV_RES_OK;
}

/* Setup shortcuts share the same native routes as the primary menu. */
lv_res_t exo_ui_open_hardware(lv_obj_t *btn) { return _uefi_hardware(btn); }
lv_res_t exo_ui_open_tools(lv_obj_t *btn) { return _uefi_tools(btn); }
lv_res_t exo_ui_open_usb(lv_obj_t *btn) { return _uefi_usb(btn); }

static void _create_tab_home(lv_theme_t *th, lv_obj_t *parent)
{
	(void)th;
	exo_ui_page(parent, "Boot Manager", "Choose a boot source.");
	exo_ui_row(parent, 0, "Configured boot entries", "Select an entry from the main configuration.", _uefi_boot_manager);
	exo_ui_row(parent, 1, "Additional boot entries", "Browse additional configuration files.", _uefi_more_entries);
	exo_ui_row(parent, 2, "Boot payload from SD", "Select a native payload manually.", _create_mbox_payloads);
}

static void _create_tab_exit(lv_obj_t *parent)
{
	exo_ui_page(parent, "Exit", "Leave the firmware or reload the interface.");
	exo_ui_row(parent, 0, "Reload Exoboot", "Restart the firmware and check its update channel.", _create_mbox_reload);
	exo_ui_row(parent, 1, "Reboot", "Restart the console.", _create_mbox_reboot);
	exo_ui_row(parent, 2, "Power off", "Shut down the console.", _create_mbox_poweroff);
}

static lv_res_t _exo_all_routes(lv_obj_t *btn)
{
	(void)btn;
	lv_tabview_set_tab_act(exo_tabview, EXO_ROUTE_BOOT, false);
	return LV_RES_OK;
}

static lv_obj_t *_exo_ez_metric(lv_obj_t *parent, int row, const char *caption,
                              const char *initial)
{
    static const char *const icons[]={SYMBOL_CHIP,SYMBOL_CIRCUIT,SYMBOL_TEMPERATURE,
                                      SYMBOL_BATTERY_3,SYMBOL_LIST,SYMBOL_CLOCK};
    static lv_style_t tile;
    lv_style_copy(&tile,&exo_normal);
    tile.body.padding.hor=tile.body.padding.ver=0;
    lv_obj_t *card=lv_obj_create(parent,NULL);
    lv_obj_set_style(card,&tile);
    lv_obj_set_size(card,EXO_UI_METRIC_WIDTH,EXO_UI_METRIC_HEIGHT);
    lv_obj_set_pos(card,EXO_UI_MARGIN+(row%3)*EXO_UI_METRIC_STEP,EXO_UI_ROW_Y+(row/3)*112);
    lv_obj_set_click(card,false);
    lv_obj_t *title=lv_label_create(card,NULL);
    lv_obj_set_style(title,&exo_sub);
    lv_label_set_static_text(title,caption);
    lv_obj_set_pos(title,14,12);
    lv_obj_t *glyph=lv_label_create(card,NULL);
    lv_obj_set_style(glyph,&exo_sub);
    lv_label_set_static_text(glyph,icons[row]);
    lv_obj_align(glyph,NULL,LV_ALIGN_IN_TOP_RIGHT,-14,12);
    lv_obj_t *value=lv_label_create(card,NULL);
    lv_obj_set_style(value,&exo_heading);
    lv_label_set_long_mode(value,LV_LABEL_LONG_DOT);
    lv_obj_set_width(value,EXO_UI_METRIC_WIDTH-28);
    lv_label_set_text(value,initial);
    lv_obj_set_pos(value,14,46);
    return value;
}


/* Recovery is a manual service page, not an independent boot path.
 * Destructive operations remain inside their existing native tools. */
static void _create_tab_recovery(lv_obj_t *parent)
{
	exo_ui_page(parent, "Recovery", "Manual recovery. No automatic storage changes.");
	exo_ui_row(parent, 0, "Hardware diagnostics", "Inspect platform, battery and storage.", _uefi_hardware);
	exo_ui_row(parent, 1, "USB SD access (read-only)", "Inspect the SD card from a connected host.", action_ums_sd_read_only);
	exo_ui_row(parent, 2, "Storage recovery", "Open backup, restore and partition tools.", _uefi_storage);
	exo_ui_row(parent, 3, "Export diagnostic frame", "Save an EXR snapshot.", _exo_save_frame);
	exo_ui_row(parent, 4, "Reload Exoboot", "Restart via the native confirmation.", _create_mbox_reload);
}

static void _create_tab_ez(lv_obj_t *parent)
{
	exo_ui_page(parent, "System overview", "EXOBOOT / Obsidian");
	_exo_ez_metric(parent, 0, "PLATFORM", h_cfg.t210b01 ? "T210B01" : "T210");
	_exo_ez_metric(parent, 1, "ARCHITECTURE", "ARM64");
	ez_temperature = _exo_ez_metric(parent, 2, "SoC temperature", "Reading...");
	ez_battery = _exo_ez_metric(parent, 3, "Battery", "Reading...");
	ez_boot_default = _exo_ez_metric(parent, 4, "Auto boot", "Reading...");
	ez_boot_delay = _exo_ez_metric(parent, 5, "Boot delay", "Reading...");
	lv_obj_t *boot = exo_ui_row(parent, 0, "Boot manager", "Select an operating system or payload.", _exo_all_routes);
	lv_obj_set_pos(boot, EXO_UI_MARGIN, 324);
	lv_obj_t *setup = exo_ui_row(parent, 0, "Setup utility", "Configure firmware settings.", _uefi_setup);
	lv_obj_set_pos(setup, EXO_UI_MARGIN, 398);
    lv_obj_t *hardware=exo_ui_row(parent,0,"Hardware diagnostics","Inspect SoC, battery and storage.",_uefi_hardware);
    lv_obj_set_pos(hardware,EXO_UI_MARGIN,472);
    lv_obj_t *storage=exo_ui_row(parent,0,"Storage management","Backup, restore and disk tools.",_uefi_storage);
    lv_obj_set_pos(storage,EXO_UI_MARGIN,546);
}

static lv_res_t _save_options_action(lv_obj_t *btn)
{
	static const char * mbox_btn_map[] = {"\251", "\222OK!", "\251", ""};
	lv_obj_t * mbox = lv_mbox_create(lv_scr_act(), NULL);
	lv_mbox_set_recolor_text(mbox, true);

	int res = sd_mount();
	if (!res)
		res = create_config_entry();

	if (!res)
		lv_mbox_set_text(mbox, "#FF8000 Exoboot Configuration#\n\n#96FF00 The configuration was saved to sd card!#");
	else
		lv_mbox_set_text(mbox, "#FF8000 Exoboot Configuration#\n\n#FFDD00 Failed to save the configuration#\n#FFDD00 to sd card!#");
	lv_mbox_add_btns(mbox, mbox_btn_map, NULL);
	lv_obj_set_top(mbox, true);

	if (!res)
		nyx_options_clear_ini_changes_made();

	sd_unmount();

	return LV_RES_OK;
}

static void _create_status_bar(lv_theme_t * th)
{
	static lv_obj_t *status_bar_bg;
	status_bar_bg = lv_cont_create(lv_layer_top(), NULL);
	status_bar.bar_bg = status_bar_bg;

	static lv_style_t status_bar_style;
	lv_style_copy(&status_bar_style, &lv_style_plain_color);
	status_bar_style.body.main_color = LV_COLOR_HEX(EXO_CHROME);
	status_bar_style.body.grad_color = status_bar_style.body.main_color;
	status_bar_style.body.opa = LV_OPA_COVER;
	status_bar_style.body.empty = 0;
	status_bar_style.body.border.width = 0;
	status_bar_style.body.shadow.width = 0;
	status_bar_style.text.color = LV_COLOR_HEX(EXO_TEXT);

	lv_obj_set_style(status_bar_bg, &status_bar_style);
	lv_obj_set_size(status_bar_bg, LV_HOR_RES, LV_DPI * 9 / 14);
	lv_obj_align(status_bar_bg, NULL, LV_ALIGN_IN_BOTTOM_LEFT, 0, 0);

	// Battery percentages.
	lv_obj_t *lbl_battery = lv_label_create(status_bar_bg, NULL);
	lv_label_set_recolor(lbl_battery, true);
	lv_label_set_text(lbl_battery, " "SYMBOL_DOT" 00.0% "SYMBOL_BATTERY_1" #FFDD00 "SYMBOL_CHARGE"#");
	lv_obj_align(lbl_battery, NULL, LV_ALIGN_IN_RIGHT_MID, -LV_DPI * 6 / 11, 0);
	status_bar.battery = lbl_battery;

	// Amperages, voltages.
	lbl_battery = lv_label_create(status_bar_bg, lbl_battery);
	lv_obj_set_style(lbl_battery, &hint_small_style_white);
	lv_label_set_text(lbl_battery, "#96FF00 +0 mA# (0 mV)");
	lv_obj_align(lbl_battery, status_bar.battery, LV_ALIGN_OUT_LEFT_MID, -LV_DPI / 25, -1);
	status_bar.battery_more = lbl_battery;

	lv_obj_t *lbl_left = lv_label_create(status_bar_bg, NULL);
	lv_label_set_text(lbl_left, SYMBOL_CLOCK" ");
	lv_obj_align(lbl_left, NULL, LV_ALIGN_IN_LEFT_MID, LV_DPI * 6 / 11, 0);

	// Time, temperature.
	lv_obj_t *lbl_time_temp = lv_label_create(status_bar_bg, NULL);
	lv_label_set_text(lbl_time_temp, "00:00 "SYMBOL_DOT" "SYMBOL_TEMPERATURE" 00.0");
	lv_obj_align(lbl_time_temp, lbl_left, LV_ALIGN_OUT_RIGHT_MID, 0, 0);
	status_bar.time_temp = lbl_time_temp;

	lbl_left = lv_label_create(status_bar_bg, NULL);
	lv_label_set_text(lbl_left, " "SYMBOL_DOT);
	lv_obj_align(lbl_left, lbl_time_temp, LV_ALIGN_OUT_RIGHT_MID, 0, -LV_DPI / 14);
	status_bar.temp_symbol = lbl_left;

	lv_obj_t *lbl_degrees = lv_label_create(status_bar_bg, NULL);
	lv_label_set_text(lbl_degrees, "C");
	lv_obj_align(lbl_degrees, lbl_left, LV_ALIGN_OUT_RIGHT_MID, LV_DPI / 50, LV_DPI / 14);
	status_bar.temp_degrees = lbl_degrees;

	// Middle button.
	//! TODO: Utilize it for more.
	lv_obj_t *btn_mid = lv_btn_create(status_bar_bg, NULL);
	lv_obj_t *lbl_mid = lv_label_create(btn_mid, NULL);
	lv_label_set_static_text(lbl_mid, "Save Options");
	lv_obj_set_size(btn_mid, LV_DPI * 17 / 8, LV_DPI / 2);
	lv_obj_align(btn_mid, NULL, LV_ALIGN_CENTER, 0, 0);
	status_bar.mid = btn_mid;
	lv_obj_set_opa_scale(btn_mid, LV_OPA_0);
	lv_obj_set_opa_scale_enable(btn_mid, true);
	lv_obj_set_click(btn_mid, false);
	lv_btn_set_action(btn_mid, LV_BTN_ACTION_CLICK, _save_options_action);
}

static lv_res_t _create_mbox_save_changes_action(lv_obj_t *btns, const char * txt)
{
	int btn_idx = lv_btnm_get_pressed(btns);

	nyx_mbox_action(btns, txt);

	if (!btn_idx)
		_save_options_action(NULL);

	return LV_RES_INV;
}

void nyx_check_ini_changes()
{
	if (nyx_options_get_ini_changes_made())
	{
		lv_obj_t *dark_bg = exo_ui_modal_backdrop(lv_scr_act());

		static const char * mbox_btn_map[] = { "\222Save", "\222Cancel", "" };
		lv_obj_t * mbox = lv_mbox_create(dark_bg, NULL);
		lv_mbox_set_recolor_text(mbox, true);

		lv_mbox_set_text(mbox,
			"#FF8000 Main configuration#\n\n"
			"You changed the configuration!\n\n"
			"Do you want to save it?");

		lv_mbox_add_btns(mbox, mbox_btn_map, _create_mbox_save_changes_action);
		lv_obj_set_width(mbox, LV_HOR_RES / 9 * 5);
		lv_obj_align(mbox, NULL, LV_ALIGN_CENTER, 0, 0);
		lv_obj_set_top(mbox, true);

		nyx_options_clear_ini_changes_made();
	}
}

static void _exo_setup_save_state(bool setup_active)
{
	if (setup_active)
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

}
 
void exo_ui_restore_setup_save(void)
{
	_exo_setup_save_state(lv_tabview_get_tab_act(exo_tabview) == EXO_ROUTE_SETUP);
}

static lv_res_t _show_hide_save_button(lv_obj_t *tv, uint16_t tab_idx)
{
	(void)tv;
	for (unsigned i = 0; i < EXO_ROUTE_COUNT; i++)
		if (exo_nav[i]) lv_btn_set_state(exo_nav[i], i == tab_idx ? LV_BTN_STATE_TGL_REL : LV_BTN_STATE_REL);
	_exo_setup_save_state(tab_idx == EXO_ROUTE_SETUP);
	nyx_check_ini_changes();
	return LV_RES_OK;
}

static void _nyx_set_default_styles(lv_theme_t * th)
{
	lv_style_copy(&mbox_darken, &lv_style_plain);
	mbox_darken.body.main_color = LV_COLOR_BLACK;
	mbox_darken.body.grad_color = mbox_darken.body.main_color;
	mbox_darken.body.opa = (LV_OPA_COVER * EXO_UI_MODAL_OPACITY) / 100;
	mbox_darken.body.empty = 0;
	mbox_darken.body.border.width = 0;
	mbox_darken.body.shadow.width = 0;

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

	lv_color_t tmp_color = th->btn.pr->text.color;
	text_color = malloc(32);
	s_printf(text_color, "#%06X", (u32)(tmp_color.full & 0xFFFFFF));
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

/* Own the shell chrome, while retaining the LVGL tab engine and its
 * geometry, load callback, and existing page layout contracts. */
static lv_res_t _exo_nav_click(lv_obj_t *btn)
{
	for (unsigned i = 0; i < EXO_ROUTE_COUNT; i++)
		if (exo_nav[i] == btn)
		{
			lv_tabview_set_tab_act(exo_tabview, i, false);
			break;
		}
	return LV_RES_OK;
}

static void _exo_create_sidebar(lv_obj_t *scr)
{
	static lv_style_t bg, idle, active;
	lv_style_copy(&bg, &lv_style_plain_color);
	bg.body.main_color = LV_COLOR_HEX(EXO_CHROME);
	bg.body.grad_color = bg.body.main_color;
	bg.body.border.width = 0;
	bg.body.shadow.width = 0;
	bg.body.padding.hor = bg.body.padding.ver = 0;
	bg.text.color = LV_COLOR_HEX(EXO_TEXT);
	bg.text.font = &interui_30;
	lv_obj_t *side = lv_obj_create(scr, NULL);
	lv_obj_set_style(side, &bg);
	lv_obj_set_size(side, EXO_UI_SIDEBAR_WIDTH, EXO_UI_CONTENT_HEIGHT);
	lv_obj_set_pos(side, 0, 0);
	lv_obj_t *brand = lv_label_create(side, NULL);
	lv_label_set_static_text(brand, "EXOBOOT");
	lv_obj_set_pos(brand, 76, 12);
    /* Same double-chevron mark as the early IPL boot screen. */
    static lv_style_t mark_style;
    lv_style_copy(&mark_style, &lv_style_plain);
    mark_style.line.color = LV_COLOR_HEX(EXO_ACCENT);
    mark_style.line.width = 7;
    static lv_point_t chevron1[] = {{0,0},{18,14},{0,28}};
    static lv_point_t chevron2[] = {{18,0},{36,14},{18,28}};
    lv_obj_t *mark1 = lv_line_create(side,NULL);
    lv_obj_t *mark2 = lv_line_create(side,NULL);
    lv_line_set_points(mark1,chevron1,3);
    lv_line_set_points(mark2,chevron2,3);
    lv_line_set_style(mark1,&mark_style);
    lv_line_set_style(mark2,&mark_style);
    lv_obj_set_pos(mark1,22,17);
    lv_obj_set_pos(mark2,22,17);
    static lv_style_t brand_sub;
    lv_style_copy(&brand_sub,&hint_small_style_white);
    brand_sub.text.color=LV_COLOR_HEX(EXO_MUTED);
    lv_obj_t *edition=lv_label_create(side,NULL);
    lv_obj_set_style(edition,&brand_sub);
    lv_label_set_static_text(edition,"OBSIDIAN / FIRMWARE");
    lv_obj_set_pos(edition,76,47);

	lv_style_copy(&idle, &bg);
	idle.body.main_color = LV_COLOR_HEX(EXO_CHROME);
	idle.body.grad_color = idle.body.main_color;
	idle.text.font = &interui_20;
	idle.text.color = LV_COLOR_HEX(EXO_MUTED);
	lv_style_copy(&active, &idle);
	active.body.main_color = LV_COLOR_HEX(EXO_ACTIVE);
	active.body.grad_color = active.body.main_color;
	active.text.color = LV_COLOR_HEX(EXO_ACCENT);
	active.body.border.width = 2;
	active.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
	static const struct { unsigned route; const char *name; const char *icon; } nav[] = {
		{EXO_ROUTE_EZ, "Overview", SYMBOL_INFO}, {EXO_ROUTE_BOOT, "Boot", SYMBOL_LIST},
		{EXO_ROUTE_SETUP, "Setup", SYMBOL_SETTINGS}, {EXO_ROUTE_HARDWARE, "Hardware", SYMBOL_CHIP},
		{EXO_ROUTE_STORAGE, "Storage", SYMBOL_DRIVE}, {EXO_ROUTE_VIRTUAL, "Virtual", SYMBOL_MODULES},
		{EXO_ROUTE_USB, "USB", SYMBOL_USB}, {EXO_ROUTE_REMOTE, "Remote", SYMBOL_CIRCUIT},
        {EXO_ROUTE_TOOLS, "Maintenance", SYMBOL_EDIT},
		{EXO_ROUTE_RECOVERY, "Recovery", SYMBOL_REFRESH}, {EXO_ROUTE_ABOUT, "About", SYMBOL_FILE_ALT},
		{EXO_ROUTE_EXIT, "Exit", SYMBOL_POWER}
	};
	for (unsigned i = 0; i < ARRAY_SIZE(nav); i++)
	{
		lv_obj_t *btn = lv_btn_create(side, NULL);
		exo_nav[nav[i].route] = btn;
		lv_btn_set_fit(btn, false, false);
		lv_btn_set_layout(btn, LV_LAYOUT_OFF);
		lv_btn_set_style(btn, LV_BTN_STYLE_REL, &idle);
		lv_btn_set_style(btn, LV_BTN_STYLE_PR, &active);
		lv_btn_set_style(btn, LV_BTN_STYLE_TGL_REL, &active);
		lv_btn_set_style(btn, LV_BTN_STYLE_TGL_PR, &active);
		lv_obj_set_size(btn, EXO_UI_SIDEBAR_WIDTH - 24, EXO_UI_NAV_HEIGHT);
		lv_obj_set_pos(btn, 12, EXO_UI_NAV_Y + i * EXO_UI_NAV_STEP);
		lv_obj_t *label = lv_label_create(btn, NULL);
		lv_label_set_static_text(label, nav[i].name);
		lv_obj_align(label, NULL, LV_ALIGN_IN_LEFT_MID, 48, 0);
        lv_obj_t *glyph=lv_label_create(btn,NULL);
        lv_label_set_static_text(glyph,nav[i].icon);
        lv_obj_align(glyph,NULL,LV_ALIGN_IN_LEFT_MID,14,0);
		lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, _exo_nav_click);
	}
	lv_btn_set_state(exo_nav[EXO_ROUTE_EZ], LV_BTN_STATE_TGL_REL);
}

static void _nyx_main_menu(lv_theme_t * th)
{
	static lv_style_t no_padding;
	lv_style_copy(&no_padding, &lv_style_transp);
	no_padding.body.padding.hor = 0;
	no_padding.body.padding.ver = 0;
	no_padding.body.padding.inner = 0;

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
	/* Keep explicitly configured backgrounds and wallpaper support. */
	base_bg_style.body.main_color = LV_COLOR_HEX(EXO_BASE);
	base_bg_style.body.grad_color = base_bg_style.body.main_color;
	lv_cont_set_style(cnr, &base_bg_style);
	lv_obj_set_size(cnr, LV_HOR_RES, LV_VER_RES);


	// Add tabview page to screen.
	lv_obj_t *tv = lv_tabview_create(scr, NULL);
	exo_tabview = tv;
	lv_tabview_set_style(tv, LV_TABVIEW_STYLE_BG, &base_bg_style);
	lv_tabview_set_btns_hidden(tv, true);
	lv_tabview_set_sliding(tv, false);
	lv_obj_set_size(tv, EXO_UI_WIDTH - EXO_UI_SIDEBAR_WIDTH, EXO_UI_CONTENT_HEIGHT);
	lv_obj_set_pos(tv, EXO_UI_SIDEBAR_WIDTH, 0);

	// Stable route IDs; the tab engine is not exposed as navigation.
	lv_obj_t *tab_about = lv_tabview_add_tab(tv, "About");
	lv_obj_t *tab_home = lv_tabview_add_tab(tv, "Boot");
	lv_obj_t *tab_tools = lv_tabview_add_tab(tv, "Tools");
	lv_obj_t *tab_info = lv_tabview_add_tab(tv, "Hardware");
	lv_obj_t *tab_options = lv_tabview_add_tab(tv, "Setup");
	lv_obj_t *tab_virtual = lv_tabview_add_tab(tv, "Virtual");
	lv_obj_t *tab_usb = lv_tabview_add_tab(tv, "USB");
	lv_obj_t *tab_ez = lv_tabview_add_tab(tv, "EZ Mode");
	lv_obj_t *tab_recovery = lv_tabview_add_tab(tv, "Recovery");
	lv_obj_t *tab_storage = lv_tabview_add_tab(tv, "Storage");
	lv_obj_t *tab_exit = lv_tabview_add_tab(tv, "Exit");
    lv_obj_t *tab_remote = lv_tabview_add_tab(tv, "Remote Management");
	lv_obj_t *pages[] = {tab_about, tab_home, tab_tools, tab_info, tab_options,
	                     tab_virtual, tab_usb, tab_ez, tab_recovery, tab_storage, tab_exit, tab_remote};
	for (unsigned i = 0; i < ARRAY_SIZE(pages); i++)
	{
		lv_page_set_style(pages[i], LV_PAGE_STYLE_BG, &no_padding);
		lv_page_set_style(pages[i], LV_PAGE_STYLE_SCRL, &no_padding);
	}

	_create_tab_about(th, tab_about);
	_create_tab_home(th, tab_home);
	create_tab_tools(th, tab_tools);
	create_tab_info(th, tab_info);
	create_tab_options(th, tab_options);
	_create_tab_virtual_platform(tab_virtual);
	_create_tab_usb(tab_usb);
	_create_tab_ez(tab_ez);
	_create_tab_recovery(tab_recovery);
	create_tab_storage(th, tab_storage);
	_create_tab_exit(tab_exit);
    _create_tab_remote(tab_remote);
	_exo_create_sidebar(scr);

	lv_tabview_set_tab_act(tv, EXO_ROUTE_EZ, false);

	// Create status bar.
	_create_status_bar(th);

	// Create tasks.
	system_tasks.task.dram_periodic_comp = lv_task_create(minerva_periodic_training, EMC_PERIODIC_TRAIN_MS, LV_TASK_PRIO_HIGHEST, NULL);
	lv_task_ready(system_tasks.task.dram_periodic_comp);

	system_tasks.task.status_bar = lv_task_create(_update_status_bar, 5000, LV_TASK_PRIO_LOW, NULL);
	lv_task_ready(system_tasks.task.status_bar);

	lv_task_create(_check_sd_card_removed, 2000, LV_TASK_PRIO_LOWEST, NULL);

	task_emmc_errors = lv_task_create(_nyx_emmc_issues_warning, 2000, LV_TASK_PRIO_LOWEST, NULL);
	lv_task_ready(task_emmc_errors);

	// Option save button.
	lv_tabview_set_tab_load_action(tv, _show_hide_save_button);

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
    lv_indev_drv_register(&remote_drv);

	// Initialize temperature sensor.
	tmp451_init();

	// Initialize the Obsidian-compatible LVGL theme; preserve custom settings.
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
	focus_style.body.border.color = LV_COLOR_HEX(EXO_ACCENT);
	focus_style.body.shadow.width = 0;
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

	exo_usb_admin_set_ui(_exo_admin_route,_exo_admin_power_allowed);
	_exo_passive_load();
    // Gui loop.
	if (h_cfg.t210b01)
	{
		// Minerva not supported on T210B01 yet. Slight power saving via spinlock.
		while (true)
		{
			lv_task_handler();
            _exo_boot_confirm_tick();
            _exo_passive_tick();
			usleep(400);
		}
	}
	else
	{
		// Alternate DRAM frequencies. Total stall < 1ms. Saves 300+ mW.
		while (true)
		{
			minerva_change_freq(FREQ_1600);  // Takes 295 us.

			lv_task_handler();
            _exo_boot_confirm_tick();
            _exo_passive_tick();

			minerva_change_freq(FREQ_800);   // Takes 80 us.
			usleep(125); // Min 20us.
		}
	}
}
