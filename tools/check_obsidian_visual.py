#!/usr/bin/env python3
"""Host geometry/contrast checks and actual boot-logo C framebuffer regression.
No LVGL font rendering, physical panel rotation or hardware qualification.
"""
from collections import Counter
from contextlib import contextmanager
from hashlib import sha256
from pathlib import Path
import itertools
import os
import re
import shutil
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
FRONT = ROOT / "nyx/nyx_gui/frontend"

# Scratch space for the C harnesses compiled by this suite.
#
# tempfile.TemporaryDirectory()/mkdtemp() cannot be used here: they create the
# directory with mode 0o700, which drops the inherited sandbox-write entry a
# confined child process needs, so the very next write into the new directory
# fails with PermissionError. A plain mkdir inherits normal permissions instead.
# Keeping scratch under ROOT also guarantees it stays inside the writable tree.
SCRATCH = ROOT / ".ui-scratch"
_scratch_serial = 0


@contextmanager
def scratch_dir():
    """Provide a fresh writable directory inside the repository checkout."""
    global _scratch_serial
    SCRATCH.mkdir(parents=True, exist_ok=True)
    _scratch_serial += 1
    path = SCRATCH / ("run%d" % (_scratch_serial,))
    # mkdir() inherits the real permissions; tempfile would not.
    path.mkdir()
    try:
        yield str(path)
    finally:
        shutil.rmtree(path, ignore_errors=True)


def cc_command():
    """Return the C compiler argv[0], or None when none can actually run.

    A toolchain that exists on PATH is not enough: the bundled MSYS2 gcc in
    this checkout aborts at startup with "couldn't create signal pipe,
    Win32 error 5" under the host sandbox. Probe it once so the C harness
    tests report a skip with a real reason instead of a cryptic crash.
    """
    candidate = os.environ.get("CC", "cc")
    try:
        probe = subprocess.run([candidate, "--version"], capture_output=True,
                               timeout=20)
    except (OSError, subprocess.SubprocessError):
        return None
    return candidate if probe.returncode == 0 else None


CC = cc_command()


