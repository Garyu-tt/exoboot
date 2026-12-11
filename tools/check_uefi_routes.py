#!/usr/bin/env python3
"""Source-level route inventory, not a firmware or hardware execution test."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
FRONT = ROOT / "nyx/nyx_gui/frontend"
ROUTES = {
    "gui.c": (
        "_uefi_boot_manager", "_uefi_more_entries", "_create_mbox_payloads",
        "_uefi_setup", "_uefi_hardware", "_uefi_storage", "_uefi_iso",
        "_uefi_disks", "create_win_emummc_tools",
        "_exo_save_frame", "_create_mbox_reload", "_create_mbox_reboot",
        "_create_mbox_poweroff",
        "action_ums_sd_read_only", "action_ums_sd", "exo_open_usb_tools",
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
        "_slider_brightness_action", "_update_r2p_action", "create_win_nyx_options",
    ),
}


class FirmwareRoutes(unittest.TestCase):
    def test_native_route_references(self):
        for file, callbacks in ROUTES.items():
            source = (FRONT / file).read_text()
            for callback in callbacks:
                with self.subTest(file=file, callback=callback):
                    self.assertRegex(source, r",\s*" + re.escape(callback) + r"\s*[})]")

    def test_advanced_setup_links_and_save_restore(self):
        gui = (FRONT / "gui.c").read_text()
        options = (FRONT / "gui_options.c").read_text()
        self.assertIn("exo_ui_restore_setup_save();", options)
        self.assertIn("_exo_setup_save_state(lv_tabview_get_tab_act(exo_tabview) == EXO_ROUTE_SETUP);", gui)
        self.assertIn("_exo_setup_save_state(tab_idx == EXO_ROUTE_SETUP);", gui)
        for route in ("HARDWARE", "STORAGE", "USB", "SETUP"):
            self.assertIn("{EXO_ROUTE_" + route + ",", gui)

    def test_native_tool_chrome_and_explicit_partition_route(self):
        gui = (FRONT / "gui.c").read_text()
        tools = (FRONT / "gui_tools.c").read_text()
        emmc = (FRONT / "gui_emmc_tools.c").read_text()
        for style in ("BG", "HEADER", "BTN_REL", "BTN_PR"):
            self.assertIn("lv_win_set_style(win, LV_WIN_STYLE_" + style, gui)
        self.assertRegex(tools, r'"eMMC Partition Manager", NULL,\s*create_window_emmc_partition_manager\)')
        self.assertIn("LV_BTN_ACTION_LONG_PR, create_window_emmc_partition_manager", tools)
        for action in ("action_ums_sd", "_action_ums_emmc_gpp", "_action_ums_emmc_boot0",
                       "_action_ums_emmc_boot1", "_action_ums_emuemmc_gpp",
                       "_action_ums_emuemmc_boot0", "_action_ums_emuemmc_boot1", "_action_hid_jc"):
            self.assertRegex(tools, r'exo_ui_service_row\((?:"(?:\\.|[^"\\])*"|[^";])+?,\s*' + action + r"\)")
        self.assertIn('exo_ui_service_toggle(win, 0, "eMMC / emuMMC read-only", _emmc_read_only_toggle)', tools)
        self.assertIn("close_btn = usb_parent_close;", tools)
        self.assertIn("usb_parent_close = close_btn;", tools)
        self.assertEqual(len(re.findall(r'exo_ui_service_row\((?:"(?:\\.|[^"\\])*"|[^";])+?,\s*_emmc_backup_buttons_decider\)', emmc)), 4)
        self.assertIn("exo_ui_service_toggle(win, 0,", emmc)
        self.assertIn("emmc_btn_ctxt.raw_emummc = false;", emmc)
        self.assertIn("emmc_btn_ctxt.emmc_usr = NULL;", emmc)
        self.assertIn("if (!restore)", emmc)
        helper = gui.split("lv_obj_t *exo_ui_service_row(", 1)[1].split("\n}\n", 1)[0]
        self.assertLess(helper.index("lv_obj_t *sub"), helper.index("lv_obj_t *label"))
        self.assertIn("lv_btn_set_action(btn, LV_BTN_ACTION_CLICK, action);", helper)


    def test_interface_settings_list_and_save_channel(self):
        source = (FRONT / "gui_options.c").read_text()
        body = source.split("lv_res_t create_win_nyx_options(", 1)[1].split("\n}\n", 1)[0]
        for callback in ("_create_window_nyx_colors", "_home_screen_action",
                         "_entries_columns_action", "_data_verification_action",
                         "_create_mbox_clock_edit", "_joycon_info_dump_action"):
            self.assertRegex(body, r",\s*" + callback + r"\)")
        self.assertIn("exo_ui_service_page(win,", body)
        self.assertNotIn("lv_cont_create", body)
        self.assertIn("lv_btn_set_action(status_bar.mid, LV_BTN_ACTION_CLICK, _save_nyx_options_action);", body)
        self.assertIn("interface_parent_close = close_btn;", source)
        self.assertIn("close_btn = interface_parent_close;", source)
        self.assertIn("_check_nyx_changes();", source)

    def test_diagnostic_vertical_sections(self):
        source = (FRONT / "gui_info.c").read_text()
        for name, pairs, sections in (
            ("_create_window_bootrom_info_status", 0, 1),
            ("_create_window_battery_status", 2, 0),
            ("_create_window_hw_info_status", 1, 1),
            ("_create_window_emmc_info_status", 1, 2),
            ("_create_window_sdcard_info_status", 4, 1),
        ):
            body = source.split("static lv_res_t " + name + "(", 1)[1].split("\n}\n", 1)[0]
            self.assertEqual(body.count("_exo_diag_pair("), pairs)
            self.assertEqual(body.count("_exo_diag_section("), sections)
            self.assertIn("_exo_diag_end(", body)
        self.assertIn("lv_obj_get_height(label) + 16", source)
        self.assertIn("return y + MAX(h1, h2) + 32;", source)
        self.assertIn("lv_page_set_scrl_height(page, MAX(y, lv_obj_get_height(page)));", source)
        self.assertIn("lv_obj_set_parent(hw_info->wafer_img, scrl);", source)
        self.assertIn("bench_sd_err_label = lb_val4;", source)
        self.assertIn("bench_sd_err_label = NULL;", source.split("static lv_res_t _exo_sd_info_close(", 1)[1].split("\n}\n", 1)[0])

    def test_partition_planner_layout_preserves_operations(self):
        source = (FRONT / "gui_tools_partition_manager.c").read_text()
        body = source.split("lv_res_t create_window_partition_manager(", 1)[1].split("\n}\n", 1)[0]
        for slider, action in (("slider_emu", "_action_slider_emu"),
                               ("slider_l4t", "_action_slider_l4t"),
                               ("slider_and", "_action_slider_and")):
            self.assertIn("lv_slider_set_action(" + slider + ", " + action + ");", body)
        for button, action in (("btn_flash_l4t", "_action_check_flash_linux"),
                               ("btn_flash_android", "_action_flash_android"),
                               ("btn1", "_create_mbox_partitioning_next")):
            self.assertIn("lv_btn_set_action(" + button + ", LV_BTN_ACTION_CLICK, " + action + ");", body)
        self.assertIn("lv_obj_set_click(btn_flash_l4t, false);", body)
        self.assertIn("lv_obj_set_click(btn_flash_android, false);", body)
        self.assertIn("part_info.partition_button = btn1;", body)
        self.assertIn("lv_page_set_scrl_height(page, MAX(y + 24, lv_obj_get_height(page)));", body)
        self.assertEqual(body.count("_exo_partition_size_row("), 4)
        self.assertIn('"Review partition changes"', body)
        review = source.split("static lv_res_t _create_mbox_partitioning_next(", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("_create_mbox_partitioning_andr_part()", review)
        self.assertIn("_create_mbox_partitioning_warn()", review)
        update = source.split("static void _update_partition_bar()", 1)[1].split("\n}\n", 1)[0]
        self.assertNotIn("lv_obj_align(part_info.cont_lbl,", update)

    def test_theme_editor_preserves_controls(self):
        source = (FRONT / "gui_options.c").read_text()
        body = source.split("static lv_res_t _create_window_nyx_colors(lv_obj_t *btn)", 1)[1].split("\n}\n", 1)[0]
        for name, low, high, channel in (("Hue", 0, 359, "hue"), ("Red", 11, 100, "r"),
                                         ("Green", 11, 100, "g"), ("Blue", 11, 100, "b")):
            self.assertRegex(body, r'_exo_theme_slider\(page, "' + name +
                             r'", \d+, ' + str(low) + ", " + str(high) +
                             r", color_test\." + channel + r", _slider_" + channel + "_action")
        for action in ("_preset_bg_apply", "_preset_bg_reset", "_preset_bg_black", "_exo_theme_default"):
            self.assertRegex(body, r"_exo_theme_action\(page, [^;]+, " + action + r"\)")
        self.assertIn("ext->idx = theme_colors[i];", body)
        self.assertIn("lv_btn_set_action(swatch, LV_BTN_ACTION_CLICK, _preset_hue_action);", body)
        self.assertIn("_action_win_nyx_colors_save);", body)
        self.assertIn("lv_page_set_scrl_height(page, 1080);", body)
        default = source.split("static lv_res_t _exo_theme_default(", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("color_test.bg = EXO_THEME_LEGACY_BG;", default)
        self.assertIn("color_test.hue = EXO_THEME_LEGACY_HUE;", default)
        self.assertNotIn("create_nyx_config_entry", default)
        self.assertNotIn("reload_nyx(", default)

    def test_recovery_and_boot_branding(self):
        gui = (FRONT / "gui.c").read_text()
        recovery = gui.split("static void _create_tab_recovery(", 1)[1].split(
            "static void _create_tab_ez(", 1)[0]
        for action in ("_uefi_hardware", "action_ums_sd_read_only", "_uefi_storage",
                       "_exo_save_frame", "_create_mbox_reload"):
            self.assertRegex(recovery, r",\s*" + action + r"\s*\)")
        self.assertIn('lv_tabview_add_tab(tv, "Recovery")', gui)
        self.assertIn("lv_tabview_set_btns_hidden(tv, true);", gui)
        self.assertIn("_exo_create_sidebar(scr);", gui)
        self.assertIn("_create_tab_recovery(tab_recovery);", gui)
        logo = (ROOT / "bootloader/gfx/logos.c").read_text()
        builtin = logo.split("void render_static_bootlogo(void)", 1)[1].split(
            "bool render_ticker(", 1)[0]
        self.assertNotIn("malloc(", builtin)
        self.assertIn("btn == BTN_VOL_DOWN", builtin)
        self.assertIn("usleep(ticker_step_us);", builtin)
        self.assertIn("1279 - xx", logo)
        main = (ROOT / "bootloader/main.c").read_text()
        self.assertIn('sd_file_read("bootloader/bootlogo.bmp"', main)
        self.assertIn("render_ticker(boot_wait, h_cfg.backlight, h_cfg.noticker)", main)
        self.assertIn("EXOBOOT | Recovery Console", main)

    def test_obsidian_brand_and_legacy_configuration_compatibility(self):
        gui = (FRONT / "gui.c").read_text()
        about = gui.split("static void _create_tab_about(", 1)[1].split(
            "static void _update_status_bar(", 1)[0]
        for credit in ("hekate", "Nyx", "CTCaer", "naehrwert", "switchbrew"):
            self.assertIn(credit, about)
        self.assertNotIn("&hekate_logo", about)
        self.assertNotIn("&ctcaer_logo", about)
        self.assertIn("EXOBOOT  |  Firmware Environment", about)
        theme = (ROOT / "bdk/libs/lvgl/lv_themes/lv_theme_hekate.c").read_text()
        self.assertIn("EXO_IS_DEFAULT_THEME(bg_color, hue)", theme)
        self.assertIn("theme_bg_color = _obsidian_default ? EXO_BASE : bg_color;", theme)
        self.assertIn('"bootloader/hekate_ipl.ini"', gui)
        main = (ROOT / "bootloader/main.c").read_text()
        self.assertIn('MDEF_HANDLER("Load Exoboot UI", launch_nyx)', main)

    def test_explicit_backup_restore_modes(self):
        source = (FRONT / "gui_emmc_tools.c").read_text()
        for mode, value in (("backup", "false"), ("restore", "true")):
            self.assertRegex(source, r"create_window_" + mode +
                             r"_tool\([^)]*\)\s*\{[^}]*return _open_backup_restore\(" +
                             value + r"\);")
        self.assertNotIn("create_window_backup_restore_tool", source)

    def test_guest_execution_not_exposed(self):
        source = (FRONT / "gui.c").read_text()
        self.assertRegex(source, r'"Skrillex Guest Execution",\s*"[^"]+",\s*NULL\)')
        self.assertIn("lv_obj_set_click(guest, false);", source)
        self.assertIn("lv_btn_set_state(guest, LV_BTN_STATE_INA);", source)
        self.assertNotIn("exo_dashboard", source)

    def test_controller_focus_keeps_native_dispatch(self):
        source = (FRONT / "gui.c").read_text()
        focus = source.split("static void _exo_find_focus(", 1)[1].split(
            "static bool _jc_virt_mouse_read(", 1)[0]
        self.assertIn("_exo_live_hit(x, y) == obj", focus)
        self.assertIn("_exo_selectable(obj)", focus)
        self.assertIn("jc_drv_ctx.dpad_focus = q.next;", focus)
        self.assertNotIn("lv_btn_get_action(", focus)
        self.assertIn("if (jc_drv_ctx.dpad_block_press)", source)
        self.assertIn("lv_btn_get_state(obj) != LV_BTN_STATE_INA", source)

    def test_controller_outline_is_noninteractive(self):
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("lv_obj_set_click(jc_drv_ctx.focus_ring, false);", gui)
        self.assertIn("lv_obj_set_hidden(jc_drv_ctx.focus_ring, true);", gui)
        self.assertIn("target != jc_drv_ctx.dpad_focus || !_exo_selectable(target)", gui)
        self.assertIn("if (jc_drv_ctx.dpad_focus && !_exo_refresh_focus_ring())", gui)
        self.assertIn("if (jc_drv_ctx.dpad_focus && confirm)", gui)
        touch = gui.split("static bool _fts_touch_read(", 1)[1].split(
            "static lv_obj_t *_exo_hit(", 1)[0]
        self.assertIn("_exo_clear_focus();", touch)
        self.assertIn("lv_indev_set_cursor(jc_drv_ctx.indev_jc, NULL);", gui)

    def test_native_dialog_backdrop_contract(self):
        gui = (FRONT / "gui.c").read_text()
        helper = gui.split("lv_obj_t *exo_ui_modal_backdrop(", 1)[1].split(
            "lv_res_t nyx_mbox_action(", 1)[0]
        self.assertIn("lv_obj_create(parent, NULL)", helper)
        self.assertIn("lv_obj_set_size(backdrop, LV_HOR_RES, LV_VER_RES);", helper)
        self.assertIn("lv_obj_set_click(backdrop, true);", helper)
        self.assertIn("_exo_clear_focus();", helper)
        self.assertIn("lv_obj_del(dark_bg);", gui)
        for file in ("gui.c", "gui_options.c", "gui_tools.c", "gui_info.c",
                     "gui_emummc_tools.c", "gui_tools_partition_manager.c"):
            source = (FRONT / file).read_text()
            self.assertRegex(source, r"exo_ui_modal_backdrop\(lv_(scr_act|layer_top)\(\)\)")
        theme = (ROOT / "bdk/libs/lvgl/lv_themes/lv_theme_hekate.c").read_text()
        dialog = theme.split("static void mbox_init(void)", 1)[1].split(
            "static void page_init(void)", 1)[0]
        self.assertIn("if (_obsidian_default)", dialog)
        self.assertIn("theme.mbox.btn.rel = &actions_rel;", dialog)
        self.assertIn("theme.mbox.btn.pr = &actions_pr;", dialog)

    def test_shared_design_tokens(self):
        tokens = (ROOT / "bdk/exo_ui_theme.h").read_text()
        for name, value in (("EXO_BASE", "0x0A0E15"), ("EXO_ACCENT", "0x65CFFF"),
                            ("EXO_THEME_LEGACY_BG", "0x101E30"),
                            ("EXO_THEME_LEGACY_HUE", "205")):
            self.assertRegex(tokens, r"#define\s+" + name + r"\s+" + value + r"u?\b")
        for path in ("nyx/nyx_gui/frontend/gui.c", "nyx/nyx_gui/frontend/gui_options.c",
                     "nyx/nyx_gui/config.c", "bootloader/gfx/logos.c",
                     "bdk/libs/lvgl/lv_themes/lv_theme_hekate.c"):
            self.assertIn("#include <exo_ui_theme.h>", (ROOT / path).read_text())
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("lv_obj_set_size(button, EXO_UI_ROW_WIDTH, EXO_UI_ROW_HEIGHT);", gui)
        self.assertIn("focus_style.body.border.width = EXO_UI_FOCUS_WIDTH;", gui)
        self.assertIn("EXO_ARGB(EXO_ACCENT)", (ROOT / "bootloader/gfx/logos.c").read_text())
        self.assertIn("EXO_IS_DEFAULT_THEME(bg, hue)", (FRONT / "gui_options.c").read_text())

    def test_hardware_report_fixes(self):
        gui = (FRONT / "gui.c").read_text()
        status = gui.split("static void _update_status_bar(", 1)[1].split("\n}\n", 1)[0]
        self.assertNotIn("%u", status)
        self.assertIn("lv_obj_set_pos(lbl_credits, EXO_UI_MARGIN, 164);", gui)
        dialog = gui.split("static void _check_sd_card_removed(", 1)[1].split("\n}\n", 1)[0]
        self.assertNotIn("lv_mbox_create", dialog)
        self.assertIn("exo_ui_modal_backdrop(lv_layer_top())", dialog)
        self.assertIn("reload_nyx(exo_sd_dialog, false)", dialog)
        row = gui.split("lv_obj_t *exo_ui_row(", 1)[1].split("\n}\n", 1)[0]
        self.assertLess(row.index("lv_obj_t *detail"), row.index("lv_obj_t *text"))
        self.assertRegex(gui, r"_uefi_storage\([^)]*\)\s*\{[^}]*EXO_ROUTE_STORAGE")

    def test_native_power_dialogs(self):
        gui = (FRONT / "gui.c").read_text()
        for name in ("_create_mbox_reload", "_create_mbox_reboot",
                     "_create_mbox_reboot_ofw", "_create_mbox_poweroff"):
            body = gui.split("static lv_res_t " + name + "(", 1)[1].split("\n}\n", 1)[0]
            self.assertIn("_exo_dialog_panel(", body)
            self.assertNotIn("lv_mbox_create", body)
        self.assertIn("t210_8gb_dramid || (!normal && h_cfg.autorcm_enabled)", gui)
        self.assertIn("if (unmatched_fuses)", gui)
        self.assertIn("power_set_state(REBOOT_BYPASS_FUSES);", gui)
        self.assertIn("power_set_state(REBOOT_RCM);", gui)
        self.assertIn("power_set_state(POWER_OFF_REBOOT);", gui)
        self.assertIn("power_set_state(POWER_OFF_RESET);", gui)
        self.assertIn("lv_btn_set_state(btn, LV_BTN_STATE_INA);", gui)
        self.assertIn("lv_obj_set_click(btn, false);", gui)

    def test_usb_service_modes(self):
        source = (FRONT / "gui_tools.c").read_text()
        self.assertIn("usbs.ro = read_only;", source)
        self.assertRegex(source, r"action_ums_sd_read_only\([^)]*\)\s*\{[^}]*_open_sd_ums\(true\)")
        self.assertRegex(source, r"action_ums_sd\([^)]*\)\s*\{[^}]*_open_sd_ums\(false\)")
        gui = (FRONT / "gui.c").read_text()
        self.assertIn('lv_obj_set_click(runtime, false);', gui)
        self.assertIn('lv_btn_set_state(runtime, LV_BTN_STATE_INA);', gui)

    def test_shared_skrillex_route_policy(self):
        gui = (FRONT / "gui.c").read_text()
        self.assertIn("skr_entry_route(&skr)", gui)
        self.assertRegex(gui, r"if \(route == SKR_INVALID\)\s*\{\s*lv_obj_set_click\(button, false\);")
        self.assertIn("ext->idx = idx++;", gui)

    def test_separate_boot_channels(self):
        source = (ROOT / "bootloader/main.c").read_text()
        self.assertIn('"bootloader/exoboot-update.bin"', source)
        self.assertIn('EXO_NYX_PATH', source)
        profiles = (ROOT / "exoboot/core/profile_paths.h").read_text()
        for path in ("bootloader/sys/exoboot-nyx.bin", "bootloader/sys/exoboot-safe-nyx.bin"):
            self.assertIn('"' + path + '"', profiles)
        self.assertIn("if(EXO_STORAGE_PROFILE==EXO_PROFILE_SAFE)return;", source)
        for path in ("bootloader/update.bin", "bootloader/sys/nyx.bin"):
            self.assertNotIn('"' + path + '"', source)


if __name__ == "__main__":
    print("Checking", sum(map(len, ROUTES.values())), "source-level route references")
    unittest.main()
