#!/usr/bin/env python3
"""Host geometry/contrast checks and actual boot-logo C framebuffer regression.
No LVGL font rendering, physical panel rotation or hardware qualification.
"""
from collections import Counter
from hashlib import sha256
from pathlib import Path
import itertools
import os
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FRONT = ROOT / "nyx/nyx_gui/frontend"
TOKENS = {name: int(value, 0) for name, value in re.findall(
    r"^#define\s+(EXO_\w+)\s+(0x[0-9A-Fa-f]+|\d+)u?\s*$",
    (ROOT / "bdk/exo_ui_theme.h").read_text(), re.M)}
GUI = (FRONT / "gui.c").read_text()
GOLDEN = {
    "static": "8b9e5264ff943abe96d95f0ff4d8013bf43e80be0768c75c0fd3ff9f2dfc932e",
    "full": "bb98b5326a7b1b3ec24de7218b57add020fb04dcf3e9be47c07846a62baa7496",
    "cancel": "684f1adfd2abada8afd0735aac9495eb4d643a225f705dc4743bc8017c4f1ee6",
}


def function(source, name):
    return source.split(name + "(", 1)[1].split("\n}\n", 1)[0]


def tok(name):
    return TOKENS["EXO_" + name]


def row_rect(row):
    return (tok("UI_MARGIN"), tok("UI_ROW_Y") + row * tok("UI_ROW_STEP"),
            tok("UI_ROW_WIDTH"), tok("UI_ROW_HEIGHT"))


def luminance(rgb):
    def channel(v):
        v /= 255
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return sum(channel((rgb >> shift) & 255) * weight
               for shift, weight in zip((16, 8, 0), (0.2126, 0.7152, 0.0722)))


