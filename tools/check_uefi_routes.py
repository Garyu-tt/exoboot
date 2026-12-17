#!/usr/bin/env python3
"""Source-level route inventory, not a firmware or hardware execution test."""
from pathlib import Path
import re
import os
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
FRONT = ROOT / "nyx/nyx_gui/frontend"
ROUTES = {
    "gui.c": (
        "_uefi_boot_manager", "_uefi_more_entries", "_create_mbox_payloads",
        "_uefi_setup", "_uefi_home", "_uefi_iso",
        "_uefi_disks", "create_win_emummc_tools",
        "_exo_save_frame", "_create_mbox_reload", "_create_mbox_reboot",
        "_create_mbox_poweroff", "exo_open_platform_overview", "exo_open_storage_maintenance",
        "action_ums_sd_read_only", "action_ums_sd", "exo_open_usb_tools", "_exo_remote_start",
    ),
    "gui_tools.c": (
        "create_window_backup_tool", "create_window_restore_tool",
        "create_window_sd_partition_manager", "create_window_emmc_partition_manager",
        "exo_open_usb_tools", "_create_window_unset_abit_tool",
        "_create_mbox_fix_touchscreen", "_create_mbox_autorcm_status",
        "_create_window_dump_pk12_tool",
    ),
    "gui_info.c": (
        "_create_window_bootrom_info_status", "_create_mbox_lockpick",
        "_create_window_hw_info_status", "_kfuse_dump_window_action",
        "_create_window_emmc_info_status", "_create_window_sdcard_info_status",
        "_create_window_battery_status",
    ),
    "gui_options.c": (
        "_autoboot_hide_delay_action", "_autoboot_delay_action",
        "auto_nogc_toggle", "auto_hos_poweroff_toggle",
        "_slider_brightness_action", "_update_r2p_action", "_create_window_nyx_colors", "_create_mbox_clock_edit", "_joycon_info_dump_action",
        "_home_screen_action", "_entries_columns_action", "_data_verification_action", "_save_nyx_options_action",
    ),
}


def c_code(source):
    """Mask comments/literals while keeping offsets for bounded function checks."""
    return re.sub(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'',
                  lambda match: " " * len(match.group()), source, flags=re.S)


def c_function(source, name):
    code = c_code(source)
    match = re.search(r"(?m)^[\w *]+\b" + re.escape(name) + r"\s*\([^;{}]*\)\s*\{", code)
    if not match:
        raise AssertionError("missing function definition: " + name)
    start, depth = match.end(), 1
    for pos in range(start, len(code)):
        if code[pos] == "{":
            depth += 1
        elif code[pos] == "}":
            depth -= 1
            if depth == 0:
                return source[start:pos]
    raise AssertionError("unclosed function definition: " + name)


