/* SPDX-License-Identifier: GPL-2.0-only
 * Canonical descriptors derived from existing setup_settings.inc@46b741f4.
 * Owner pointers/action tokens are interpreted only by the native binding.
 * Consumers define EXUI_SETUP before including this file. */
EXUI_SETUP(SET_AUTOBOOT, "boot.default", "Auto Boot", "Автозагрузка", "Choose the default boot entry. Save Options persists the selection.",
    SETUP_BOOT, 1, SETUP_ACTION, SETUP_BOOT_POLICY, &h_cfg.autoboot, 0, 255, 1, _autoboot_hide_delay_action)
EXUI_SETUP(SET_DELAY, "boot.delay", "Boot Time Delay", "Задержка загрузки", "Seconds before boot. Hold VOL- during boot to enter the menu.",
    SETUP_BOOT, 2, SETUP_UINT, SETUP_BOOT_POLICY, &h_cfg.bootwait, 0, 20, 1, _autoboot_delay_action)
EXUI_SETUP(SET_NOGC, "boot.nogc", "Auto NoGC", "Автоматический NoGC", "Automatically apply the NoGC patch when needed.",
    SETUP_BOOT, 3, SETUP_BOOL, SETUP_BOOT_POLICY, &h_cfg.autonogc, 0, 1, 1, auto_nogc_toggle)
EXUI_SETUP(SET_R2P, "boot.reboot_payload", "Update Reboot 2 Payload", "Обновление Reboot 2 Payload", "Update the HOS reboot payload for supported boot entries.",
    SETUP_BOOT, 4, SETUP_BOOL, SETUP_BOOT_POLICY, &h_cfg.updater2p, 0, 1, 1, _update_r2p_action)
EXUI_SETUP(SET_POWER, "power.hos_shutdown", "Auto HOS Power Off", "Выключение после HOS", "Power off after a HOS shutdown wakeup.",
    SETUP_POWER, 1, SETUP_BOOL, SETUP_BOOT_POLICY, &h_cfg.autohosoff, 0, 1, 1, auto_hos_poweroff_toggle)
EXUI_SETUP(SET_BACKLIGHT, "display.backlight", "Backlight", "Подсветка", "Adjust display backlight immediately; Save Options persists it.",
    SETUP_INTERFACE, 1, SETUP_UINT, SETUP_LIVE, &h_cfg.backlight, 30, 220, 10, _slider_brightness_action)
EXUI_SETUP(SET_THEME, "interface.theme", "Color Theme", "Цветовая тема", "Customize the shared console theme. Preview, Save, Cancel and Restore apply without reloading.",
    SETUP_INTERFACE, 2, SETUP_ACTION, SETUP_NORMAL, NULL, 0, 0, 0, _create_window_nyx_colors)
EXUI_SETUP(SET_CLOCK, "interface.clock", "Clock / DST", "Часы / летнее время", "Set local clock offset and daylight saving time.",
    SETUP_INTERFACE, 3, SETUP_ACTION, SETUP_LIVE, NULL, 0, 0, 0, _create_mbox_clock_edit)
EXUI_SETUP(SET_JOYCON_EXPORT, "interface.joycon_export", "Export Joy-Con Pairing", "Экспорт сопряжения Joy-Con", "Native export for Linux and Android. Keep pairing data private.",
    SETUP_INTERFACE, 4, SETUP_ACTION, SETUP_NORMAL, NULL, 0, 0, 0, _joycon_info_dump_action)
EXUI_SETUP(SET_INTERFACE_SAVE, "interface.save", "Save Interface Settings", "Сохранить настройки интерфейса", "Write interface configuration (nyx.ini), separate from boot options.",
    SETUP_INTERFACE, 5, SETUP_ACTION, SETUP_NORMAL, NULL, 0, 0, 0, _save_nyx_options_action)
EXUI_SETUP(SET_HOME, "interface.startup", "Startup Screen", "Начальный экран", "Press to cycle through the main menu and boot source lists.",
    SETUP_BEHAVIOR, 1, SETUP_CHOICE, SETUP_NORMAL, &n_cfg.home_screen, 0, 3, 1, _home_screen_action)
EXUI_SETUP(SET_DENSITY, "interface.boot_density", "Boot entries per page", "Плотность списка загрузки", "Press to switch between 8 and 10 entries per page.",
    SETUP_BEHAVIOR, 2, SETUP_CHOICE, SETUP_NORMAL, &n_cfg.entries_5_col, 0, 1, 1, _entries_columns_action)
EXUI_SETUP(SET_VERIFY, "storage.verification", "Data Verification", "Проверка данных", "Press to cycle backup/restore verification: Off, Sparse, Full or Full (Hashes).",
    SETUP_BEHAVIOR, 3, SETUP_CHOICE, SETUP_NORMAL, &n_cfg.verification, 0, 3, 1, _data_verification_action)
EXUI_SETUP(SET_BEHAVIOR_SAVE, "interface.behavior_save", "Save Interface Settings", "Сохранить настройки интерфейса", "Write startup and verification preferences to nyx.ini.",
    SETUP_BEHAVIOR, 4, SETUP_ACTION, SETUP_NORMAL, NULL, 0, 0, 0, _save_nyx_options_action)