class ObsidianGeometry(unittest.TestCase):
    def test_sidebar(self):
        body = function(GUI, "static void _exo_create_sidebar")
        entries = re.findall(r'^\s*X\((EXO_ROOT_\w+),\s*"',
                             (FRONT / 'registry/root_routes.h').read_text(), re.M)
        self.assertIn("EXO_ROOT_ROUTES(EXO_ROOT_ENTRY)", body)
        self.assertEqual(entries, ["EXO_ROOT_HOME", "EXO_ROOT_BOOT", "EXO_ROOT_DEVICE",
                                   "EXO_ROOT_CONNECTIONS", "EXO_ROOT_SETTINGS"])
        self.assertIn("lv_obj_set_size(rail, EXO_RAIL_W, EXO_VIEW_H);", body)
        self.assertIn("lv_obj_set_pos(rail, 0, EXO_HEADER_H);", body)
        self.assertIn("lv_obj_set_size(button, EXO_RAIL_W - 1, height);", body)
        self.assertIn("lv_obj_set_pos(button, 0, y);", body)
        self.assertIn("int y = EXO_HEADER_H + (int)(i * EXO_VIEW_H / EXO_ROOT_COUNT);", body)
        self.assertRegex(body, r"int height = \(int\)\(\(i \+ 1\) \* EXO_VIEW_H / EXO_ROOT_COUNT\) -\s*"
                              r"\(int\)\(i \* EXO_VIEW_H / EXO_ROOT_COUNT\);")
        # Full-height touching zones distribute remainder pixels; there must
        # be neither the old fixed-height gaps nor an uncovered bottom strip.
        viewport = {name: int(value) for name, value in re.findall(
            r"^#define\s+(EXO_\w+)\s+(\d+)\s*$",
            (FRONT / "widgets/viewport.h").read_text(), re.M)}
        header, screen, rail = (viewport[name] for name in
                                ("EXO_HEADER_H", "EXO_SCREEN_H", "EXO_RAIL_W"))
        height = screen - header
        edges = [header + i * height // len(entries) for i in range(len(entries) + 1)]
        heights = [end - start for start, end in zip(edges, edges[1:])]
        self.assertEqual(edges[0], header)
        self.assertEqual(edges[-1], screen)
        self.assertEqual(sum(heights), height)
        self.assertLessEqual(max(heights) - min(heights), 1)
        self.assertGreaterEqual(min(heights), 44)
        self.assertEqual(len(heights), 5)
        self.assertGreater(rail - 1, 0)
        self.assertIn("lv_obj_set_pos(edge, EXO_RAIL_W - 1, EXO_HEADER_H);", body)
        self.assertIn("((lv_btn_ext_t *)lv_obj_get_ext_attr(button))->idx = routes[i].page;", body)
        self.assertIn("lv_btn_set_action(button, LV_BTN_ACTION_CLICK, _exo_sidebar_route);", body)
        self.assertIn("exo_nav[routes[i].page] = button;", body)
        self.assertIn("exv_route_icons[routes[i].page]", body)
        self.assertIn("lv_label_set_static_text(label, routes[i].name);", body)
        self.assertIn("_exo_nav_highlight(EXO_ROOT_HOME);", body)

    def test_r01_root_landing_geometry(self):
        body = function(GUI, "static void _exo_create_root_page")
        self.assertIn("lv_obj_set_pos(line, 600, 96);", body)
        self.assertIn("int y = 92 + count * 84;", body)
        self.assertIn("lv_obj_set_size(row, 565, 78);", body)
        self.assertIn("_exo_menu_row_palette(&exo_root_row_normal, &exo_root_row_selected);", body)
        self.assertLessEqual(24 + 565, 600)
        self.assertLessEqual(622 + 376, 1040)
        self.assertLessEqual(92 + 3 * 84 + 80 + 1, 592)
        self.assertLessEqual(96 + 470, 592)
        home = body.split("if (root == EXO_ROOT_HOME)", 1)[1].split("unsigned count", 1)[0]
        self.assertNotIn("lv_btn_create", home)
        self.assertNotIn("lv_btn_set_action", home)
        self.assertIn("return;", home)


    def test_r02_root_inspector_selection(self):
        root = function(GUI, "static void _exo_create_root_page")
        self.assertIn("lv_btn_set_action(row, LV_BTN_ACTION_PR, _exo_root_press_preview);", root)
        self.assertIn("lv_btn_set_action(row, LV_BTN_ACTION_CLICK, _exo_sidebar_route);", root)
        self.assertIn("_exo_root_select(root, first);", root)
        preview = function(GUI, "static lv_res_t _exo_root_press_preview")
        self.assertIn("_exo_shell_target_live(row)", preview)
        self.assertIn("_exo_detail_window_target()", preview)
        self.assertNotIn("_exo_sidebar_route(", preview)
        self.assertNotIn("lv_tabview_set_tab_act(", preview)
        # Compile the actual read-only inspector implementation against
        # a minimal LVGL label model, including every route and invalid IDs.
        detail = "static const char *_exo_root_detail(" + function(GUI, "static const char *_exo_root_detail") + "\n}\n"
        select = "static void _exo_root_select(" + function(GUI, "static void _exo_root_select") + "\n}\n"
        reflow = "static void _exo_inspector_reflow(" + function(GUI, "static void _exo_inspector_reflow") + "\n}\n"
        preamble = r"""
#include <assert.h>
#include <stddef.h>
#include <string.h>
#include "registry/root_routes.h"
typedef struct { unsigned token; } lv_style_t;
typedef struct { const char *text; int x, y, height; const lv_style_t *style; } lv_obj_t;
static lv_style_t exo_root_row_normal = { 1 }, exo_root_row_selected = { 2 };
static lv_obj_t *exo_root_rows[EXO_LEGACY_COUNT];
static unsigned exo_root_last[EXO_ROOT_COUNT];
static struct { lv_obj_t *title, *summary, *details, *page, *count, *hint; } exo_root_inspector[EXO_ROOT_COUNT];
static unsigned updates, resets, style_updates;
enum { LV_BTN_STYLE_REL };
static void lv_btn_set_style(lv_obj_t *obj, int type, const lv_style_t *style)
{
    assert(obj && type == LV_BTN_STYLE_REL);
    obj->style = style;
    ++style_updates;
}
static void lv_obj_set_pos(lv_obj_t *obj, int x, int y) { obj->x=x; obj->y=y; }
static int lv_obj_get_height(lv_obj_t *obj) { return obj->height; }
static lv_obj_t *lv_page_get_scrl(lv_obj_t *page) { return page; }
static void lv_page_set_scrl_height(lv_obj_t *page, int h) { page->height=h; }
static void lv_obj_set_y(lv_obj_t *obj, int y) { obj->y=y; ++resets; }
#define USE_LV_ANIMATION 0
static void lv_label_set_text(lv_obj_t *obj, const char *text)
{
    assert(obj && text && *text);
    obj->text = text;
    obj->height = 24 + (int)strlen(text) / 20 * 24;
    ++updates;
}
"""
        harness = r"""
int main(void)
{
    static lv_obj_t rows[EXO_LEGACY_COUNT], labels[EXO_ROOT_COUNT][5], pages[EXO_ROOT_COUNT];
    for (unsigned i = 0; i < EXO_LEGACY_COUNT; ++i) exo_root_rows[i] = &rows[i];
    for (unsigned i = 1; i < EXO_ROOT_COUNT; ++i) {
        exo_root_inspector[i].title = &labels[i][0];
        exo_root_inspector[i].summary = &labels[i][1];
        exo_root_inspector[i].details = &labels[i][2];
        exo_root_inspector[i].count = &labels[i][3];
        exo_root_inspector[i].hint = &labels[i][4];
        exo_root_inspector[i].page = &pages[i];
        labels[i][3].height = labels[i][4].height = 24;
    }
#define CHECK(root, id, name, description) do { \
    unsigned slot = root - EXO_ROOT_HOME; \
    unsigned before = updates; \
    unsigned previous = exo_root_last[slot]; \
    unsigned styles_before = style_updates; \
    _exo_root_select(root, id); \
    assert(updates == before + 3); \
    assert(style_updates == styles_before + (previous ? 2u : 1u)); \
    assert(exo_root_last[slot] == id + 1); \
    assert(rows[id].style == &exo_root_row_selected); \
    if (previous) assert(rows[previous - 1].style == &exo_root_row_normal); \
    assert(!strcmp(labels[slot][0].text, name)); \
    assert(!strcmp(labels[slot][1].text, description)); \
    assert(strlen(labels[slot][2].text) > strlen(description)); \
    unsigned stable_styles = style_updates; \
    _exo_root_select(root, id); \
    assert(updates == before + 3); \
    assert(style_updates == stable_styles); \
    for (unsigned other = EXO_ROOT_HOME; other < EXO_PAGE_COUNT; ++other) { \
        if (other == root) continue; \
        _exo_root_select(other, id); \
        assert(updates == before + 3); \
        assert(style_updates == stable_styles); \
    } \
} while (0);
    EXO_CHILD_ROUTES(CHECK)
#undef CHECK
    unsigned before = updates;
    _exo_root_select(EXO_PAGE_COUNT, EXO_PAGE_BOOT);
    _exo_root_select(EXO_ROOT_BOOT, EXO_PAGE_COUNT);
    _exo_root_select(~0u, ~0u);
    assert(updates == before && before == 36 && resets == 12);
    for (unsigned i = 1; i < EXO_ROOT_COUNT; ++i) {
        for (unsigned j = 1; j < 5; ++j)
            assert(labels[i][j].y >= labels[i][j-1].y + labels[i][j-1].height);
        assert(pages[i].height >= labels[i][4].y + labels[i][4].height);
        assert(pages[i].y == 0);
    }
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as td:
            source = Path(td) / "inspector.c"
            binary = Path(td) / "inspector"
            source.write_text(preamble + detail + reflow + select + harness)
            subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                            "-Werror", "-pedantic", "-I" + str(FRONT), str(source),
                            "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_r06_independent_inspector_page(self):
        page = function(GUI, "static lv_obj_t *_exo_inspector_page")
        root = function(GUI, "static void _exo_create_root_page")
        flow = function(GUI, "static void _exo_inspector_reflow")
        self.assertIn("lv_page_create(parent, NULL)", page)
        self.assertIn("lv_obj_set_size(page, 420, EXO_VIEW_H - 108);", page)
        self.assertIn("lv_obj_set_pos(page, 610, 96);", page)
        self.assertIn("_exo_scroll_page(page);", page)
        self.assertIn("lv_page_set_scroll_propagation(page, false);", page)
        self.assertIn("_exo_root_text(inspector,", root)
        self.assertIn("lv_page_set_scrl_height(parent, lv_obj_get_height(parent));", root)
        self.assertIn("lv_page_get_scrl(page)", flow)
        self.assertIn("lv_obj_get_height(labels[i])", flow)
        self.assertIn("lv_page_set_scrl_height(page, y + 8);", flow)
        self.assertIn("lv_obj_set_y(scrl, 0);", flow)
        self.assertLessEqual(610 + 420, 1040)
        self.assertLessEqual(96 + 688 - 108, 688)

    def test_r2_management_rows(self):
        body = function(GUI, "static void _create_tab_management")
        rows = [4*int(c)+int(row) for c,row in re.findall(
            r"exo_ui_row\(parent,\s*(\d+),\s*(\d+),", body)]
        self.assertEqual(rows, [0,1])
        self.assertIn("lv_obj_set_pos(exo_remote_status,24,224);", body)
        self.assertLessEqual(150+52,224)
        self.assertLessEqual(24+980,1040)

    def test_r2_shell_geometry(self):
        row = function(GUI, "lv_obj_t *exo_ui_row")
        self.assertIn("int y = 88 + (column * 4 + row) * 62;",row)
        self.assertIn("lv_obj_set_size(button, 565, 52);",row)
        self.assertIn("lv_obj_set_size(brief, 350, 24);", row)
        self.assertIn("lv_obj_set_size(text, 350, 24);", row)
        self.assertLessEqual(12 + 350, 565 - 14 - 175)
        self.assertLessEqual(12 + 350, 565 - 14 - 74)
        self.assertIn("lv_obj_set_pos(brief, x + 12, y + 27);", row)
        self.assertIn("lv_obj_set_click(brief, false);", row)
        self.assertIn("lv_obj_set_click(detail, false);", row)
        self.assertIn("_exo_divider(parent, x, y + 56, 565);", row)
        self.assertLessEqual(27 + 24, 52)
        self.assertLess(56, 62)
        self.assertLessEqual(24+565,610)
        self.assertLessEqual(610+388,1040)
        self.assertLessEqual(88+7*62+52,592)
        self.assertIn("lv_obj_set_size(tv, EXO_VIEW_W, EXO_VIEW_H);",GUI)
        self.assertIn("lv_obj_set_pos(tv, EXO_RAIL_W, EXO_HEADER_H);",GUI)

    def test_r3_detail_viewport(self):
        detail = function(GUI, "lv_obj_t *exo_create_detail_window")
        self.assertIn("lv_obj_set_size(win, EXO_VIEW_W, EXO_VIEW_H);", detail)
        self.assertIn("lv_obj_set_pos(win, EXO_RAIL_W, EXO_HEADER_H);", detail)
        self.assertIn("lv_obj_set_signal_func(win, _exo_detail_signal);", detail)
        self.assertLessEqual(24 + 610, 650)
        self.assertLessEqual(650 + 320, 980)
        self.assertLessEqual(240 + 1040, 1280)
        self.assertEqual(32 + 688, 720)
        self.assertIn("boot_picker.win = exo_create_detail_window(", GUI)
        self.assertIn('exo_create_detail_window("Hardware - System Overview", NULL)', (FRONT / "gui_info.c").read_text())
        route = function(GUI, "static lv_res_t _exo_sidebar_route")
        admit = function(GUI, "static bool _exo_shared_navigation_admit")
        self.assertIn("if (!_exo_shared_navigation_admit()) return LV_RES_OK;", route)
        self.assertLess(route.index("_exo_shared_navigation_admit()"), route.index("lv_tabview_set_tab_act("))
        self.assertLess(admit.index("close(target);"), admit.index("if (exo_detail_count >= before) return false;"))
        self.assertIn("return !do_auto_reload;", admit)
        self.assertIn("exo_shared_nav_open_legacy(page)", route)
        main = function(GUI, "static void _nyx_main_menu")
        self.assertIn("_exo_shared_navigation_admit, _exo_shell_target_live", main)
        self.assertIn("exo_shared_nav_attach(scr, tv, shared_pages, EXO_PAGE_COUNT, &hooks)", main)
        self.assertIn("if (exo_shared_nav_active())", detail)
        self.assertIn("exui_rect area = exo_shared_nav_detail_bounds();", detail)
        self.assertIn("lv_obj_set_size(win, area.width, area.height);", detail)
        self.assertIn("lv_obj_set_pos(win, area.x, area.y);", detail)
        self.assertIn("lv_page_set_scrl_width(lv_win_get_content(win), EXO_VIEW_W);", detail)

    def test_r3b_service_viewport(self):
        tools = (FRONT / "gui_tools.c").read_text()
        emmc = (FRONT / "gui_emmc_tools.c").read_text()
        self.assertIn('exo_create_detail_window("USB / Device Services", NULL)', tools)
        self.assertIn('exo_create_detail_window("Storage / Maintenance", NULL)', tools)
        self.assertIn('exo_create_detail_window(restore ? "Storage / Restore" : "Storage / Backup", NULL)', emmc)
        self.assertIn("lv_page_set_scrl_height(content, 840);", tools)
        self.assertIn("lv_page_scroll_ver(lv_win_get_content(lv_win_get_from_btn(btn)), -304);", tools)
        self.assertLessEqual(64 + 9 * 76 + 64, 840)
        self.assertLessEqual(24 + 420, 464)
        self.assertLessEqual(464 + 500, 980)
        self.assertIn("exo_details[exo_detail_count] = (exo_detail_entry_t){0};", GUI)
        self.assertIn("_exo_find_live(detail, _exo_detail_back_target())", GUI)

    def test_r3c_diagnostic_and_emummc_viewports(self):
        info = (FRONT / "gui_info.c").read_text()
        emu = (FRONT / "gui_emummc_tools.c").read_text()
        battery = function(info, "static lv_res_t _create_window_battery_status")
        bootrom = function(info, "static lv_res_t _create_window_bootrom_info_status")
        for body in (battery, bootrom):
            self.assertIn("exo_create_detail_window(", body)
            self.assertIn("exo_detail_enable_scroll(win);", body)
            self.assertNotIn("LV_HOR_RES", body)
            self.assertIn("lv_page_set_scrl_height(content,", body)
        self.assertIn("first_height + second_height + 48", battery)
        self.assertLessEqual(20 + 460, 500)
        self.assertLessEqual(500 + 440, 980)
        self.assertIn('exo_create_detail_window("Storage / emuMMC Manager", _emummc_manager_close)', emu)
        self.assertIn("lv_obj_set_size(detail, 660, 25);", emu)
        self.assertLessEqual(300 + 660, 980)
        close = function(emu, "static lv_res_t _emummc_manager_close")
        self.assertIn("emummc_manage_window = NULL;", close)
        self.assertEqual(emu.count("if (emummc_manage_window) lv_obj_del(emummc_manage_window);"), 3)
        media = function(GUI, "static lv_res_t _exo_media_inventory")
        self.assertIn("exo_create_detail_window(", media)
        self.assertIn("exo_detail_enable_scroll(win);", media)
        self.assertLessEqual(76 + 7 * 86 + 86, 800)

    def test_r3d_remaining_hardware_details(self):
        info = (FRONT / "gui_info.c").read_text()
        for name in ("hw_info", "emmc_info", "sdcard_info"):
            body = function(info, "static lv_res_t _create_window_" + name + "_status")
            self.assertIn("exo_create_detail_window(", body)
            self.assertIn("exo_detail_enable_scroll(win);", body)
            self.assertIn("_diag_pair(", body)
            self.assertNotIn("lv_cont_create(win, NULL)", body)
            self.assertIn("lv_page_set_scrl_height(content,", body)
        self.assertLessEqual(20 + 320, 340)
        self.assertLessEqual(340 + 620, 980)
        self.assertLessEqual(20 + 940, 980)
        self.assertIn("MAX(lv_obj_get_height(label), lv_obj_get_height(value)) + 24", info)
        wafer = function(info, "static void _hw_info_wafer")
        self.assertIn("lv_img_create(parent, NULL)", wafer)
        self.assertNotIn("lv_scr_act()", wafer)
        close = function(info, "static lv_res_t _sd_info_close")
        self.assertIn("bench_sd_err_label = NULL;", close)
        self.assertIn("Additional entries omitted (diagnostic buffer limit).", info)

    def test_r3e_partition_and_theme_viewports(self):
        part = (FRONT / "gui_tools_partition_manager.c").read_text()
        options = (FRONT / "gui_options.c").read_text()
        editor = function(part, "lv_res_t create_window_partition_manager")
        theme = function(options, "static lv_res_t _create_window_nyx_colors")
        self.assertEqual(editor.count("exo_create_detail_window("), 2)
        self.assertIn("lv_obj_set_size(h1, 940, 780);", editor)
        self.assertIn("lv_page_set_scrl_height(content, action_y + 184);", editor)
        self.assertIn("LV_BTN_ACTION_CLICK, _create_mbox_partitioning_next", editor)
        self.assertLessEqual(20 + 940, 980)
        self.assertLessEqual(280 + 350, 650)
        self.assertLessEqual(708 + 48, 790)
        self.assertLessEqual(790 + 150, 940)
        self.assertIn("exo_create_detail_window(", theme)
        self.assertLessEqual(17 * 52 + 46, 940)
        self.assertLessEqual(608 + 48, 690)
        self.assertLessEqual(690 + 260, 980)
        self.assertIn("EXO_IS_DEFAULT_THEME(n_cfg.theme_bg, n_cfg.theme_color)", GUI)
        self.assertIn("base_bg_style.body.main_color = th->bg->body.main_color;", GUI)

    def test_r3f_nested_selection(self):
        emu = (FRONT / "gui_emummc_tools.c").read_text()
        body = function(emu, "static lv_res_t _create_change_emummc_window")
        self.assertIn('exo_create_detail_window("Storage / Select emuMMC"', body)
        self.assertIn("lv_obj_set_pos(h2, 500, 12);", body)
        self.assertIn("lv_obj_set_size(list_sd_based, 380, 380);", body)
        self.assertLessEqual(500 + 450, 980)
        self.assertLess(body.index("sdmmc_storage_read("), body.index("Disable emuMMC"))
        for handler in ("_save_raw_emummc_cfg_action", "_save_file_emummc_cfg_action",
                        "_save_disable_emummc_cfg_action"):
            self.assertIn(handler, body)
        self.assertIn("emummc_img = NULL;", function(emu, "static lv_res_t _action_win_change_emummc_close"))
        admit = function(GUI, "static bool _exo_shared_navigation_admit")
        self.assertIn("if (attempt >= EXO_DETAIL_LIMIT) return false;", admit)
        self.assertIn("if(!target||!_exo_selectable(target))return false;", admit)
        self.assertIn("if(_exo_live_hit((a.x1+a.x2)/2,(a.y1+a.y2)/2)!=target)return false;", admit)
        self.assertLess(admit.index("if (attempt >= EXO_DETAIL_LIMIT)"), admit.index("close(target);"))
        self.assertIn("if (exo_detail_count >= before) return false;", admit)

    def test_r3f_runtime_detail_lifecycle(self):
        stack = GUI.split("#define EXO_DETAIL_LIMIT", 1)[1].split("lv_obj_t *nyx_create_standard_window", 1)[0]
        source = "#define EXO_DETAIL_LIMIT" + stack
        source += "lv_obj_t *exo_create_detail_window(" + function(GUI, "lv_obj_t *exo_create_detail_window") + "\n}\n"
        source += "void exo_detail_restore_viewport(" + function(GUI, "void exo_detail_restore_viewport") + "\n}\n"
        source += "static bool _exo_shared_navigation_admit(" + function(GUI, "static bool _exo_shared_navigation_admit") + "\n}\n"
        source += "static lv_res_t _exo_sidebar_route(" + function(GUI, "static lv_res_t _exo_sidebar_route") + "\n}\n"
        with tempfile.TemporaryDirectory() as td:
            folder = Path(td)
            (folder / "exo_detail_under_test.inc").write_text(source)
            binary = folder / "detail-test"
            subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I" + td, str(ROOT / "tests/exoboot_detail_navigation.c"), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_r11_shared_operation_review(self):
        component = (FRONT / "widgets/exo_operation.c").read_text()
        begin = function(component, "lv_obj_t *exo_operation_begin")
        end = function(component, "void exo_operation_end")
        self.assertIn("lv_obj_set_size(win, LV_HOR_RES, LV_VER_RES);", begin)
        self.assertIn("nyx_window_toggle_buttons(win, true);", begin)
        self.assertNotIn("exo_detail_enable_scroll", begin)
        self.assertLessEqual(20 + 460, 500)
        self.assertLessEqual(500 + 460, 980)
        self.assertLessEqual(20 + 720, 760)
        self.assertIn("MAX(540, MAX(log_bottom, result_bottom) + 24)", end)
        self.assertLess(end.index("exo_detail_restore_viewport(win)"),
                        end.index("nyx_window_toggle_buttons(win, false)"))
        self.assertNotIn("lv_label_set_text", end)
        self.assertNotIn("lv_bar_set_value", end)
        for file, handlers in (("gui_emmc_tools.c", ("dump_emmc_selected", "restore_emmc_selected")),
                               ("gui_emummc_tools.c", ("dump_emummc_file", "dump_emummc_raw"))):
            source = (FRONT / file).read_text()
            for handler in handlers:
                self.assertLess(source.index("exo_operation_begin("), source.index(handler+"("))
                self.assertLess(source.index(handler+"("), source.index("exo_operation_end("))

    def test_r3_palette_is_applied(self):
        style = (FRONT / "theme/flat_rows.h").read_text()
        self.assertIn("normal->body.opa = LV_OPA_COVER;", style)
        self.assertIn("normal->body.border.width = 1;", style)
        self.assertIn("active->body.opa = LV_OPA_COVER;", style)
        self.assertIn("active->body.border.color = LV_COLOR_HEX(EXO_ACCENT);", style)
        self.assertIn("_exo_menu_row_palette(&exo_normal, &exo_pressed);", GUI)
        self.assertIn("exo_flat_row_styles(normal, active, th->btn.rel);", GUI)
        self.assertIn("active->body.border.color = COLOR_HOS_TURQUOISE_EX(n_cfg.theme_color);", GUI)
        self.assertIn('#include "../../../design/exoboot-ui-r02/generated/tokens.h"', GUI)
        sidebar = function(GUI, "static void _exo_create_sidebar")
        main = function(GUI, "static void _nyx_main_menu")
        # The ready owner supplies live roles. Before owner startup, neutral
        # themes use canonical constants and custom themes retain LVGL colors.
        shared = r"if \(\(exo_interface_ready\(\) \|\| EXO_IS_DEFAULT_THEME\(n_cfg.theme_bg, n_cfg.theme_color\)\)\)\s*"
        self.assertRegex(sidebar, shared +
            r"rail_style.body.main_color = LV_COLOR_HEX\(exo_interface_ready\(\) \? "
            r"exo_interface_theme_rgb\(EXUI_THEME_CHROME\) : EXO_CHROME\);\s*else\s*"
            r"rail_style.body.main_color = lv_theme_get_current\(\)->win.header->body.main_color;")
        self.assertRegex(main, shared +
            r"base_bg_style.body.main_color = LV_COLOR_HEX\(exo_interface_ready\(\) \? "
            r"exo_interface_theme_rgb\(EXUI_THEME_BASE\) : EXO_BASE\);\s*else\s*"
            r"base_bg_style.body.main_color = th->bg->body.main_color;")
        self.assertRegex(main,
            r"header_style.body.main_color = \(exo_interface_ready\(\) \|\| "
            r"EXO_IS_DEFAULT_THEME\(n_cfg.theme_bg, n_cfg.theme_color\)\) \?\s*"
            r"LV_COLOR_HEX\(exo_interface_ready\(\) \? exo_interface_theme_rgb\(EXUI_THEME_CHROME\) : "
            r"EXO_CHROME\) : th->win.header->body.main_color;")
        self.assertIn("_exo_theme_style(&rail_style,EXUI_THEME_CHROME,NO_THEME_ROLE,NO_THEME_ROLE);", sidebar)
        self.assertIn("_exo_theme_style(&base_bg_style,EXUI_THEME_BASE,NO_THEME_ROLE,NO_THEME_ROLE);", main)
        self.assertIn("_exo_theme_style(&header_style,EXUI_THEME_CHROME,EXUI_THEME_TEXT,EXUI_THEME_BORDER);", main)
        self.assertIn("exo_interface_attach_renderer(_exo_interface_apply_theme);", GUI)
        apply = function(GUI, "static void _exo_interface_apply_theme")
        self.assertIn("lv_theme_hekate_set_interface_palette(values->value);", apply)
        self.assertIn("_exo_theme_style_apply(i);", apply)
        self.assertLess(apply.index("_exo_theme_style_apply(i);"), apply.index("lv_obj_report_style_mod(NULL);"))
        self.assertIn("exo_shared_nav_palette_changed();", apply)
        style_apply = function(GUI, "static void _exo_theme_style_apply")
        for member in ("body.main_color", "text.color", "body.border.color"):
            self.assertIn("style->" + member + "=LV_COLOR_HEX(exo_interface_theme_rgb(role));", style_apply)

    def test_r02_shared_menu_palette(self):
        palette = function(GUI, "static void _exo_menu_row_palette")
        self.assertIn("_exo_row_palette(normal, active);", palette)
        self.assertIn("normal->body.opa = LV_OPA_TRANSP;", palette)
        self.assertIn("normal->body.border.width = 0;", palette)
        self.assertIn("active->body.border.part = LV_BORDER_LEFT;", palette)
        row = function(GUI, "lv_obj_t *exo_ui_row")
        self.assertEqual(row.count("lv_label_create(button, NULL)"), 1)
        self.assertIn("lv_label_create(parent, NULL)", row)
        self.assertIn("lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);", row)

    def test_r02_compact_control_geometry(self):
        compact = function(GUI, "lv_obj_t *exo_ui_compact_action")
        self.assertIn("lv_obj_set_size(button, width, height);", compact)
        self.assertIn("lv_obj_set_pos(button, x, y);", compact)
        self.assertIn("lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);", compact)
        self.assertIn("lv_obj_set_click(text, false);", compact)
        self.assertNotIn("_exo_divider(", compact)
        self.assertNotIn("exo_ui_row(", compact)
        source = (FRONT / "gui_options.c").read_text()
        tabs = function(source, "static void _setup_tabs_create")
        step = function(source, "static void _setup_step")
        for body in (tabs, step):
            self.assertIn("exo_ui_compact_action(", body)
            self.assertNotIn("exo_ui_row(", body)
        self.assertIn("_setup_bind_focus(button, setting);", step)
        self.assertLessEqual(480 + 48, 536)
        self.assertLessEqual(536 + 48, 24 + 565)
        select = (FRONT / "widgets/select.h").read_text()
        self.assertIn("lv_obj_set_size(value, 175, 24);", select)
        self.assertIn("lv_label_set_align(value, LV_LABEL_ALIGN_RIGHT);", select)
        self.assertIn("lv_obj_set_click(value, false);", select)

    def test_r13_visual_hierarchy(self):
        style = (FRONT / "theme/flat_rows.h").read_text()
        self.assertIn("normal->body.main_color = LV_COLOR_HEX(EXO_SURFACE);", style)
        self.assertIn("normal->body.border.part = LV_BORDER_FULL;", style)
        self.assertIn("normal->body.empty = 0;", style)
        nav = function(GUI, "static void _exo_create_sidebar")
        self.assertIn("nav_normal.body.opa = LV_OPA_TRANSP;", nav)
        self.assertIn("nav_selected.body.border.part = LV_BORDER_LEFT;", nav)
        self.assertIn("nav_selected.body.border.width = 4;", nav)
        self.assertIn("lv_obj_set_size(edge, 1, EXO_VIEW_H);", nav)
        self.assertIn("_exo_nav_highlight(EXO_ROOT_HOME);", nav)
        self.assertIn("_exo_nav_highlight(tab_idx);", GUI)
        self.assertIn("exo_heading.text.font = &interui_30;", GUI)
        self.assertIn("_exo_divider(parent, 24, 80, 980);", GUI)
        self.assertLess(80, 88)
        self.assertIn("lv_obj_set_size(header, EXO_SCREEN_W, EXO_HEADER_H);", GUI)
        self.assertIn("lv_obj_set_click(header, false);", GUI)
        row = function(GUI, "lv_obj_t *exo_ui_row")
        self.assertEqual(row.count("lv_label_create(button, NULL)"), 1)
        self.assertIn("lv_btn_set_action(button, LV_BTN_ACTION_CLICK, action);", row)

    def test_r06_compact_top_status(self):
        bar = function(GUI, "static void _create_status_bar")
        label = function(GUI, "static lv_obj_t *_exo_status_label")
        update = function(GUI, "static void _update_status_bar")
        changed = function(GUI, "static void _exo_status_set_text")
        self.assertIn("status_bar.bar_bg = header;", bar)
        self.assertIn("_create_status_bar(header);", GUI)
        self.assertNotIn("LV_ALIGN_IN_BOTTOM_LEFT", bar)
        self.assertNotIn("lv_obj_set_pos(line, LV_DPI * 3 / 10, 656);", GUI)
        self.assertIn("lv_obj_set_click(label, false);", label)
        self.assertIn("lv_obj_set_size(label, width, 24);", label)
        self.assertIn("lv_obj_set_pos(label, x, 4);", label)
        self.assertLessEqual(4 + 24, 32)
        # R02's header owns the Zephyr drawer button. The Exoboot brand moved
        # to Home and uses the shared target-size vector renderer.
        controls = re.findall(r'exo_ui_compact_action\(header,\s*(\d+),\s*(\d+),\s*'
                              r'(\d+),\s*(\d+),\s*"([^"]+)"', bar)
        self.assertEqual([name for _, _, _, _, name in controls], ["Zephyr", "Save Options"])
        self.assertIn('"Zephyr", _exo_drawer_open);', bar)
        slots = []
        for x, y, width, height, _ in controls:
            self.assertGreaterEqual(int(y), 0)
            self.assertLessEqual(int(y) + int(height), 32)
            slots.append((int(x), int(width)))
        home = function(GUI, "static void _exo_home_create")
        vector = function(GUI, "static lv_obj_t *_exo_vector_create")
        draw = function(GUI, "static bool _exo_vector_design")
        self.assertIn("_exo_vector_create(parent, EXV_BRAND_EXOBOOT, 622, 96, 100, 76);", home)
        self.assertIn("lv_obj_set_size(obj, width, height);", vector)
        self.assertIn("lv_obj_set_click(obj, false);", vector)
        self.assertIn("lv_obj_set_design_func(obj, _exo_vector_design);", vector)
        self.assertIn("ExvGet((exv_id)lv_obj_get_free_num(obj))", draw)
        self.assertIn("exv_cache_get(&exo_vector_cache, asset,", draw)
        self.assertIn("lv_obj_get_width(obj), lv_obj_get_height(obj)", draw)
        self.assertLessEqual(622 + 100, 738)  # Home mark cannot cover its version label.
        self.assertLessEqual(96 + 76, 180)   # Nor the next Inspector metric.
        boot = (ROOT / "bootloader/gfx/logos.c").read_text()
        self.assertIn("#include <exo_brand_mark.h>", boot)
        self.assertIn("exo_mark_offset(row)", boot)
        self.assertIn("EXO_MARK_PITCH + offset", boot)
        status_icon_size = int(re.search(r"\bEXD_ICON_STATUS\s*=\s*(\d+)",
            (ROOT / "design/exoboot-ui-r02/generated/tokens.h").read_text()).group(1))
        icons = re.findall(r"_exo_vector_create\(header, (EXV_\w+), (\d+), (\d+), "
                           r"EXD_ICON_STATUS, EXD_ICON_STATUS\);", bar)
        self.assertEqual([name for name, _, _ in icons],
                         ["EXV_WIFI_OFF", "EXV_BLUETOOTH", "EXV_USB", "EXV_IPMI"])
        for _, x, y in icons:
            self.assertLessEqual(int(y) + status_icon_size, 32)
            slots.append((int(x), status_icon_size))
        labels = [(int(x), int(w)) for x, w in re.findall(
            r"_exo_status_label\(header, (\d+), (\d+),", bar)]
        self.assertEqual(len(labels), 7)
        slots += labels
        slots.sort()
        self.assertEqual(len(slots), 13)
        for (x, width), (next_x, _) in zip(slots, slots[1:]):
            self.assertGreaterEqual(x, 0)
            self.assertGreater(width, 0)
            self.assertLessEqual(x + width, next_x)
        self.assertLessEqual(sum(slots[-1]), 1280)
        self.assertIn("lv_obj_set_click(btn_mid, false);", bar)
        self.assertIn('"Save Options", _save_options_action', bar)
        for sensor in ("max77620_rtc_get_time_adjusted(", "TMP451_SOC_TEMP_REG",
                       "TMP451_SOC_TMP_DEC_REG", "bq24193_get_property(", "MAX17050_RepSOC",
                       "max17050_get_power_sample(", "fan_set_from_temp("):
            self.assertIn(sensor, update)
        for field in ("time_temp", "battery"):
            self.assertIn("_exo_status_set_text(status_bar." + field + ", label);", update)
        self.assertIn('_exo_status_set_text(status_bar.battery_more, power_ok ? label : "Battery V/I: N/A");', update)
        self.assertIn('if (fraction_ok)', update)
        self.assertIn('if (soc_ok)', update)
        self.assertNotIn("tmp451_get_soc_temp(", update)
        self.assertIn("strcmp(lv_label_get_text(obj), text)", changed)
        self.assertNotIn("malloc(", update)
        self.assertNotIn("lv_obj_realign(", update)
        self.assertIn("_exo_status_update_links();", update)
        self.assertIn('_exo_status_label(header, 380, 58, "--");', bar)
        self.assertIn('_exo_status_label(header, 466, 28, "?");', bar)
        self.assertIn('_exo_status_label(header, 672, 52, "?");', bar)
        self.assertIn("exo_link_service_state(exo_passive_trial, exo_passive_live, exo_mux_trial)", GUI)
        links = GUI.split("static void _exo_status_update_links(void)\n{", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("_exo_status_set_text(exo_status_links,", links)
        self.assertNotIn("exo_usb_passive_poll(", links)
        self.assertNotIn("sd_mount(", links)

    def test_r06_full_viewport_scroll_policy(self):
        viewport = (FRONT / "widgets/viewport.h").read_text()
        self.assertIn("#define EXO_VIEW_H (EXO_SCREEN_H - EXO_HEADER_H)", viewport)
        self.assertIn("#define EXO_VIEW_W (EXO_SCREEN_W - EXO_RAIL_W)", viewport)
        self.assertIn("#define EXO_SCREEN_H 720", viewport)
        self.assertIn("#define EXO_HEADER_H 32", viewport)
        self.assertIn("#define EXO_SCROLL_WIDTH 6", viewport)
        self.assertIn("#define EXO_SCROLL_INSET 4", viewport)
        scroll = function(GUI, "static void _exo_scroll_page")
        self.assertIn("LV_PAGE_STYLE_SB", scroll)
        self.assertIn("LV_SB_MODE_AUTO", scroll)
        self.assertIn("lv_obj_set_drag(lv_page_get_scrl(page), true);", scroll)
        self.assertIn("lv_obj_set_drag_throw(lv_page_get_scrl(page), true);", scroll)
        self.assertIn("EXO_IS_DEFAULT_THEME", scroll)
        self.assertIn("_exo_scroll_page(pages[i]);", GUI)
        self.assertIn("_exo_scroll_page(page);", GUI)
        self.assertIn("_exo_scroll_page(lv_win_get_content(win));", GUI)
        self.assertIn("lv_obj_set_pos(line, 0, EXO_HEADER_H - 1);", GUI)
        self.assertNotIn("lv_obj_set_pos(line, LV_DPI * 3 / 10, 63);", GUI)
        self.assertLessEqual(998, 1040 - 6 - 4)

    def test_r06_direct_scrollbar_isolation(self):
        self.assertIn("lv_page_enable_sb_drag(page);", function(GUI, "static void _exo_scroll_page"))
        source = (ROOT / "bdk/libs/lvgl/lv_objx/lv_page.c").read_text()
        enable = function(source, "void lv_page_enable_sb_drag")
        signal = function(source, "static lv_res_t lv_page_sb_track_signal")
        refresh = function(source, "static void lv_page_sb_track_refresh") if "static void lv_page_sb_track_refresh(lv_obj_t *page)\n{" not in source else source.split("static void lv_page_sb_track_refresh(lv_obj_t *page)\n{", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("lv_obj_set_parent(track, page);", enable)
        self.assertIn("LV_PROTECT_PARENT | LV_PROTECT_POS", enable)
        self.assertIn("LV_PROTECT_PRESS_LOST | LV_PROTECT_CLICK_FOCUS", enable)
        self.assertIn("lv_obj_set_click(track, false);", enable)
        self.assertIn("LV_SIGNAL_CLEANUP", signal)
        self.assertIn("ext->sb.drag_track = NULL;", signal)
        self.assertIn("LV_INDEV_TYPE_POINTER", signal)
        self.assertIn("lv_indev_get_reset_serial()", signal)
        self.assertIn("exo_scroll_offset(", signal)
        self.assertIn("lv_obj_set_y(ext->scrl, pad - offset);", signal)
        self.assertNotIn("pr_action(", signal)
        self.assertNotIn("rel_action(", signal)
        self.assertIn("lv_obj_set_hidden(track, !visible);", refresh)
        self.assertIn("lv_obj_set_click(track, visible);", refresh)

    def test_r06_focus_reveal_scope(self):
        scope = function(GUI, "static lv_obj_t *_exo_focus_page")
        find = function(GUI, "static void _exo_find_scroll_focus")
        move = function(GUI, "static bool _exo_scroll_dpad_target")
        dpad = function(GUI, "static bool _exo_dpad_move")
        self.assertIn("ext->sb.drag_track ? p : NULL", scope)
        self.assertIn("lv_obj_get_hidden(obj)", find)
        self.assertIn("_exo_selectable(obj) && _exo_focus_page(obj) == page", find)
        self.assertIn("parent != page", find)
        self.assertIn("_exo_live_hit(q->x, q->y) != q->current", move)
        self.assertIn("exo_scroll_reveal(", move)
        self.assertIn("_exo_live_hit(x, y) != q->next", move)
        self.assertIn("lv_obj_set_y(scrl, original);", move)
        self.assertIn("q->next = NULL;", move)
        self.assertNotIn("lv_btn_get_action(", move)
        self.assertNotIn("lv_tabview_set_tab_act(", move)
        self.assertLess(dpad.index("_exo_root_dpad_target("),
                        dpad.index("_exo_scroll_dpad_target(&q)"))
        self.assertLess(dpad.index("_exo_scroll_dpad_target(&q)"),
                        dpad.index("_exo_find_focus("))

    def test_r06_native_stick_scope(self):
        raw = function(GUI, "static bool _jc_virt_mouse_read_raw")
        scope = GUI.split("static bool _exo_native_stick_scope(void)\n{", 1)[1].split("\n}\n", 1)[0]
        seed = GUI.split("static bool _exo_native_seed_focus(void)\n{", 1)[1].split("\n}\n", 1)[0]
        read = GUI.split("static void _exo_native_inspector_scroll(int step)\n{", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("close_btn || _exo_detail_window_target()", scope)
        self.assertIn("_exo_shell_target_live(exo_nav[active])", scope)
        self.assertIn("active >= EXO_ROOT_HOME", scope)
        self.assertIn("_exo_native_stick_scope()", seed)
        self.assertIn("_exo_native_stick_scope()", read)
        self.assertIn("_exo_find_live(page, hit)", read)
        self.assertIn("exo_stick_scroll_clamp(current, step, range)", read)
        self.assertIn("lv_obj_set_y(scrl, -next);", read)
        self.assertNotIn("lv_tabview_set_tab_act(", read)
        self.assertNotIn("lv_btn_get_action(", read)
        self.assertIn("confirm || jc_drv_ctx.confirm_previous", raw)
        self.assertIn("if (!direction) direction = jc_drv_ctx.stick_direction << 16;", raw)
        self.assertIn("if (held_or_released || jc_pad->b) direction = 0;", raw)
        self.assertIn("_exo_dpad_move(jc_pad, held_or_released ? 0 : direction)", raw)
        self.assertIn("!n_cfg.jc_force_right && jc_pad->conn_r", raw)
        self.assertIn("if (!jc_pad->sio_mode) y = -y;", raw)
        self.assertIn("else if (!n_cfg.jc_force_right)", raw)
        self.assertIn("if (!native && (old_x", raw)

    def test_r07_vic_refresh_batch(self):
        flush = "static void _disp_fb_flush(" + function(GUI, "static void _disp_fb_flush") + "\n}\n"
        present = "static void _disp_refresh_complete(" + function(GUI, "static void _disp_refresh_complete") + "\n}\n"
        self.assertIn("lv_refr_set_monitor_cb(_disp_refresh_complete);", GUI)
        self.assertNotIn("vic_compose(", flush)
        self.assertIn("vic_compose() || vic_wait_idle()", present)
        self.assertLess(present.index("BPMP_MMU_MAINT_CLEAN_WAY"), present.index("vic_compose()"))
        vic = (ROOT / "bdk/display/vic.c").read_text()
        submit = function(vic, "int vic_compose")
        self.assertLess(submit.index("if (vic_wait_idle()) return 1;"), submit.index("VIC_FC_COMPOSE"))
        self.assertIn("return vic_wait_idle();", function(vic, "int vic_set_surface_checked"))
        preamble = r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
typedef uint32_t u32;
typedef int32_t s32;
typedef uint32_t lv_color_t;
#define NYX_FB2_ADDRESS 0x1000u
#define BPMP_MMU_MAINT_CLEAN_WAY 1
static bool disp_init_done, do_auto_reload, disp_vic_ready, disp_dirty, disp_first_draw;
static u32 disp_retry_at, ms, us;
static struct {
    u32 frames, failures, pending_rects, last_rects, last_pixels;
    u32 render_ms, present_us, max_present_us;
} disp_stats;
#include "widgets/ui_timing.h"
static struct exo_ui_timing disp_work;
static unsigned copies, releases, configs, submits, waits, resets, clean, first;
static int configure_fail, submit_fail, wait_fail;
static u32 get_tmr_ms(void){return ms;}
static u32 get_tmr_us(void){us+=250;return us;}
static void gfx_set_rect_pitch(u32 *dst,u32 *src,int pitch,int x,int y,int X,int Y)
{(void)dst;(void)src;(void)pitch;(void)x;(void)y;(void)X;(void)Y;++copies;}
static void lv_flush_ready(void){++releases;}
static int _nyx_vic_configure(void){++configs;return configure_fail;}
static void _nyx_disp_first_present(void){++first;disp_init_done=true;}
static void bpmp_mmu_maintenance(int mode,bool wait){(void)mode;(void)wait;++clean;}
static int vic_compose(void){++submits;return submit_fail;}
static int vic_wait_idle(void){++waits;return wait_fail;}
static void vic_end(void){++resets;}
"""
        harness = r"""
int main(void){
    lv_color_t p=0;
    _disp_refresh_complete(0,0);
    assert(!submits&&!configs);
    _disp_fb_flush(0,0,20,20,&p);
    _disp_refresh_complete(1,441);
    assert(!submits&&!configs);
    _disp_fb_flush(0,0,1279,719,&p);
    for(int i=0;i<8;i++)_disp_fb_flush(0,0,30,30,&p);
    assert(copies==10&&releases==10&&!submits);
    _disp_refresh_complete(4,921600);
    assert(submits==1&&waits==1&&configs==1&&first==1&&clean==1);
    assert(disp_stats.frames==1&&disp_stats.last_rects==10&&!disp_dirty);
    assert(disp_stats.present_us==250&&disp_stats.render_ms==4);
    assert(disp_work.count==1&&disp_work.work_us[0]==4250);
    _disp_refresh_complete(0,0);
    assert(submits==1);
    _disp_fb_flush(0,0,9,9,&p);
    wait_fail=1;
    _disp_refresh_complete(1,100);
    assert(resets==1&&disp_stats.failures==1&&disp_dirty&&!disp_vic_ready);
    ms=999;wait_fail=0;
    _disp_refresh_complete(1,100);
    assert(submits==2&&configs==1);
    ms=1000;configure_fail=1;
    _disp_refresh_complete(1,100);
    assert(resets==2&&submits==2&&configs==2);
    ms=2000;configure_fail=0;submit_fail=1;
    _disp_refresh_complete(1,100);
    assert(resets==3&&waits==2&&submits==3);
    ms=3000;submit_fail=0;
    _disp_refresh_complete(1,100);
    assert(disp_stats.frames==2&&first==1&&!disp_dirty&&disp_vic_ready);
    assert(disp_stats.last_rects==1&&disp_stats.last_pixels==100);
    do_auto_reload=true;
    _disp_fb_flush(0,0,9,9,&p);
    _disp_refresh_complete(1,100);
    assert(submits==4&&disp_stats.frames==2);
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as td:
            source=Path(td)/"vic_refresh.c"
            binary=Path(td)/"vic_refresh"
            source.write_text(preamble+flush+present+harness)
            subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra",
                            "-Werror","-pedantic","-I"+str(FRONT),str(source),"-o",str(binary)],check=True)
            subprocess.run([str(binary)],check=True)

    def test_r07_timing_policy(self):
        conf = (ROOT / "bdk/libs/lv_conf.h").read_text()
        for name,value in (("LV_REFR_PERIOD",16),("LV_INDEV_READ_PERIOD",16),
                           ("LV_INDEV_DRAG_THROW",10)):
            self.assertRegex(conf, rf"(?m)^#define\s+{name}\s+{value}\b")
        self.assertIn("#define JC_CAL_MAX_STEPS ((264 + LV_INDEV_READ_PERIOD - 1) / LV_INDEV_READ_PERIOD)", GUI)
        self.assertIn("#define JC_CURSOR_DIV ((30 * 33 + LV_INDEV_READ_PERIOD / 2) / LV_INDEV_READ_PERIOD)", GUI)
        self.assertEqual((264+16-1)//16,17)
        self.assertEqual((30*33+16//2)//16,62)
        for name,kind in (("_jc_virt_mouse_read","pad"),("_fts_touch_read","touch"),
                          ("_exo_remote_pointer_read","remote")):
            self.assertIn(f"exo_ui_poll_record(&{kind}_poll_timing, get_tmr_us());",
                          function(GUI, "static bool "+name))
        self.assertIn("exo_ui_timing_record(&disp_work, render_ms, disp_stats.present_us);",
                      function(GUI, "static void _disp_refresh_complete"))

    def test_r08_home_dashboard_real_sources(self):
        create = function(GUI, "static void _exo_home_create")
        sample = GUI.split("static void _exo_home_sample(void)\n{",1)[1].split("\n}\n",1)[0]
        render = function(GUI, "static void _exo_home_render")
        draw = function(GUI, "static bool _exo_home_graph_design")
        status = function(GUI, "static void _update_status_bar")
        self.assertIn("_exo_home_sample();", status)
        self.assertIn("TMP451_SOC_TEMP_REG", status)
        self.assertIn("max17050_get_power_sample(&batt_volt, &batt_curr)", status)
        self.assertIn("exo_home_power_mw(batt_volt, batt_curr)", status)
        self.assertIn("exo_tm_read(&exo_telemetry, EXO_TM_SOC_CENTIC", sample)
        self.assertIn("exo_tm_read(&exo_telemetry, EXO_TM_BAT_MW", sample)
        self.assertNotIn("TMP451_SOC_TEMP_REG", sample)
        self.assertNotIn("max17050_get_power_sample", sample)
        self.assertNotIn("max17050_get_property(MAX17050_VCELL", status)
        self.assertNotIn("max17050_get_property(MAX17050_Current", status)
        self.assertIn("if (soc_ok)", status)
        self.assertIn("exo_tm_engine_pick(&exo_telemetry_engine, &exo_telemetry, now, allowed)", sample)
        self.assertIn("disp_stats.frames != exo_home_last_frame", sample)
        self.assertIn("EXO_HOME_MISSING", sample)
        self.assertIn("exo_home_push(&exo_home_history, t, p, w);", sample)
        self.assertIn("lv_tabview_get_tab_act(exo_tabview) != EXO_ROOT_HOME", render)
        self.assertIn("heap_monitor(&heap, false);", render)
        self.assertIn("disp_work.over_budget", render)
        self.assertIn("if (y < 0) { have_previous = false; continue; }", draw)
        self.assertIn("lv_obj_set_click(graph, false);", create)
        self.assertNotIn("lv_btn_create", create)
        self.assertNotIn("lv_btn_set_action", create)
        self.assertIn("CPU/GPU load and total RAM usage: unavailable", create)
        self.assertIn("Battery power is not total system power", create)
        self.assertLessEqual(92 + 2*125 + 64 + 58, 470)
        self.assertLessEqual(24+550, 600)
        self.assertLessEqual(622+376, 1040)
        driver = (ROOT / "bdk/power/max17050.c").read_text()
        checked = function(driver, "int max17050_get_power_sample")
        self.assertIn("MAX17050_VCELL", checked)
        self.assertIn("MAX17050_Current", checked)
        self.assertIn("return 1;", checked)
        self.assertIn("(int)(s16)current", checked)
        self.assertNotIn("i2c_send", checked)

    def test_r09_home_clock_and_pcb_sources(self):
        sample = GUI.split("static void _exo_home_sample(void)\n{", 1)[1].split("\n}\n", 1)[0]
        render = function(GUI, "static void _exo_home_render")
        self.assertIn("TMP451_PCB_TEMP_REG", sample)
        self.assertIn("exo_home_pcb = pcb.state == EXO_TM_VALID ? pcb.value : EXO_HOME_MISSING", sample)
        self.assertIn("lv_tabview_get_tab_act(exo_tabview) == EXO_ROOT_HOME", sample)
        for clock in ("CLK_PTO_CCLK_G", "CLK_PTO_SCLK", "CLK_PTO_EMC"):
            self.assertIn("clock_get_dev_freq(" + clock + ")", sample)
        self.assertIn("allowed = allowed || (exo_passive_live && exo_mux_trial)", sample)
        self.assertIn("exo_usb_linux_direct14_assets_idle()", sample)
        self.assertIn("exo_tm_engine_complete(&exo_telemetry_engine", sample)
        self.assertIn("get_tmr_us()-started", sample)
        self.assertNotIn("clock_enable", sample)
        self.assertNotIn("fan_get_speed", sample)
        self.assertIn("PCB temp:", render)
        self.assertIn("N/A", render)
        driver = (ROOT / "bdk/soc/clock.c").read_text()
        measure = function(driver, "u32 clock_get_dev_freq")
        self.assertIn("(u32)(get_tmr_us() - start) >= 2000u", measure)
        self.assertIn("timed_out ? 0", measure)
        self.assertIn("PTO_CLK_CNT_CNTL) = 0", measure)

    def test_r11_home_storage_is_passive(self):
        render = function(GUI, "static void _exo_home_render_storage")
        self.assertIn("MC(MC_EMEM_CFG)", render)
        self.assertIn("MC(MC_VIDEO_PROTECT_SIZE_MB)", render)
        self.assertIn("sdmmc_get_sd_inserted()", render)
        self.assertIn("sd_get_card_initialized()", render)
        self.assertIn("sd_storage.sec_cnt", render)
        self.assertIn("emmc_storage.sec_cnt", render)
        self.assertIn("Configured DRAM:", render)
        for forbidden in ("sd_mount(", "emmc_initialize(", "sdmmc_storage_read(", "sdmmc_storage_write(", "sdram_read_mrx("):
            self.assertNotIn(forbidden, render)
        rate = function(GUI, "static void _exo_home_io_text")
        self.assertIn("sdmmc_storage_io_totals", rate)
        self.assertIn("exo_storage_rate", rate)
        driver = (ROOT / "bdk/storage/sdmmc.c").read_text()
        transfer = function(driver, "static int _sdmmc_storage_readwrite")
        self.assertIn("if (!result) _sdmmc_io_complete", transfer)
        self.assertIn("_sdmmc_io_complete(storage->sdmmc->id, num_sectors, is_write);", transfer)

    def test_r12_link_telemetry_passive_sources(self):
        render = GUI.split("static void _exo_link_render(void)\n{", 1)[1].split("\n}\n", 1)[0]
        for source in ("exo_usb_link_stats(&stats)", "nw_runtime_cache()", "nw_view_state(cache, now)", "exo_usb_gadget_session.owner", "exo_link_rate("):
            self.assertIn(source, render)
        self.assertIn("not authentication", render)
        self.assertIn("IP address / RTT: unavailable", render)
        for action in ("exo_usb_passive_poll(", "exo_usb_mux_begin(", "nw_publish(", "nw_reset(", "meapi_usb_request("):
            self.assertNotIn(action, render)
        driver = (ROOT / "bdk/usb/usb_gadget_exr.c").read_text()
        bulk = function(driver, "static int passive_bulk")
        self.assertIn("if(r==USB_RES_OK)", bulk)
        self.assertIn("passive_tx_bytes+=bytes", bulk)
        self.assertIn("passive_rx_bytes+=bytes", bulk)
        self.assertIn("r!=USB_ERROR_TIMEOUT", bulk)
        snapshot = function(driver, "void exo_usb_link_stats")
        self.assertIn("EXO_USB_RUNNING", snapshot)
        self.assertIn("mux_link.generation != 0", snapshot)

    def test_r14_telemetry_authenticated_read_only(self):
        driver = (ROOT / "bdk/usb/usb_gadget_exr.c").read_text()
        dispatch = function(driver, "static size_t admin_dispatch")
        verify = dispatch.index("ma_verify(")
        for op in ("MA_TELEMETRY_SNAPSHOT", "MA_TELEMETRY_HISTORY"):
            self.assertLess(verify, dispatch.index("case " + op))
        self.assertIn("if(n==20)", dispatch)
        self.assertIn("MEAPI_MUX_PAYLOAD-12", dispatch)
        link = (ROOT / "exoboot/remote/meapi_link.h").read_text()
        self.assertIn("exo_cmd_get(p->payload)==MA_TELEMETRY_SNAPSHOT", link)
        self.assertIn("exo_cmd_get(p->payload)==MA_TELEMETRY_HISTORY", link)
        for callback in ("_exo_telemetry_snapshot", "_exo_telemetry_history"):
            provider = function(GUI, "static u32 " + callback)
            self.assertIn("exo_tm_wire_", provider)
            for forbidden in ("i2c_", "clock_get_dev_freq(", "sd_mount(", "fan_set_"):
                self.assertNotIn(forbidden, provider)
        self.assertIn("exo_usb_admin_set_telemetry(_exo_telemetry_snapshot,_exo_telemetry_history);", GUI)

    def test_r20_actmon_scoped_diagnostic(self):
        subprocess.run([sys.executable, str(ROOT / "tools/check_actmon_diag.py")],
                       check=True)
        # Raw driver APIs remain outside the GUI; one opt-in service owns them.
        for entry in ("actmon_diag_capture(", "actmon_diag_begin(", "actmon_diag_poll(", "actmon_diag_cancel("):
            self.assertNotIn(entry, GUI)
        self.assertEqual(GUI.count("_exo_actmon_tick();"), 2)
        self.assertEqual(GUI.count("#ifdef EXO_ACTMON_DIAG_EXPERIMENTAL\n\t\t\t_exo_actmon_tick();"), 2)
        self.assertIn("#ifndef EXO_ACTMON_DIAG_EXPERIMENTAL\n    u32 act_count=0;", GUI)
        make = (ROOT / "nyx/Makefile").read_text()
        self.assertIn("EXO_ACTMON_DIAG_EXPERIMENTAL requires EXO_AB_TRIAL_HOLD=1", make)
        self.assertIn("EXO_ACTMON_DIAG_EXPERIMENTAL cannot share other hardware trials", make)
        deinit = function((ROOT / "bdk/soc/hw_init.c").read_text(), "void hw_deinit")
        self.assertLess(deinit.index("actmon_diag_cancel()"), deinit.index("exo_usb_passive_quiesce()"))
        subprocess.run([sys.executable, str(ROOT / "tools/check_actmon_service.py")], check=True)
        subprocess.run([sys.executable, str(ROOT / "tools/check_actmon_calibration.py")], check=True)
        subprocess.run([sys.executable, str(ROOT / "tools/check_actmon_bench.py")], check=True)
        self.assertNotIn("exo_bench_begin(", GUI)

    def test_r18_actmon_existing_counter_only(self):
        driver = (ROOT / "bdk/soc/actmon.c").read_text()
        read = function(driver, "static int actmon_read_count")
        public = function(driver, "int actmon_read_existing_count")
        self.assertIn("!actmon_diag_running && actmon_read_count", public)
        for guard in ("CLK_RST_CONTROLLER_CLK_OUT_ENB_V", "CLK_RST_CONTROLLER_RST_DEVICES_V",
                      "ACTMON_GLB_PERIOD_CTRL", "regs->count_weight", "ACTMON_DEV_ISTS_WHEN_OVERFLOW"):
            self.assertIn(guard, read)
        self.assertLess(read.index("CLK_RST_CONTROLLER_RST_DEVICES_V"), read.index("ACTMON(ACTMON_GLB_PERIOD_CTRL)"))
        for forbidden in ("clock_enable", "clock_disable", "regs->ctrl =", "regs->count =", "actmon_init("):
            self.assertNotIn(forbidden, read)
        sample = function(GUI, "static void _exo_tm_passive_sample")
        self.assertIn("actmon_read_existing_count(ACTMON_DEV_CPU", sample)
        self.assertIn("actmon_read_existing_count(ACTMON_DEV_MC_ALL", sample)
        status = function(GUI, "static void _update_status_bar")
        self.assertIn("EXO_TM_STATUS_DUTY_PPM", status)
        self.assertIn("elapsed<=period", status)

    def test_r14b_contiguous_platform_rows(self):
        expected = {"_create_tab_usb": 8, "_create_tab_virtual_platform": 5}
        for page, count in expected.items():
            body = function(GUI, "static void " + page)
            rows = [4*int(c)+int(r) for c,r in re.findall(
                r"exo_ui_row\(parent,\s*(\d+),\s*(\d+),", body)]
            self.assertEqual(rows, list(range(count)), page)
        self.assertIn("lv_obj_set_click(guest, false);", GUI)
        self.assertIn("lv_obj_set_click(runtime, false);", GUI)

    def test_r68n16_keyboard_preview(self):
        body = function(GUI, "static lv_res_t _exo_keyboard_open")
        self.assertIn("Preview only. Do not enter a real password.", body)
        self.assertIn("exo_detail_count>=EXO_DETAIL_LIMIT", body)
        self.assertIn("wk_press(&wlan_keyboard_preview,i)", GUI)
        self.assertIn("_exo_wlan_keyboard_cleanup(obj);", GUI)
        self.assertLessEqual(24+9*96+90,980)
        self.assertLessEqual(352+52,500)

    def test_r68n17_ipmi_draft(self):
        body = function(GUI, "static lv_res_t _exo_ipmi_settings")
        self.assertIn("RAM draft only. Browser service disabled.", body)
        self.assertIn("lv_obj_set_click(auth,false)", body)
        self.assertIn("_exo_ipmi_ipv4", body)
        self.assertIn("im_commit(&ipmi_draft,&ipmi_edit)", GUI)
        self.assertIn("ipmi_edit=(struct im_edit){0};ipmi_edit_status=NULL;", GUI)
        self.assertLessEqual(88+5*62+52,500)
        self.assertLessEqual(414+52,500)

    def test_r68n18_ipv4_draft(self):
        body = function(GUI, "static lv_res_t _exo_ipmi_ipv4")
        for name in ("_exo_ipmi_ip_mode","_exo_ipmi_address","_exo_ipmi_mask",
                     "_exo_ipmi_gateway","_exo_ipmi_dns","_exo_ipmi_check_ipv4"):
            self.assertIn(name,body)
        self.assertIn("No network changes.",body)
        self.assertIn("im_ipv4_ready(&ipmi_draft)",GUI)
        self.assertLessEqual(88+5*62+52,500)

    def test_r68n19_ipmi_storage(self):
        body=function(GUI,"static lv_res_t _exo_ipmi_storage")
        self.assertIn("Save settings to SD",body)
        self.assertIn("Load backup into RAM",body)
        self.assertIn("no network changes",body)
        self.assertIn("im_save(&ipmi_draft)",GUI)
        self.assertIn("im_load(&ipmi_draft,backup)",GUI)
        self.assertLessEqual(88+6*62+52,592)

    def test_r68n20_ipmi_startup(self):
        startup=function(GUI,"void exo_ipmi_load_startup")
        self.assertIn("IM_BOOT_NOT_READ",startup)
        self.assertIn("im_boot_load(&ipmi_draft,sd_get_card_mounted())",startup)
        nyx=(FRONT.parent/"nyx.c").read_text()
        self.assertLess(nyx.index("exo_ipmi_load_startup();"),nyx.index("nyx_load_bg_icons();"))
        self.assertIn("_exo_ipmi_boot_message()",function(GUI,"static void _create_tab_management"))
        self.assertIn("View current draft",function(GUI,"static lv_res_t _exo_ipmi_settings"))
        self.assertLessEqual(88+7*62+52,592)

    def test_r68n24_input_origin_preview(self):
        self.assertIn("lv_indev_get_act()",function(GUI,"static enum io_origin _exo_input_origin"))
        self.assertIn("source=virtual_now?IO_REMOTE_PAD",GUI)
        self.assertIn("remote_pointer_indev=lv_indev_drv_register(&remote_drv)",GUI)
        self.assertIn("io_label(_exo_input_origin(btn))",GUI)
        self.assertIn("input_origin_preview=NULL",GUI)
        self.assertIn("touch_origin.gesture.released=IO_UNKNOWN",GUI)

    def test_r68n25_native_release_context(self):
        core=(ROOT/"bdk/libs/lvgl/lv_core/lv_indev.c").read_text()
        # Compile the exact helper implementation with minimal LVGL types.
        start=core.index("static lv_indev_t * indev_act;")
        end=core.index("/**********************",start)
        preamble=r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
enum { LV_INDEV_TYPE_POINTER=1, LV_INDEV_STATE_REL=0, LV_SIGNAL_RELEASED=2 };
typedef struct obj lv_obj_t;
struct obj { void (*signal_func)(lv_obj_t *,int,void *); };
typedef struct {
    struct { unsigned type; } driver;
    struct { unsigned state,reset_query,drag_in_prog; lv_obj_t *act_obj; } proc;
} lv_indev_t;
"""
        harness=r"""
static lv_obj_t a,b;
static lv_indev_t d;
static unsigned calls;
static void signal(lv_obj_t *obj,int sign,void *ctx){
    assert(sign==LV_SIGNAL_RELEASED&&ctx==&d&&obj==&a);
    assert(lv_indev_is_pointer_release(&a));
    assert(!lv_indev_is_pointer_release(&b));
    calls++;
}
int main(void){
    a.signal_func=signal;
    for(unsigned i=0;i<128;i++){
        indev_act=i&1?&d:NULL;
        indev_release_obj=i&2?&a:&b;
        d.driver.type=i&4?LV_INDEV_TYPE_POINTER:0;
        d.proc.state=i&8?LV_INDEV_STATE_REL:1;
        d.proc.reset_query=!(i&16);
        d.proc.drag_in_prog=!(i&32);
        d.proc.act_obj=i&64?&a:&b;
        assert(lv_indev_is_pointer_release(&a)==(i==127));
        assert(!lv_indev_is_pointer_release(NULL));
    }
    indev_release_obj=NULL;
    indev_signal_pointer_release(&a);
    assert(calls==1&&!lv_indev_is_pointer_release(&a));
    assert(!lv_indev_get_reset_serial());
    return 0;
}
"""
        with tempfile.TemporaryDirectory() as td:
            src=Path(td)/"release.c"
            exe=Path(td)/"release"
            src.write_text(preamble+core[start:end]+harness)
            subprocess.run(["cc","-std=c11","-Wall","-Wextra","-Werror",str(src),"-o",str(exe)],check=True)
            subprocess.run([str(exe)],check=True)
        self.assertEqual(core.count("indev_signal_pointer_release(proc->act_obj)"),2)
        self.assertIn("++indev_reset_serial;",core)

    def test_r68n38_wlan_draft(self):
        body=function(GUI,"static lv_res_t _exo_wlan_edit")
        for expected in ("wp_committed(&list,&source)","wd_begin(&wlan_draft,&list)",
                         "Save to SD (unavailable)","lv_obj_set_click(save,false)"):
            self.assertIn(expected,body)
        self.assertNotIn("wp_save(",body)
        self.assertNotIn("wd_sd_save(",body)
        self.assertIn("storage hardware qualification pending",body)
        self.assertIn("Review changes",body)
        self.assertIn("Add open profile",body)
        add=function(GUI,"static lv_res_t _exo_wlan_add_commit")
        self.assertIn("wd_add_open(&wlan_draft,&wlan_add_entry)",add)
        self.assertNotIn("wp_save(",add)
        self.assertIn("_exo_wlan_add_cleanup(obj)",GUI)
        picker=function(GUI,"static lv_res_t _exo_wlan_pick")
        self.assertIn("nw_view_state(cache,get_tmr_ms())",picker)
        self.assertIn("ws_open_ap(ap)",picker)
        select=function(GUI,"static lv_res_t _exo_wlan_pick_select")
        self.assertIn("ws_add(&wlan_draft,&wlan_pick_snapshot",select)
        self.assertNotIn("wp_save(",select)
        self.assertIn("_exo_wlan_pick_cleanup(obj)",GUI)
        review=function(GUI,"static lv_res_t _exo_wlan_review")
        for expected in ("wd_review(&wlan_draft,&diff)", "nw_display_ssid(&ap,name)",
                         "lv_label_set_recolor(label,false)", "exo_detail_enable_scroll(win)"):
            self.assertIn(expected,review)
        self.assertNotIn("wp_save(",review)
        self.assertNotIn("sd_mount(",review)
        update=function(GUI,"static void _exo_wlan_draft_update")
        self.assertIn("wd_state(&wlan_draft)",update)
        self.assertIn("Unsaved changes in RAM",update)
        self.assertIn("No changes to the original profile snapshot",update)
        self.assertIn("_exo_wlan_draft_cleanup(obj)",GUI)
        self.assertLessEqual(88+7*62+52,592)
        self.assertLessEqual(436+52,540)

    def test_r68n35_saved_wlan_profiles(self):
        body=function(GUI,"static lv_res_t _exo_wlan_saved")
        for expected in ("wp_read(&profiles)", "state==WP_OK&&i<profiles.count",
                         "nw_display_ssid(&ap,name)", "lv_label_set_recolor(label,false)",
                         "if(mounted_here)sd_unmount()", "Auto: %s (inactive)"):
            self.assertIn(expected,body)
        self.assertNotIn("wc_use(",body)
        self.assertNotIn("f_write(",body)
        self.assertLessEqual(88+6*62+52,592)
        self.assertLessEqual(88+15*74+60,112+16*74)

    def test_r68n4_wlan_snapshot(self):
        body = function(GUI, "static lv_res_t _exo_wlan_networks")
        for expected in ("nw_view_state(cache,get_tmr_ms())", "nw_display_ssid(ap,name)",
                         "lv_label_set_recolor(label,false)", "lv_label_set_text(label,name)",
                         "exo_create_detail_window", "exo_detail_enable_scroll(win)"):
            self.assertIn(expected,body)
        self.assertNotIn("nw_publish(",body)
        self.assertNotIn("nw_reset(",body)
        self.assertIn("count=state==NW_VIEW_AVAILABLE?cache->count:0",body)
        self.assertLessEqual(24+950,980)
        self.assertLessEqual(88+31*74+60,108+32*74)

    def test_r14_legacy_neutral_theme_migration(self):
        with tempfile.TemporaryDirectory() as td:
            source = Path(td) / "theme.c"
            shared = (ROOT / "exoboot/interface/theme.c").read_text()
            # Compile the actual importer and its exact dependencies, following
            # the detail-lifecycle extraction pattern; wire decoding is separate.
            actual = "\n".join(name + "(" + function(shared, name) + "\n}\n" for name in (
                "void exui_theme_defaults", "static uint32_t legacy_hsv",
                "static uint32_t blend", "exui_result exui_theme_from_legacy"))
            source.write_text('''#include "exo_ui_theme.h"
#include "exoboot/interface/theme.h"
#include <assert.h>
#include <string.h>
''' + actual + r'''int main(void) {
    /* Classification remains defined at 360; the actual importer rejects it. */
    for (unsigned hue=0;hue<=360;hue++) {
        assert(EXO_IS_DEFAULT_THEME(0,hue));
        assert(EXO_IS_DEFAULT_THEME(0x2D2D2D,hue));
        assert(!EXO_IS_DEFAULT_THEME(0x282838,hue));
        assert(!EXO_IS_DEFAULT_THEME(0x333333,hue));
        assert(EXO_IS_DEFAULT_THEME(EXO_THEME_LEGACY_BG,hue)==(hue==205));
    }
    exui_theme_values defaults, value, before;
    exui_theme_defaults(&defaults);
    assert(defaults.value[EXUI_THEME_BASE]==EXO_BASE);
    assert(defaults.value[EXUI_THEME_CHROME]==EXO_CHROME);
    assert(defaults.value[EXUI_THEME_SURFACE]==EXO_SURFACE);
    assert(defaults.value[EXUI_THEME_BORDER]==EXO_BORDER);
    assert(defaults.value[EXUI_THEME_ACTIVE]==EXO_ACTIVE);
    assert(defaults.value[EXUI_THEME_ACCENT]==EXO_ACCENT);
    const unsigned backgrounds[]={0,0x2D2D2D,EXO_THEME_LEGACY_BG,0x282838,0x333333,1};
    for (unsigned i=0;i<sizeof(backgrounds)/sizeof(backgrounds[0]);i++) {
        unsigned bg=backgrounds[i];
        for (unsigned hue=0;hue<360;hue++) {
            assert(exui_theme_from_legacy(&value,bg,hue)==EXUI_OK);
            assert(value.value[EXUI_THEME_LEGACY_BG]==bg);
            assert(value.value[EXUI_THEME_LEGACY_HUE]==hue);
            if (EXO_IS_DEFAULT_THEME(bg,hue)) {
                for (unsigned role=0;role<EXUI_THEME_FONT;role++)
                    assert(value.value[role]==defaults.value[role]);
            } else assert(value.value[EXUI_THEME_BASE]==bg);
        }
    }
    assert(exui_theme_from_legacy(&value,0x282838,120)==EXUI_OK);
    /* Existing LVGL integer HSV rounding at 120 degrees: (1, 255, 0). */
    assert(value.value[EXUI_THEME_ACCENT]==0x01ff00);
    before=value;
    assert(exui_theme_from_legacy(&value,0,360)==EXUI_INVALID);
    assert(!memcmp(&value,&before,sizeof value));
    assert(exui_theme_from_legacy(&value,0,UINT32_MAX)==EXUI_INVALID);
    assert(!memcmp(&value,&before,sizeof value));
    assert(exui_theme_from_legacy(&value,0x1000000,205)==EXUI_INVALID);
    assert(!memcmp(&value,&before,sizeof value));
    assert(exui_theme_from_legacy(NULL,0,0)==EXUI_INVALID);
    return 0;
}
''')
            binary = Path(td) / "theme-test"
            subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror","-UNDEBUG",
                            "-I"+str(ROOT/"bdk"),"-I"+str(ROOT),str(source),"-o",str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
        owner = (ROOT / "nyx/nyx_gui/interface_owner.c").read_text()
        self.assertIn("exui_theme_from_legacy(&values,n_cfg.theme_bg,n_cfg.theme_color)", owner)
        options = (FRONT / "gui_options.c").read_text()
        render = function(options, "static void _render_nyx_color")
        self.assertIn("const exui_theme_snapshot *snapshot=exo_interface_theme_snapshot();", render)
        self.assertIn("if (snapshot)", render)
        for variable, role in (("bgc", "BASE"), ("bgc_light", "SURFACE"), ("bgc_press", "ACTIVE"),
                               ("bg_border", "BORDER"), ("color", "ACCENT")):
            self.assertIn(variable + " = LV_COLOR_HEX(snapshot->values.value[EXUI_THEME_" + role + "]);", render)

    def test_palette_contrast(self):
        for fg, bg in (("TEXT", "SURFACE"), ("MUTED", "SURFACE"),
                       ("ACCENT", "ACTIVE"), ("TEXT", "CHROME"),
                       ("DISABLED_TEXT", "DISABLED")):
            with self.subTest(fg=fg, bg=bg):
                a, b = sorted((luminance(tok(fg)), luminance(tok(bg))))
                self.assertGreaterEqual((b + 0.05) / (a + 0.05), 4.5)



STUB = """
#ifndef MOCK_BDK_H
#define MOCK_BDK_H
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
typedef uint8_t u8;
typedef uint32_t u32;
typedef struct {u32 *fb; u32 width, height, stride;} gfx_ctxt_t;
extern gfx_ctxt_t gfx_ctxt;
#define BTN_VOL_DOWN 2u
#define TXT_CLR_DEFAULT 0xFFCCCCCCu
void gfx_clear_color(u32 color);
void gfx_set_pixel(u32 x, u32 y, u32 color);
void display_backlight_brightness(u32 value, u32 delay);
u32 btn_read_vol(void);
void usleep(u32 delay);
#endif
"""

HARNESS = """
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <bdk.h>
#include <exo_ui_theme.h>
#include "logos.h"

static u32 fb[720 * 1280];
gfx_ctxt_t gfx_ctxt = {fb, 720, 1280, 720};
static unsigned reads, sleeps, elapsed, cancel_after, backlights;

void gfx_clear_color(u32 c) {
    for (size_t i = 0; i < sizeof(fb) / sizeof(*fb); ++i) fb[i] = c;
}
void gfx_set_pixel(u32 x, u32 y, u32 c) {
    assert(x < gfx_ctxt.width && y < gfx_ctxt.height);
    fb[y * gfx_ctxt.stride + x] = c;
}
void display_backlight_brightness(u32 value, u32 delay) {
    assert(value == 100 && delay == 1000);
    ++backlights;
}
u32 btn_read_vol(void) { return reads++ == cancel_after ? BTN_VOL_DOWN : 0; }
void usleep(u32 delay) { ++sleeps; elapsed += delay; }

static void output(const char *name) {
    FILE *f = fopen(name, "wb");
    assert(f);
    fprintf(f, "P6\\n1280 720\\n255\\n");
    for (unsigned y = 0; y < 720; ++y)
        for (unsigned x = 0; x < 1280; ++x) {
            u32 c = fb[(1279-x) * 720 + y];
            assert((c >> 24) == 255);
            fputc((c >> 16) & 255, f);
            fputc((c >> 8) & 255, f);
            fputc(c & 255, f);
        }
    assert(fclose(f) == 0);
}
int main(void) {
    render_static_bootlogo();
    output("static.ppm");
    cancel_after = 999;
    assert(!render_ticker_logo(3, 100));
    assert(reads == 192 && sleeps == 192 && backlights == 1);
    assert(elapsed <= 3000000 && elapsed >= 2999808);
    output("full.ppm");
    reads = sleeps = elapsed = backlights = 0;
    cancel_after = 37;
    assert(render_ticker_logo(3, 100));
    assert(reads == 38 && sleeps == 37 && backlights == 1);
    output("cancel.ppm");
    return 0;
}
"""


class BootFramebuffer(unittest.TestCase):
    def test_actual_c_renderer(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            (work / "libs/compr").mkdir(parents=True)
            (work / "libs/compr/blz.h").write_text("")
            (work / "bdk.h").write_text(STUB)
            (work / "harness.c").write_text(HARNESS)
            gfx = ROOT / "bootloader/gfx"
            subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                            "-Werror", "-I", str(work), "-I", str(ROOT / "bdk"),
                            "-I", str(gfx), str(gfx / "logos.c"),
                            str(work / "harness.c"), "-o", str(work / "render")], check=True)
            subprocess.run([str(work / "render")], cwd=work, check=True)
            for name, expected in GOLDEN.items():
                with self.subTest(frame=name):
                    raw = (work / (name + ".ppm")).read_bytes()
                    prefix = b"P6\n1280 720\n255\n"
                    self.assertTrue(raw.startswith(prefix))
                    self.assertEqual(len(raw) - len(prefix), 1280 * 720 * 3)
                    self.assertEqual(sha256(raw[len(prefix):]).hexdigest(), expected)
                    destination = os.environ.get("EXO_VISUAL_ARTIFACTS")
                    if destination:
                        path = Path(destination)
                        path.mkdir(parents=True, exist_ok=True)
                        (path / (name + ".ppm")).write_bytes(raw)


if __name__ == "__main__":
    unittest.main()