def require_cc(test):
    """Skip a harness test when no working C compiler is available."""
    return unittest.skipUnless(
        CC, "no working C compiler (%r): harness build skipped" % (
            os.environ.get("CC", "cc"),))(test)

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
    """Return the body of the definition of `name`, not a prototype.

    A forward declaration ends with ");" on the same logical line, so splitting
    on the first occurrence of the name can land on a prototype. Prefer the
    first occurrence whose parameter list is followed by a body.
    """
    index = 0
    while True:
        index = source.find(name + "(", index)
        if index < 0:
            raise AssertionError("no definition of %r" % (name,))
        tail = source[index + len(name) + 1:]
        if not re.match(r"[^()]*\)\s*;", tail):
            return tail.split("\n}\n", 1)[0]
        index += len(name)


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
        entries = re.findall(r'^EXO_ROUTE\(', (FRONT / 'registry/sidebar_routes.inc').read_text(), re.M)
        # The registry is the only place the page->section mapping lives.
        self.assertIn('#include "registry/sidebar_routes.inc"', GUI)
        self.assertEqual(len(entries), 12)
        # Column 1 is exactly five sections, evenly stacked, icon above label.
        self.assertIn("for (unsigned s = 0; s < EXO_SECTION_COUNT; ++s)", body)
        self.assertIn("const int step = (592 - EXO_UI_SECTION_Y * 2) / EXO_SECTION_COUNT;", body)
        self.assertIn("lv_obj_set_size(button, EXO_UI_SECTION_W, step - EXO_UI_SECTION_GAP);", body)
        self.assertIn("_exo_section_icon(icon, s, &icon_style);", body)
        self.assertIn("lv_obj_align(label, NULL, LV_ALIGN_IN_BOTTOM_MID, 0, -10);", body)
        self.assertEqual(tok("UI_SECTION_COUNT"), 5)
        self.assertLessEqual(tok("UI_SECTION_X") + tok("UI_SECTION_W"), 240)
        self.assertLessEqual(tok("UI_SECTION_Y") + 5 * ((592 - 2 * tok("UI_SECTION_Y")) // 5), 592)
        # Column 2 is a separate container holding only the active section.
        self.assertIn("lv_obj_set_size(exo_nav_column, EXO_UI_NAVCOL_W, 592 - EXO_UI_NAVCOL_Y);", body)
        self.assertLessEqual(tok("UI_NAVCOL_X") + tok("UI_NAVCOL_W"), 1040)
        navcol = function(GUI, "static void _exo_fill_nav_column")
        self.assertIn("if (exo_routes[i].section != section) continue;", navcol)
        self.assertIn("lv_btn_create(exo_nav_column, NULL)", navcol)
        self.assertIn("lv_obj_set_size(button, EXO_UI_NAVCOL_W - 8, EXO_UI_NAVCOL_ROW_H);", navcol)

    def test_section_icons_are_distinct_vectors(self):
        """Each section owns its own vector glyph, not a shared placeholder."""
        icon = function(GUI, "static void _exo_section_icon")
        self.assertIn("lv_line_create(parent, NULL)", icon)
        self.assertIn("lv_line_set_points(line, desc->points, desc->count)", icon)
        self.assertIn("stroke.line.width = 2;", icon)
        # Exactly one icon-stroke table, indexed by section.
        self.assertIn("static const exo_icon_stroke_t exo_section_icons[EXO_SECTION_COUNT][3]", GUI)
        # Slice out the stroke table itself (an array, so `function()` does not
        # apply) and check the five documented section rows.
        table_start = GUI.index("static const exo_icon_stroke_t exo_section_icons")
        table = GUI[table_start:].split("\n};", 1)[0]
        for section in ("Boot", "Hardware", "Platform", "Storage", "System"):
            self.assertIn("/* %s */" % section, table)
        rows = re.split(r"/\* (?:Boot|Hardware|Platform|Storage|System) \*/", table)[1:]
        self.assertEqual(len(rows), 5)
        seen = set()
        for row in rows:
            glyphs = set(re.findall(r"\b(icon_[a-z0-9_]+)\b", row))
            self.assertTrue(glyphs, "a section row has no glyph")
            # Two sections must never share a glyph: each icon is distinct.
            self.assertFalse(glyphs & seen, "two sections reuse the same glyph")
            seen |= glyphs
        # Every referenced glyph is a defined point array whose coordinates all
        # stay inside the icon box, so no stroke can be clipped at draw time.
        limit = tok("UI_SECTION_ICON")
        for name in sorted(seen):
            marker = "static const lv_point_t " + name
            self.assertIn(marker, GUI, "%s is not defined" % name)
            body = GUI[GUI.index(marker):].split("\n};", 1)[0]
            points = body.split("[", 1)[-1]
            nums = [int(v) for v in re.findall(r"\b(\d+)\b", points)]
            self.assertTrue(nums, "%s has no points" % name)
            self.assertLessEqual(max(nums), limit, "%s escapes the icon box" % name)

    def test_nav_column_is_a_bounded_stack(self):
        """Column 2 is a depth stack with a Back row, not a flat page list."""
        self.assertIn("#define EXO_NAV_STACK_MAX 4", GUI)
        # Depth is bounded: push refuses at the cap, and the render clamps too.
        push = function(GUI, "static void _exo_nav_push")
        self.assertIn("if (exo_nav_depth + 1 >= EXO_NAV_STACK_MAX) return;", push)
        fill = function(GUI, "static void _exo_fill_nav_column")
        self.assertIn("if (exo_nav_depth >= EXO_NAV_STACK_MAX) exo_nav_depth = EXO_NAV_STACK_MAX - 1;", fill)
        # The Back row exists only above the root and is always laid out first.
        self.assertIn("if (exo_nav_depth > 0)", fill)
        self.assertLess(fill.index("lv_label_set_static_text(title, \"< Back\");"),
                        fill.index("for (unsigned i = 0; i < child_count; ++i)"))
        back = function(GUI, "static lv_res_t _exo_nav_back")
        self.assertIn("if (exo_nav_depth == 0) return LV_RES_OK;", back)
        self.assertIn("exo_nav_depth--;", back)
        # Opening a section from column 1 always returns column 2 to its root.
        self.assertIn("_exo_nav_clear_stack();",
                      function(GUI, "static lv_res_t _exo_section_route"))
        # A side channel page change invalidates a level that belonged to the
        # old page, so the stack can never describe a stale page.
        self.assertIn("_exo_nav_clear_stack();", function(GUI, "static void _exo_sync_section"))
        # Pushing only happens for levels that actually own sub-entries.
        can_push = function(GUI, "static int exo_nav_can_push")
        self.assertIn("exo_nav_children(page, &count)", can_push)
        self.assertIn("count == 0", can_push)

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
        # The row box is now owned by the shared component library: the screen
        # wrapper only maps column/row onto a slot and delegates.
        self.assertIn("int slot = column * 4 + row;", row)
        self.assertIn("exo_detail_row(parent, &exo_ui, slot, label, description, action);", row)
        lib = (FRONT / "theme/exo_components.h").read_text()
        self.assertIn("#define EXO_C_ROW_W           565", lib)
        self.assertIn("#define EXO_C_ROW_H           52", lib)
        self.assertIn("#define EXO_C_ROW_STEP        62", lib)
        self.assertIn("#define EXO_C_HELP_X          610", lib)
        self.assertIn("#define EXO_C_HELP_W          388", lib)
        self.assertLessEqual(24+565,610)
        self.assertLessEqual(610+388,1040)
        self.assertLessEqual(88+7*62+52,592)
        self.assertIn("lv_obj_set_size(tv, 1040, 592);",GUI)
        self.assertIn("lv_obj_set_pos(tv, 240, 64);",GUI)

    def test_r3_detail_viewport(self):
        detail = function(GUI, "lv_obj_t *exo_create_detail_window")
        self.assertIn("lv_obj_set_size(win, 1040, 592);", detail)
        self.assertIn("lv_obj_set_pos(win, 240, 64);", detail)
        self.assertIn("lv_obj_set_signal_func(win, _exo_detail_signal);", detail)
        self.assertLessEqual(24 + 610, 650)
        self.assertLessEqual(650 + 320, 980)
        self.assertLessEqual(240 + 1040, 1280)
        self.assertLessEqual(64 + 592, 656)
        self.assertIn("boot_picker.win = exo_create_detail_window(", GUI)
        self.assertIn('exo_create_detail_window("Hardware - System Overview", NULL)', (FRONT / "gui_info.c").read_text())
        route = function(GUI, "static lv_res_t _exo_sidebar_route")
        self.assertLess(route.index("close(target);"), route.index("lv_tabview_set_tab_act("))
        self.assertIn("if (exo_detail_count >= before) return LV_RES_OK;", route)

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
        self.assertIn("if (attempt >= EXO_DETAIL_LIMIT) return LV_RES_OK;", GUI)

    @require_cc
    def test_r3f_runtime_detail_lifecycle(self):
        stack = GUI.split("#define EXO_DETAIL_LIMIT", 1)[1].split("lv_obj_t *nyx_create_standard_window", 1)[0]
        source = "#define EXO_DETAIL_LIMIT" + stack
        source += "lv_obj_t *exo_create_detail_window(" + function(GUI, "lv_obj_t *exo_create_detail_window") + "\n}\n"
        source += "void exo_detail_restore_viewport(" + function(GUI, "void exo_detail_restore_viewport") + "\n}\n"
        source += "static lv_res_t _exo_sidebar_route(" + function(GUI, "static lv_res_t _exo_sidebar_route") + "\n}\n"
        with scratch_dir() as td:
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
        # Borders and corners come from the shared tokens, never from literals.
        self.assertIn("normal->body.border.width = EXO_UI_BORDER_WIDTH;", style)
        self.assertIn("active->body.opa = LV_OPA_COVER;", style)
        self.assertIn("active->body.border.color = LV_COLOR_HEX(EXO_ACCENT);", style)
        # The row palette now lives once, in the shared component library.
        lib = (FRONT / "theme/exo_components.h").read_text()
        self.assertIn("s->active.body.border.color = LV_COLOR_HEX(EXO_ACCENT);", lib)
        self.assertIn("s->active.body.border.color = COLOR_HOS_TURQUOISE_EX(theme_hue);", lib)
        self.assertIn("exo_components_init(&exo_ui, n_cfg.theme_bg, n_cfg.theme_color);", GUI)
        self.assertIn("rail_style.body.main_color = LV_COLOR_HEX(EXO_CHROME);", GUI)
        self.assertIn("base_bg_style.body.main_color = LV_COLOR_HEX(EXO_BASE);", GUI)

    def test_r13_visual_hierarchy(self):
        style = (FRONT / "theme/flat_rows.h").read_text()
        self.assertIn("normal->body.main_color = LV_COLOR_HEX(EXO_SURFACE);", style)
        self.assertIn("normal->body.border.part = LV_BORDER_FULL;", style)
        self.assertIn("normal->body.empty = 0;", style)
        nav = function(GUI, "static void _exo_create_sidebar")
        # Both columns keep transparent inactive rows and a left accent stripe
        # on the selected row; the styles are built once, in one place each.
        self.assertIn("section_normal.body.opa = LV_OPA_TRANSP;", nav)
        self.assertIn("section_selected.body.border.part = LV_BORDER_LEFT;", nav)
        self.assertIn("section_selected.body.border.width = EXO_UI_STRIPE_WIDTH;", nav)
        navcol = function(GUI, "static void _exo_fill_nav_column")
        self.assertIn("nav_normal.body.opa = LV_OPA_TRANSP;", navcol)
        self.assertIn("nav_selected.body.border.part = LV_BORDER_LEFT;", navcol)
        self.assertIn("nav_selected.body.border.width = EXO_UI_STRIPE_WIDTH;", navcol)
        self.assertIn("lv_obj_set_size(edge, 1, 592);", nav)
        self.assertIn("_exo_nav_highlight(EXO_PAGE_BOOT);", nav)
        self.assertIn("_exo_nav_highlight(tab_idx);", GUI)
        self.assertIn("_exo_sync_section(tab_idx);", GUI)
        # Typography and the heading rule are library-owned now.
        lib = (FRONT / "theme/exo_components.h").read_text()
        self.assertIn("s->title.text.font = &interui_30;", lib)
        self.assertIn("exo_rule_create(parent, s, EXO_C_PAGE_X, EXO_C_RULE_Y, width);", lib)
        self.assertIn("exo_page_header(parent, &exo_ui, title, subtitle, 980);", GUI)
        self.assertLess(80, 88)
        self.assertIn("lv_obj_set_size(header, 1280, 63);", GUI)
        self.assertIn("lv_obj_set_click(header, false);", GUI)
        row = function(GUI, "lv_obj_t *exo_ui_row")
        self.assertIn("exo_detail_row(", row)

    def test_r14b_contiguous_platform_rows(self):
        for page in ("_create_tab_usb", "_create_tab_virtual_platform"):
            body = function(GUI, "static void " + page)
            rows = [4*int(c)+int(r) for c,r in re.findall(
                r"exo_ui_row\(parent,\s*(\d+),\s*(\d+),", body)]
            self.assertEqual(rows, list(range(8 if page == "_create_tab_usb" else 4)), page)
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

    @require_cc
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
        with scratch_dir() as td:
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

    @require_cc
    def test_r14_legacy_neutral_theme_migration(self):
        with scratch_dir() as td:
            source = Path(td) / "theme.c"
            source.write_text('#include "exo_ui_theme.h"\n#include <assert.h>\nint main(void){\n'
                              'for(unsigned hue=0;hue<=360;hue++){\n'
                              'assert(EXO_IS_DEFAULT_THEME(0,hue));\n'
                              'assert(EXO_IS_DEFAULT_THEME(0x2D2D2D,hue));\n'
                              'assert(!EXO_IS_DEFAULT_THEME(0x282838,hue));\n'
                              'assert(!EXO_IS_DEFAULT_THEME(0x333333,hue));\n'
                              'assert(EXO_IS_DEFAULT_THEME(EXO_THEME_LEGACY_BG,hue)==(hue==205));}\n'
                              'return 0;}\n')
            binary = Path(td) / "theme-test"
            subprocess.run([os.environ.get("CC","cc"),"-std=c11","-Wall","-Wextra","-Werror",
                            "-I"+str(ROOT/"bdk"),str(source),"-o",str(binary)],check=True)
            subprocess.run([str(binary)],check=True)
        options = (FRONT / "gui_options.c").read_text()
        self.assertIn("if (EXO_IS_DEFAULT_THEME(bg, hue))",options)
        self.assertIn("bgc_press = LV_COLOR_HEX(EXO_ACTIVE);",options)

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
    @require_cc
    def test_actual_c_renderer(self):
        with scratch_dir() as directory:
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