class FirmwareRoutes(unittest.TestCase):
    def test_native_route_references(self):
        for file, callbacks in ROUTES.items():
            source = (FRONT / file).read_text()
            if file == "gui.c":
                source += "\n" + (FRONT / "registry/sidebar_routes.inc").read_text()
            if file == "gui_options.c":
                source += "\n" + (FRONT / "registry/setup_settings.inc").read_text()
            for callback in callbacks:
                with self.subTest(file=file, callback=callback):
                    self.assertRegex(source, r",\s*" + re.escape(callback) + r"\s*[})]")

    def test_vertical_shell_routes(self):
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("lv_tabview_set_btns_hidden(tv, true);", gui)
        self.assertIn("lv_tabview_set_sliding(tv, false);", gui)
        self.assertIn("lv_obj_set_size(tv, EXO_VIEW_W, EXO_VIEW_H);", gui)
        self.assertIn("lv_obj_set_pos(tv, EXO_RAIL_W, EXO_HEADER_H);", gui)
        nav = gui.split("static void _exo_create_sidebar", 1)[1].split("static lv_res_t _save_options_action", 1)[0]
        self.assertIn("EXO_ROOT_ROUTES(EXO_ROOT_ENTRY)", nav)
        self.assertNotIn('#include "registry/sidebar_routes.inc"', nav)
        self.assertIn("EXO_ROOT_ROUTES(EXO_ADD_ROOT)", gui)
        routes = (FRONT / "registry/root_routes.h").read_text()
        roots = re.findall(r'^\s*X\((EXO_ROOT_\w+),\s*"[^"]+",\s*"[^"]+"\)', routes, re.M)
        self.assertEqual(roots, ["EXO_ROOT_HOME", "EXO_ROOT_BOOT", "EXO_ROOT_DEVICE",
                                 "EXO_ROOT_CONNECTIONS", "EXO_ROOT_SETTINGS"])
        self.assertIn("page = exo_root_for_page(page);", gui)
        self.assertIn("EXO_CHILD_ROUTES(EXO_CHILD_ENTRY)", gui)
        self.assertIn("lv_btn_set_action(row, LV_BTN_ACTION_CLICK, _exo_sidebar_route);", gui)
        home = gui.split("static void _create_tab_home", 1)[1].split("static void _create_tab_management", 1)[0]
        self.assertEqual(home.count("exo_ui_row("), 4)
        self.assertNotIn("_create_mbox_poweroff", home)

    def test_r10_grouped_routes_and_stable_ids(self):
        gui = (FRONT / "gui.c").read_text()
        routes = (FRONT / "registry/sidebar_routes.inc").read_text()
        entries = re.findall(r'^EXO_ROUTE\((EXO_PAGE_\w+), "([^"]+)", "([^"]+)"\)$', routes, re.M)
        self.assertEqual([name for _,name,_ in entries], [
            "Overview","Boot","Hardware","Storage","Virtual Platform","Connectivity",
            "Remote Management","System Setup","Maintenance","Diagnostics","Security","Power"])
        self.assertEqual([group for _,_,group in entries], ["SYSTEM"]*4 + ["PLATFORM"]*3 + ["ADMINISTRATION"]*5)
        registry = (FRONT / "registry/root_routes.h").read_text()
        enum = re.search(r'enum\s*\{\s*EXO_PAGE_ABOUT,([^}]+)\};', registry).group(1)
        ids = ["EXO_PAGE_ABOUT"] + re.findall(r'EXO_(?:PAGE|ROOT)_\w+', enum)
        self.assertEqual(ids[:12], ["EXO_PAGE_ABOUT","EXO_PAGE_BOOT","EXO_PAGE_TOOLS","EXO_PAGE_HARDWARE",
                                   "EXO_PAGE_SETUP","EXO_PAGE_VIRTUAL","EXO_PAGE_USB","EXO_PAGE_MANAGEMENT",
                                   "EXO_PAGE_MAINTENANCE","EXO_PAGE_DIAGNOSTICS","EXO_PAGE_SECURITY","EXO_PAGE_POWER"])
        self.assertEqual(set(ids[:12]), {page for page,_,_ in entries})
        children = re.findall(r'^\s*X\((EXO_ROOT_\w+),\s*(EXO_PAGE_\w+),', registry, re.M)
        self.assertEqual(len(children), 12)
        self.assertEqual({page for _, page in children}, set(ids[:12]))
        self.assertNotIn("EXO_ROOT_HOME", {root for root, _ in children})
        self.assertEqual(ids[12:], ["EXO_ROOT_HOME","EXO_ROOT_BOOT","EXO_ROOT_DEVICE",
                                    "EXO_ROOT_CONNECTIONS","EXO_ROOT_SETTINGS","EXO_PAGE_COUNT"])
        creation = re.findall(r'lv_obj_t \*(tab_\w+) = lv_tabview_add_tab\(tv,', gui)
        self.assertEqual(creation, ["tab_about","tab_home","tab_tools","tab_info","tab_options","tab_virtual",
                                    "tab_usb","tab_management","tab_maintenance","tab_diagnostics","tab_security","tab_power"])
        self.assertIn("lv_tabview_set_tab_act(tv, EXO_ROOT_HOME, false);", gui)
        self.assertIn("return exo_tabview?lv_tabview_get_tab_act(exo_tabview):0xffffffffu;", gui)
        tools = (FRONT / "gui_tools.c").read_text()
        storage, security = tools.split("void create_tab_security(",1)
        self.assertNotIn("autorcm_btn = rcm;", storage)
        self.assertIn("autorcm_btn = rcm;", security)
        self.assertIn("if (h_cfg.rcm_patched)", security)
        self.assertIn("_create_mbox_autorcm_status", security)
        self.assertIn("_create_tab_about(lv_theme_get_current(), content);", gui)

    def test_five_root_registry_compiled(self):
        with tempfile.TemporaryDirectory() as td:
            binary = Path(td) / "root-routes"
            subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-Wall", "-Wextra",
                            "-Werror", "-pedantic", str(ROOT / "tests/test_nyx_root_routes.c"),
                            "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)

    def test_management_boot_has_no_pcie_mmio(self):
        gui = (FRONT / "gui.c").read_text()
        management = gui.split("static void _create_tab_management", 1)[1].split("static void _create_tab_power", 1)[0]
        self.assertNotIn("pr_bdk_", management)
        self.assertNotIn("pr_pad_", management)
        self.assertIn("diagnostics on request via MEAPI", management)

    def test_setup_subsections_keep_native_controls(self):
        source = (FRONT / "gui_options.c").read_text()
        self.assertIn("setup_panels[SETUP_COUNT]", source)
        self.assertIn("lv_obj_set_hidden(setup_panels[i], i != section);", source)
        self.assertIn("lv_obj_set_hidden(setup_panels[i], i != SETUP_INDEX);", source)
        self.assertIn("ext->idx = section;", source)
        for section in ("BOOT", "POWER", "INTERFACE"):
            self.assertRegex(source, r'\{ SETUP_' + section + r', "[^"]+",')
        self.assertIn("_setup_panel(parent, sections[i].id, sections[i].label);", source)
        for direction in ("up", "down"):
            self.assertRegex(source, r"_setup_step\(panel, [^;]+_setup_delay_" + direction + r", setting\);")
            self.assertRegex(source, r"_setup_step\(panel, [^;]+_setup_brightness_" + direction + r", setting\);")
        self.assertIn("if (v < setup_settings[SET_DELAY].maximum)", source)
        self.assertIn("_autoboot_delay_action(setup_delay);", source)
        self.assertIn("_slider_brightness_action(setup_backlight);", source)
        self.assertIn("lv_ddlist_set_fix_height(setup_delay, 250);", source)

    def test_declarative_settings_registry(self):
        source = (FRONT / "gui_options.c").read_text()
        self.assertIn('#include "registry/setup_settings.inc"', source)
        registry = (FRONT / "registry/setup_settings.inc").read_text()
        entries = re.findall(r'\[SET_\w+\] = \{ "([^"]+)"', registry)
        self.assertEqual(len(entries), 14)
        self.assertEqual(len(set(entries)), 14)
        for binding in ("autoboot", "bootwait", "autonogc", "updater2p", "autohosoff", "backlight"):
            self.assertIn("&h_cfg." + binding, registry)
        self.assertIn("SETUP_UINT, SETUP_BOOT_POLICY, &h_cfg.bootwait, 0, 20, 1", registry)
        self.assertIn("SETUP_UINT, SETUP_LIVE, &h_cfg.backlight, 30, 220, 10", registry)
        self.assertIn("setting->label, setting->help, setting->action", source)
        self.assertIn("lv_ddlist_set_action(setup_delay, setting->action);", source)
        self.assertIn("lv_slider_set_action(setup_backlight, setting->action);", source)
        self.assertIn("lv_bar_set_range(setup_backlight, setting->minimum, setting->maximum);", source)
        self.assertNotIn("nyx_generic_onoff_toggle(autoboot_btn)", source)

    def test_setup_context_focus_is_nonexecuting(self):
        source = (FRONT / "gui_options.c").read_text()
        gui = (FRONT / "gui.c").read_text()
        focus = c_function(source, "exo_setup_focus")
        describe = c_function(source, "_setup_describe")
        self.assertIn("if (setup_focus_bindings[i].button != button)", focus)
        self.assertIn("_setup_describe(setup_focus_bindings[i].setting);", focus)
        self.assertIn("lv_label_set_text(setup_context[setting->section], text);", describe)
        # Follow the extracted helper: focus may describe a setting, never dispatch it.
        for body, allowed in ((focus, {"for", "if", "_setup_describe"}),
                              (describe, {"s_printf", "lv_label_set_text"})):
            calls = set(re.findall(r"\b(\w+)\s*\(", c_code(body)))
            self.assertEqual(calls, allowed)
            self.assertNotIn("->action", body)
            self.assertNotRegex(body, r"\b(?:h_cfg|n_cfg)\s*\.")
        self.assertIn("lv_btn_set_action(button, LV_BTN_ACTION_PR, _setup_press_help);", source)
        self.assertIn("setup_focus_count = 0;", source)
        self.assertIn("exo_setup_focus(q.next);", gui)
        self.assertIn("exo_setup_focus(q.current);", gui)

    def test_interface_registry_migration(self):
        source = (FRONT / "gui_options.c").read_text()
        gui = (FRONT / "gui.c").read_text()
        self.assertNotIn("create_win_nyx_options(", source)
        for field in ("home_screen", "entries_5_col", "verification"):
            self.assertIn("&n_cfg." + field, (FRONT / "registry/setup_settings.inc").read_text())
        self.assertIn("SETUP_CHOICE", source)
        self.assertIn("boot_picker.page_size = n_cfg.entries_5_col ? 10 : EXO_BOOT_PAGE_SIZE;", gui)
        self.assertLess(6 + 9 * 43 + 38, 440)
        save = c_function(source, "_action_win_nyx_colors_save")
        self.assertIn("exo_interface_editor_finish(EXUI_THEME_SAVE)", save)
        refusal = re.search(r"if\s*\(result\s*!=\s*EXUI_OK\)\s*\{([^{}]*)\}", save).group(1)
        self.assertIn("_setup_notice(exui_result_text(result));", refusal)
        self.assertIn("return LV_RES_OK;", refusal)
        self.assertLess(save.index("return LV_RES_OK;"), save.index("color_test.window=NULL;"))
        self.assertLess(save.index("color_test.window=NULL;"), save.index("nyx_win_close_action(btn)"))
        for name in ("_action_win_nyx_colors_close", "exo_theme_editor_cleanup"):
            cancel = c_function(source, name)
            self.assertIn("exo_interface_editor_finish(EXUI_THEME_CANCEL)", cancel)
            self.assertNotIn("EXUI_THEME_SAVE", cancel)
            self.assertLess(cancel.index("EXUI_THEME_CANCEL"), cancel.index("color_test.window=NULL;"))

        # The shared owner now owns dirty admission, persistence and rollback.
        owner = (ROOT / "nyx/nyx_gui/interface_owner.c").read_text()
        compact = lambda text: re.sub(r"\s+", "", c_code(text))
        begin = compact(c_function(owner, "exo_interface_editor_begin"))
        dirty = "nyx_options_get_ini_changes_made()||exo_interface_dirty()"
        self.assertIn("if(" + dirty + ")returnEXUI_BUSY;", begin)
        self.assertLess(begin.index(dirty), begin.index("local_apply(EXUI_THEME_PREVIEW"))
        self.assertIn("if(theme.live.editing_origin)returnEXUI_BUSY;", begin)
        self.assertIn("exui_theme_owner_init(&theme,epoch,&values,NYX_THEME_FIELDS,persist_theme,NULL)", compact(owner))
        persist = compact(c_function(owner, "persist_theme"))
        self.assertIn("if(persisting||" + dirty + ")returnEXUI_BUSY;", persist)
        self.assertLess(persist.index(dirty), persist.index("n_cfg.theme_bg="))
        self.assertIn("intfailed=create_nyx_config_entry(false);persisting=NULL;", persist)
        self.assertIn("if(failed){n_cfg.theme_bg=old_bg;n_cfg.theme_color=old_hue;returnEXUI_IO;}", persist)
        finish = compact(c_function(owner, "exo_interface_editor_finish"))
        self.assertIn("if(operation!=EXUI_THEME_SAVE&&operation!=EXUI_THEME_CANCEL)returnEXUI_INVALID;", finish)
        self.assertIn("local_apply(operation,0,NULL)", finish)
        self.assertIn("if(result==EXUI_OK)local_editor_alive=0;", finish)
        local = compact(c_function(owner, "local_apply"))
        self.assertIn("request.operation=operation;request.expected=theme.live.version;", local)
        self.assertIn("returnexui_theme_apply(&theme,&request,&event);", local)
        theme = (ROOT / "exoboot/interface/theme.c").read_text()
        apply = compact(c_function(theme, "exui_theme_apply"))
        self.assertIn("q->operation==EXUI_THEME_CANCEL)next=o->saved;", apply)
        self.assertIn("save=q->operation==EXUI_THEME_SAVE||q->operation==EXUI_THEME_RESTORE;", apply)
        self.assertIn("if(save){if(!o->persist)returnEXUI_READ_ONLY;", apply)
        self.assertLess(apply.index("o->persist(o->persist_context"), apply.index("if(result!=EXUI_OK)returnresult;"))
        self.assertLess(apply.index("if(result!=EXUI_OK)returnresult;"), apply.index("o->saved=next;"))
        self.assertLess(apply.index("o->saved=next;"), apply.index("o->live.values=next;"))
        for body in (save, c_function(source, "_action_win_nyx_colors_close")):
            self.assertNotIn("reload_nyx(", body)
            self.assertNotIn("create_nyx_config_entry(", body)
        config = (ROOT / "nyx/nyx_gui/config.c").read_text()
        self.assertEqual(config.count("puts_failed || write_failed || sync_failed || close_failed"), 2)

    def test_native_file_picker_and_wizard_contract(self):
        gui = (FRONT / "gui.c").read_text()
        emu = (FRONT / "gui_emummc_tools.c").read_text()
        part = (FRONT / "gui_tools_partition_manager.c").read_text()
        picker = (FRONT / "overlays/file_picker.h").read_text()
        wizard = (FRONT / "overlays/wizard.h").read_text()
        self.assertIn("exo_file_picker_style(list);", gui)
        self.assertIn("lv_list_add(list, NULL, filelist->name[i], launch_payload);", gui)
        self.assertIn("No payloads found in bootloader/payloads.", gui)
        self.assertIn("exo_file_picker_style(list_sd_based);", emu)
        self.assertIn("lv_list_add(list_sd_based, NULL, path, _save_file_emummc_cfg_action);", emu)
        self.assertNotIn("lv_list_add(", picker)
        self.assertIn("exo_modal_create(width)", wizard)
        self.assertIn("exo_modal_present(mbox);", wizard)
        self.assertEqual(part.count("exo_wizard_create("), 2)
        self.assertEqual(part.count("exo_wizard_present(mbox);"), 2)
        self.assertIn("Warning: This will partition the SD Card!", part)
        self.assertIn("The USER partition will also be formatted!", part)
        self.assertIn("if (part_info.backup_possible)", part)
        option = part.split("static lv_res_t _create_mbox_partitioning_option1(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("return LV_RES_OK;", option)
        self.assertIn("nyx_mbox_action(btns, txt);", option)

    def test_progress_status_presentation_only(self):
        progress = (FRONT / "widgets/progress.h").read_text()
        status = (FRONT / "widgets/status.h").read_text()
        self.assertIn("lv_obj_set_click(bar, false);", progress)
        self.assertNotIn("lv_bar_set_value(", progress)
        self.assertNotIn("lv_bar_set_range(", progress)
        for file in ("widgets/exo_operation.c", "gui_info.c", "gui_tools_partition_manager.c"):
            source = (FRONT / file).read_text()
            self.assertEqual(source.count("exo_progress_style(bar);"), 1)
        emmc = (FRONT / "gui_emmc_tools.c").read_text()
        for rgb in ("0x005a47", "0x00FFC9", "0x755000", "0xFFAE00", "0xF0F0F0"):
            self.assertIn(rgb, emmc)
        self.assertIn("bar_white_bg = exo_progress_track();", emmc)
        self.assertIn("lv_label_set_text(label, message);", status)
        self.assertNotIn("strstr(", status)
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("exo_status_set(exo_remote_status, EXO_STATUS_ACTIVE,", gui)
        self.assertIn("exo_status_set(wlan, EXO_STATUS_UNAVAILABLE,", gui)

    def test_shared_modal_preserves_native_action_ownership(self):
        gui = (FRONT / "gui.c").read_text()
        options = (FRONT / "gui_options.c").read_text()
        modal = (FRONT / "overlays/exo_modal.c").read_text()
        for source, name, callback in (
            (gui, "_create_mbox_reload", "reload_action"),
            (gui, "_create_mbox_reboot", "_reboot_action"),
            (gui, "_create_mbox_reboot_ofw", "_reboot_ofw_action"),
            (gui, "_create_mbox_poweroff", "_poweroff_action"),
            (gui, "nyx_check_ini_changes", "_create_mbox_save_changes_action"),
            (gui, "_nyx_sd_card_issues_warning", "nyx_mbox_action"),
            (options, "_setup_confirm", "_setup_confirm_changes"),
        ):
            body = source.split(name + "(", 1)[1].split("\n}", 1)[0]
            self.assertIn("exo_modal_create(", body)
            self.assertIn("exo_modal_present(mbox);", body)
            self.assertIn("lv_mbox_add_btns(", body)
            self.assertIn(callback, body)
            self.assertLess(body.index("lv_mbox_add_btns("), body.index("exo_modal_present("))
        self.assertIn("lv_obj_set_click(bg, true);", modal)
        self.assertIn("lv_mbox_create(bg, NULL)", modal)
        self.assertIn("LV_MBOX_STYLE_BTN_INA", modal)
        self.assertNotIn("lv_mbox_set_action(", modal)
        self.assertIn("lv_obj_del(dark_bg);", gui)

    def test_persistent_setup_tabs(self):
        source = (FRONT / "gui_options.c").read_text()
        widget = (FRONT / "widgets/tabs.h").read_text()
        body = source.split("static void _setup_tabs_create(", 1)[1].split("static lv_obj_t *_setup_panel(", 1)[0]
        entries = re.findall(r'\{ (SETUP_\w+), "[^"]+" \}', body)
        self.assertEqual(len(entries), 5)
        self.assertEqual(len(set(entries)), 5)
        self.assertIn("_setup_tabs_create(panel, section);", source)
        self.assertIn("tabs[i].section == current", body)
        self.assertIn("lv_obj_set_click(line, false);", widget)
        tokens = dict((k, int(v)) for k,v in re.findall(r'#define EXO_SETUP_TAB_(\w+) (\d+)', widget))
        self.assertLessEqual(tokens["X"] + 4 * tokens["STEP"] + tokens["W"], 1040)
        self.assertLessEqual(tokens["Y"] + tokens["H"], 88 + 62)

    def test_select_slider_widget_contract(self):
        source = (FRONT / "gui_options.c").read_text()
        select = (FRONT / "widgets/select.h").read_text()
        slider = (FRONT / "widgets/slider.h").read_text()
        self.assertIn("exo_select_style(setup_delay);", source)
        self.assertIn("exo_slider_style(setup_backlight);", source)
        self.assertIn("exo_select_value_render(setup_choices[i].value, value);", source)
        self.assertIn("setup_choice_count = 0;", source)
        self.assertIn("lv_obj_set_click(value, false);", select)
        self.assertIn("opened.body.opa = LV_OPA_COVER;", select)
        self.assertIn("lv_slider_set_knob_in(obj, true);", slider)
        self.assertNotIn("lv_slider_set_action(", slider)
        self.assertNotIn("lv_ddlist_set_action(", select)

    def test_toggle_single_input_owner(self):
        source = (FRONT / "gui_options.c").read_text()
        widget = (FRONT / "widgets/toggle.h").read_text()
        registry = (FRONT / "registry/setup_settings.inc").read_text()
        self.assertEqual(registry.count("SETUP_BOOL"), 3)
        self.assertIn("lv_obj_set_click(sw, false);", widget)
        self.assertNotIn("lv_sw_set_action(", widget)
        self.assertIn("exo_toggle_render(setup_toggles[i].indicator, value);", source)
        self.assertIn("setup_toggle_count = 0;", source)
        self.assertIn("if (setting->kind == SETUP_BOOL)", source)
        self.assertIn("lv_obj_set_size(sw, 74, 34);", widget)
        self.assertIn("enabled ? 44 : 4", widget)
        self.assertIn("lv_obj_set_click(knob, false);", widget)

    def test_setup_save_discard_contract(self):
        source = (FRONT / "gui_options.c").read_text()
        gui = (FRONT / "gui.c").read_text()
        fields = ("autoboot", "autoboot_list", "bootwait", "backlight",
                  "autohosoff", "autonogc", "updater2p")
        for field in fields:
            self.assertIn(f"setup_saved.{field} = h_cfg.{field};", source)
            self.assertIn(f"h_cfg.{field} = setup_saved.{field};", source)
            self.assertIn(f"setup_saved.{field} != h_cfg.{field}", source)
        discard = source.split("void exo_setup_discard_changes(void)", 1)[1].split(
            "static void _setup_restore_defaults", 1)[0]
        self.assertIn("_setup_refresh_widgets();", discard)
        defaults = source.split("static void _setup_restore_defaults(void)", 1)[1].split(
            "static lv_res_t _setup_confirm_changes", 1)[0]
        self.assertNotRegex(defaults, r"^\s*set_default_configuration\(",)
        self.assertNotIn("create_config_entry(", defaults)
        self.assertIn("h_cfg.autohosoff = h_cfg.t210b01 ? 1 : 0;", defaults)
        prompt = gui.split("void nyx_check_ini_changes()", 1)[1].split(
            "static lv_res_t _show_hide_save_button", 1)[0]
        self.assertNotIn("nyx_options_clear_ini_changes_made();", prompt)
        self.assertIn('"Save", "Discard", "Keep editing"', prompt)
        self.assertIn("else if (btn_idx == 1)", gui)
        self.assertIn("if (tab_idx != EXO_PAGE_SETUP)", gui)
        config = (ROOT / "nyx/nyx_gui/config.c").read_text()
        self.assertIn("puts_failed || write_failed || sync_failed || close_failed", config)

    def test_interface_discard_and_clock_draft(self):
        source = (FRONT / "gui_options.c").read_text()
        gui = (FRONT / "gui.c").read_text()
        for field in ("home_screen", "entries_5_col", "verification", "timeoffset", "timedst"):
            self.assertIn(f"interface_saved.{field} = n_cfg.{field};", source)
            self.assertIn(f"n_cfg.{field} = interface_saved.{field};", source)
            self.assertIn(f"interface_saved.{field} != n_cfg.{field}", source)
        self.assertIn("max77620_rtc_set_epoch_offset(n_cfg.timeoffset == 1 ? 0 : (int)n_cfg.timeoffset);", source)
        defaults = source.split("static void _setup_restore_defaults(void)", 1)[1].split("static lv_res_t _setup_confirm_changes", 1)[0]
        self.assertNotIn("n_cfg.timeoffset =", defaults)
        self.assertNotIn("n_cfg.theme_bg =", defaults)
        self.assertIn("n_cfg.verification = 1;", defaults)
        toggle = source.split("static lv_res_t _action_auto_dst_toggle", 1)[1].split("static const u32 month_days", 1)[0]
        self.assertIn("clock_draft_dst = !clock_draft_dst;", toggle)
        self.assertNotIn("n_cfg.timedst =", toggle)
        self.assertNotIn("max77620_rtc_set_auto_dst(", toggle)
        apply = source.split("static lv_res_t _action_clock_edit(", 1)[1].split("static lv_res_t _action_clock_edit_save", 1)[0]
        self.assertLess(apply.index("if (btn_idx == 1)"), apply.index("n_cfg.timedst = clock_draft_dst;"))
        self.assertIn("day = !(year % 4) ? 29 : 28;", apply)
        self.assertIn("max77620_rtc_set_epoch_offset(0);", apply)
        prompt = gui.split("void nyx_check_ini_changes()", 1)[1].split("static lv_res_t _show_hide_save_button", 1)[0]
        self.assertIn("if (nyx_options_get_ini_changes_made() || exo_interface_dirty())", prompt)

    def test_specialist_editor_step_controls(self):
        source = (FRONT / "gui_options.c").read_text()
        theme = source.split("static lv_res_t _create_window_nyx_colors", 1)[1].split("typedef struct _time_edit_obj_t", 1)[0]
        for callback in ("_preset_hue_action", "_slider_hue_action", "_slider_r_action",
                         "_slider_g_action", "_slider_b_action", "_preset_bg_apply",
                         "_preset_bg_black", "_preset_bg_reset"):
            self.assertIn(callback, theme)
        self.assertIn("lv_obj_set_pos(h2, 690, 122);", theme)
        self.assertNotIn("Lorem ipsum", theme)
        self.assertIn("exo_interface_editor_begin()", theme)
        self.assertIn("_render_nyx_color(true);", theme)
        self.assertNotIn("_show_new_nyx_color(", theme)
        preview = c_function(source, "_show_new_nyx_color")
        self.assertIn("exo_interface_editor_legacy(color_test.bg,color_test.hue)", preview)
        self.assertLess(preview.index("if (result!=EXUI_OK)"), preview.index("_render_nyx_color(update_bg);"))
        owner = (ROOT / "nyx/nyx_gui/interface_owner.c").read_text()
        legacy = c_function(owner, "exo_interface_editor_legacy")
        self.assertIn("theme.live.editing_origin!=local_origin", legacy)
        self.assertIn("theme.live.transaction!=local_transaction", legacy)
        self.assertIn("local_apply(EXUI_THEME_PREVIEW,NYX_THEME_FIELDS,&values)", legacy)
        step = source.split("static lv_res_t _theme_step", 1)[1].split("static lv_res_t _create_window_nyx_colors", 1)[0]
        self.assertIn("lv_slider_get_min_value(slider)", step)
        self.assertIn("lv_slider_get_max_value(slider)", step)
        self.assertIn("return action ? action(slider) : LV_RES_OK;", step)
        self.assertLess(608 + 48, 690)
        self.assertLessEqual(690 + 260, 980)
        self.assertLessEqual(122 + 400, 572)
        clock = source.split("static lv_res_t _clock_step", 1)[1].split("void first_time_clock_edit", 1)[0]
        self.assertIn("static const unsigned counts[] = { CLOCK_MAX_YEAR - CLOCK_MIN_YEAR + 1, 12, 31, 24, 60 };", clock)
        self.assertIn("if (next < 0 || next >= (int)counts[field])", clock)
        self.assertIn("_action_date_validation(fields[field]);", clock)
        self.assertIn("lv_obj_set_size(h1, 940, 220);", clock)
        self.assertIn('static const char *names[] = { "Year", "Month", "Day", "Hour", "Minute" };', clock)
        self.assertIn("btn ? _action_clock_edit : _action_clock_edit_save", clock)
        self.assertLessEqual(10 + 4 * 184 + 174, 940)
        self.assertLessEqual(166 + 44, 220)

    def test_config_recovery_paths(self):
        config = (ROOT / "nyx/nyx_gui/config.c").read_text()
        for domain in ("MAIN", "NYX"):
            self.assertIn(f"exo_config_recover(EXO_{domain}_INI, EXO_{domain}_BAK)", config)
            self.assertIn(f"f_open(&fp, EXO_{domain}_TMP, FA_WRITE | FA_CREATE_ALWAYS)", config)
            self.assertIn(f"exo_config_commit(EXO_{domain}_INI, EXO_{domain}_TMP, EXO_{domain}_BAK)", config)
        self.assertEqual(config.count("f_sync(&fp)"), 2)
        for path in ("bootloader/main.c", "nyx/nyx_gui/nyx.c", "nyx/nyx_gui/frontend/gui.c"):
            self.assertIn("exo_config_read_path(EXO_MAIN_INI, EXO_MAIN_BAK)", (ROOT / path).read_text())
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("bool interface_pending = exo_interface_dirty();", gui)
        self.assertIn("interface_failed = exo_interface_save();", gui)
        options = (FRONT / "gui_options.c").read_text()
        save = options.split("int exo_interface_save(void)", 1)[1].split("static lv_res_t _save_nyx_options_action", 1)[0]
        self.assertLess(save.index("if (create_nyx_config_entry(true))"), save.index("_interface_capture_saved();"))

    def test_explicit_backup_restore_modes(self):
        source = (FRONT / "gui_emmc_tools.c").read_text()
        for mode, value in (("backup", "false"), ("restore", "true")):
            self.assertRegex(source, r"create_window_" + mode +
                             r"_tool\([^)]*\)\s*\{[^}]*return _open_backup_restore\(" +
                             value + r"\);")
        self.assertNotIn("create_window_backup_restore_tool", source)

    def test_storage_manager_explicit_routes(self):
        tools = (FRONT / "gui_tools.c").read_text()
        page = tools.split("void create_tab_tools(", 1)[1]
        for callback in ("create_window_backup_tool", "create_window_restore_tool",
                         "create_window_sd_partition_manager", "create_window_emmc_partition_manager",
                         "create_win_emummc_tools", "exo_open_usb_tools"):
            self.assertRegex(page, r",\s*" + callback + r"\);")
        self.assertNotIn("LV_BTN_ACTION_LONG_PR", page)
        self.assertIn("autorcm_btn = rcm;", page)
        self.assertNotIn("touchpad", page)

    def test_backup_restore_explicit_target_and_safety(self):
        s = (FRONT / "gui_emmc_tools.c").read_text()
        self.assertIn("if (!nyx_emmc_check_battery_enough())", s)
        self.assertIn("emmc_tool_gui_ctxt.raw_emummc = emmc_btn_ctxt.raw_emummc;", s)
        self.assertIn("restore_emmc_selected(type, &emmc_tool_gui_ctxt);", s)
        self.assertIn("dump_emmc_selected(type, &emmc_tool_gui_ctxt);", s)
        self.assertIn("emmc_btn_ctxt.restore ? PART_GP_ALL : PART_SYSTEM", s)
        self.assertIn("_emmc_target_enabled(emmc_btn_ctxt.emmc_sys, !raw);", s)
        self.assertIn("_emmc_target_enabled(emmc_btn_ctxt.emmc_usr, !raw);", s)
        self.assertIn("!emmc_btn_ctxt.raw_emummc && !emmc_btn_ctxt.restore", s)
        self.assertNotIn("char *win_label = lv_label_get_text", s)
        backend = (FRONT / "fe_emmc_tools.c").read_text().split("void restore_emmc_selected(", 1)[1]
        self.assertLess(backend.index("if (!(btn_wait() & BTN_POWER))"), backend.index("if (sd_mount())"))

    def test_emummc_manager_preserves_native_workflows(self):
        s = (FRONT / "gui_emummc_tools.c").read_text().split("lv_res_t create_win_emummc_tools(", 1)[1]
        for callback in ("_create_change_emummc_window", "_create_mbox_emummc_create",
                         "_create_mbox_emummc_migrate"):
            self.assertRegex(s, r",\s*" + callback + r"\);")
        self.assertIn("emummc_manage_window = win;", s)
        self.assertIn("emummc_tools = create_win_emummc_tools;", s)
        self.assertIn("load_emummc_cfg(&emu_info);", s)
        for button in ("change", "create", "migrate"):
            self.assertIn("lv_obj_set_click(" + button + ", false);", s)
        self.assertIn("emu_info.nintendo_path", s)

    def test_partition_step_controls_keep_native_callbacks(self):
        s = (FRONT / "gui_tools_partition_manager.c").read_text()
        self.assertIn("partition_sliders[3]", s)
        self.assertIn("lv_slider_get_min_value(slider)", s)
        self.assertIn("lv_slider_get_max_value(slider)", s)
        self.assertIn("return action ? action(slider) : LV_RES_OK;", s)
        self.assertIn("slot == 1 ? 8 : slot == 2 ? 4 : 0", s)
        for slot, name in enumerate(("emu", "l4t", "and")):
            self.assertIn("lv_slider_set_action(slider_" + name + ", _action_slider_" + name + ");", s)
            self.assertIn("_partition_step_buttons(h1, slider_" + name + ", " + str(slot), s)
        self.assertIn("LV_BTN_ACTION_CLICK, _create_mbox_partitioning_next", s)
        self.assertIn("Review partition changes", s)
        self.assertIn("part_info.and_size ? (part_info.and_size - AND_SYS_SIZE_MB) >> 10 : 0", s)
        self.assertLess(280 + 350, 650)
        self.assertLess(708 + 48, 790)

    def test_read_only_platform_overview(self):
        s = (FRONT / "gui_info.c").read_text()
        overview = s.split("lv_res_t exo_open_platform_overview(", 1)[1].split("void create_tab_info(", 1)[0]
        for name in ("ICOSA", "IOWA", "HOAG", "AULA"):
            self.assertIn("FUSE_NX_HW_TYPE_" + name, overview)
        for reg in ("RepSOC", "VCELL", "Current"):
            self.assertIn("max17050_get_property(MAX17050_" + reg, overview)
        self.assertIn('strcpy(value, "Unavailable");', overview)
        self.assertNotIn("sd_mount(", overview)
        self.assertNotIn("f_open(", overview)
        self.assertIn('Snapshot at open.', overview)
        self.assertIn('System Overview", EXO_HELP_READ "Model, SoC and battery readings.", exo_open_platform_overview', s)

    def test_guest_execution_not_exposed(self):
        source = (FRONT / "gui.c").read_text()
        self.assertRegex(source, r'"Skrillex Guest Execution",\s*EXO_HELP_UNAVAILABLE\s*"[^"]+",\s*NULL\)')
        self.assertIn("lv_obj_set_click(guest, false);", source)
        self.assertIn("lv_btn_set_state(guest, LV_BTN_STATE_INA);", source)
        self.assertNotIn("exo_dashboard", source)

    def test_controller_focus_keeps_native_dispatch(self):
        source = (FRONT / "gui.c").read_text()
        focus = source.split("static void _exo_find_focus(", 1)[1].split(
            "static bool _jc_virt_mouse_read_raw(", 1)[0]
        self.assertIn("_exo_live_hit(x, y) == obj", focus)
        self.assertIn("_exo_selectable(obj)", focus)
        self.assertIn("jc_drv_ctx.dpad_focus = q.next;", focus)
        self.assertNotIn("lv_btn_get_action(", focus)
        self.assertIn("if (jc_drv_ctx.dpad_block_press)", source)
        self.assertIn("lv_btn_get_state(obj) != LV_BTN_STATE_INA", source)

    def test_usb_service_modes(self):
        source = (FRONT / "gui_tools.c").read_text()
        self.assertIn("usbs.ro = read_only;", source)
        self.assertRegex(source, r"action_ums_sd_read_only\([^)]*\)\s*\{[^}]*_open_sd_ums\(true\)")
        self.assertRegex(source, r"action_ums_sd\([^)]*\)\s*\{[^}]*_open_sd_ums\(false\)")
        gui = (FRONT / "gui.c").read_text()
        self.assertIn('lv_obj_set_click(runtime, false);', gui)
        self.assertIn('lv_btn_set_state(runtime, LV_BTN_STATE_INA);', gui)

    def test_native_usb_window_inventory(self):
        gui = (FRONT / "gui.c").read_text()
        tools = (FRONT / "gui_tools.c").read_text()
        window = tools.split("lv_res_t exo_open_usb_tools(", 1)[1].split("static int _fix_attributes", 1)[0]
        actions = re.findall(r'\{\s*"[^"]+",\s*EXO_HELP_\w+\s*"[^"]+",\s*(\w+)\s*\}', window)
        self.assertEqual(actions, [
            "action_ums_sd_read_only", "action_ums_sd",
            "_action_ums_emmc_gpp", "_action_ums_emmc_boot0", "_action_ums_emmc_boot1",
            "_action_ums_emuemmc_gpp", "_action_ums_emuemmc_boot0", "_action_ums_emuemmc_boot1",
            "_action_hid_jc",
        ])
        self.assertIn("usb_msc_emmc_read_only = !n_cfg.ums_emmc_rw;", window)
        self.assertIn("exo_ui_window_row(content, i + 1", window)
        self.assertIn("usb_msc_emmc_read_only = !usb_msc_emmc_read_only;", tools)
        self.assertNotIn("_action_hid_touch", window)
        row = gui.split("lv_obj_t *exo_ui_window_row(", 1)[1].split("static void _boot_list_source", 1)[0]
        self.assertIn("int y = 64 + row * 76;", row)
        self.assertLessEqual(64 + len(actions) * 76 + 64, 840)
        self.assertLessEqual(24 + 420, 464)
        self.assertLessEqual(464 + 500, 980)

    def test_r12_explicit_action_effects(self):
        gui = (FRONT / "gui.c").read_text()
        tools = (FRONT / "gui_tools.c").read_text()
        emmc = (FRONT / "gui_emmc_tools.c").read_text()
        info = (FRONT / "gui_info.c").read_text()
        emu = (FRONT / "gui_emummc_tools.c").read_text()
        header = (FRONT / "gui.h").read_text()
        for source, label, effect in (
            (tools, "Restore", "OVERWRITE"),
            (tools, "SD Partition Manager", "OVERWRITE"),
            (tools, "eMMC Partition Manager", "OVERWRITE"),
            (tools, "Backup", "EXPORT"),
            (gui, "Boot Payload From SD", "EXTERNAL"),
            (gui, "SD Mass Storage (read/write)", "WRITE"),
            (gui, "SD Mass Storage (read-only)", "READ"),
            (gui, "Persistent USB Runtime", "UNAVAILABLE"),
            (gui, "Power Off", "POWER"),
            (info, "KFuses", "EXPORT"),
            (emu, "Create emuMMC", "WRITE"),
        ):
            self.assertRegex(source, re.escape('"'+label+'"') + r',\s*EXO_HELP_' + effect)
        self.assertEqual(emmc.count("restore ? EXO_HELP_OVERWRITE"), 3)
        self.assertIn('EXO_HELP_POLICY "Write access risks all six targets."', tools)
        self.assertIn("h_cfg.rcm_patched ? EXO_HELP_UNAVAILABLE", tools)
        self.assertIn("lockpick_found ? EXO_HELP_EXTERNAL", info)
        self.assertEqual(gui.count("lv_label_set_recolor(detail, true);"), 2)
        for tag in ("READ","EXPORT","WRITE","OVERWRITE","CONFIG","BOOT","EXTERNAL",
                    "SESSION","POLICY","MENU","UNAVAILABLE","POWER"):
            self.assertRegex(header, r'#define EXO_HELP_' + tag + r'\s+"#[0-9A-F]{6} ' + tag + r'# "')

    def test_shared_window_chrome_keeps_close_contract(self):
        gui = (FRONT / "gui.c").read_text()
        window = gui.split("lv_obj_t *nyx_create_standard_window(", 1)[1].split("static bool launch_logs_enable", 1)[0]
        self.assertIn("static lv_style_t win_bg_style, win_header_style, win_button_style, win_pressed_style;", window)
        self.assertIn("lv_theme_t *theme = lv_theme_get_current();", window)
        for style in ("HEADER", "BTN_REL", "BTN_PR"):
            self.assertIn("lv_win_set_style(win, LV_WIN_STYLE_" + style, window)
        self.assertIn("lv_obj_set_size(win, LV_HOR_RES, LV_VER_RES);", window)
        self.assertIn('SYMBOL_CLOSE" Close", nyx_win_close_action', window)
        self.assertIn('SYMBOL_CLOSE" Close", close_action', window)

    def test_shared_skrillex_route_policy(self):
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("skr_entry_route(&skr)", gui)
        self.assertRegex(gui, r"if \(route == SKR_INVALID\)\s*\{\s*lv_obj_set_click\(button, false\);")
        self.assertIn("ext->idx = idx | (more ? 256u : 0u);", gui)

    def test_shared_paginated_boot_picker(self):
        gui = (FRONT / "gui.c").read_text()
        options = (FRONT / "gui_options.c").read_text()
        self.assertIn("#define EXO_BOOT_PAGE_SIZE 8u", gui)
        self.assertIn("#define EXO_BOOT_SOURCE_LIMIT 255u", gui)
        self.assertIn("unsigned absolute = boot_picker.total++;", gui)
        self.assertLess(gui.index("if (++idx > EXO_BOOT_SOURCE_LIMIT)"),
                        gui.index("if (absolute < start || absolute >= start + boot_picker.page_size)"))
        self.assertIn("unsigned id = ext->idx & 255u;", gui)
        self.assertIn("bool more = (ext->idx & 256u) != 0;", gui)
        self.assertIn("_launch_hos(id, more);", gui)
        self.assertIn("select(id, more);", gui)
        self.assertIn("select(0, false);", gui)
        self.assertIn("exo_open_autoboot_picker(_autoboot_select);", options)
        self.assertIn("h_cfg.autoboot = index;", options)
        self.assertIn("h_cfg.autoboot_list = more;", options)
        self.assertNotIn("lv_list_get_btn_index(auto_", options)
        self.assertNotIn("auto_main_list", options)
        self.assertIn("boot_picker.page + 1 < pages", gui)
        self.assertIn("is_config == config_seen", gui)
        self.assertIn("!boot_picker.invalid_main && (boot_picker.more || boot_picker.combined)", gui)

    def test_separate_boot_channels(self):
        source = (ROOT / "bootloader/main.c").read_text()
        self.assertIn('"bootloader/exoboot-update.bin"', source)
        self.assertIn("EXO_NYX_PATH", source)
        profiles = (ROOT / "exoboot/core/profile_paths.h").read_text()
        for path in ("bootloader/sys/exoboot-nyx.bin", "bootloader/sys/exoboot-safe-nyx.bin"):
            self.assertIn('"' + path + '"', profiles)
        self.assertIn("if(EXO_STORAGE_PROFILE==EXO_PROFILE_SAFE)return;", source)
        for path in ("bootloader/update.bin", "bootloader/sys/nyx.bin"):
            self.assertNotIn('"' + path + '"', source)

    def test_meapi_r2_integration(self):
        gui = (FRONT / "gui.c").read_text()
        management = gui.split("static void _create_tab_management(",1)[1].split("static void _create_tab_power(",1)[0]
        self.assertIn("_exo_remote_start", management)
        self.assertIn("exo_remote_status", management)
        self.assertIn("remote_drv.read=_exo_remote_pointer_read;", gui)
        self.assertIn("exo_usb_admin_gamepad(&remote_buttons,axes)", gui)
        self.assertIn("exo_usb_admin_cancel_gamepad();", gui)
        self.assertIn("exo_usb_admin_set_ui(_exo_admin_route,_exo_admin_power_allowed);", gui)
        self.assertIn("!exo_interface_dirty()", gui)
        self.assertEqual(gui.count("_exo_passive_tick();"), 2)
        self.assertEqual(gui.count("_exo_boot_confirm_tick();"), 2)
        self.assertIn("f_stat(EXO_NYX_PATH, NULL)", gui)
        self.assertIn("exo_setup_focus(q.next);", gui)

if __name__ == "__main__":
    print("Checking", sum(map(len, ROUTES.values())), "source-level route references")
    unittest.main()
