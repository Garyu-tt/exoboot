"""Source-level admission checks for the serialized profile14 FAT lease."""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MODULE = (ROOT / "bdk/usb/meapi_linux_direct14_assets.c").read_text()
USB = (ROOT / "bdk/usb/usb_gadget_exr.c").read_text()
GUI = (ROOT / "nyx/nyx_gui/frontend/gui.c").read_text()
LAB = (ROOT / "nyx/nyx_gui/frontend/linux_direct14_lab_job.h").read_text()


def section(source, start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin)]


class Profile14AssetSource(unittest.TestCase):
    def test_target_uses_only_ticket_lifecycle(self):
        self.assertIn("requires FF_SD_MOUNT_FENCE=1", MODULE)
        for name in ("sd_fat_begin", "sd_fat_current", "sd_fat_end"):
            self.assertIn(name + "(", MODULE)
        self.assertNotRegex(MODULE,
            r"\bsd_(?:mount|unmount|unmount_checked)\s*\(")
        target = section(MODULE, "static int _asset_sd_begin(",
                         "static struct linux_direct14_ticket_ops")
        for name in ("sd_fat_begin", "sd_fat_current", "sd_fat_end"):
            self.assertEqual(target.count(name + "("), 1, name)
        retirement = section(MODULE, "static int _asset_sd_end(",
                             "static struct linux_direct14_ticket_ops")
        clear = "ticket->physical = (struct sd_fat_ticket){ 0 };"
        self.assertEqual(MODULE.count(clear), 1)
        self.assertLess(retirement.index("sd_fat_end("),
                        retirement.index(clear))

    def test_every_direct_fatfs_call_is_current_bounded(self):
        adapter = section(MODULE, "BEGIN LD14_TICKETED_FAT_ADAPTER",
                          "END LD14_TICKETED_FAT_ADAPTER")
        outside = MODULE.replace(adapter, "")
        operations = ("open", "close", "size", "read", "write", "sync",
                      "mkdir", "stat", "unlink", "rename")
        self.assertNotRegex(outside,
            r"\bf_(?:" + "|".join(operations) + r")\s*\(")
        for index, operation in enumerate(operations):
            start = adapter.index("static FRESULT _asset_f_" + operation)
            if index + 1 < len(operations):
                end = adapter.index("static FRESULT _asset_f_" +
                                    operations[index + 1], start)
            else:
                end = len(adapter)
            wrapper = adapter[start:end]
            self.assertEqual(len(re.findall(r"\bf_" + operation +
                                            r"\s*\(", wrapper)), 1,
                             operation)
            self.assertGreaterEqual(wrapper.count("_asset_ticket_current("),
                                    2, operation)

    def test_remote_input_is_quiet_and_gated(self):
        begin = section(USB, "case MA_LD14_ASSET_BEGIN:",
                        "case MA_LD14_ASSET_DATA:")
        self.assertIn("admin_input_idle()", begin)
        self.assertIn("admin_pointer=false", begin)
        self.assertIn("mp_clear(&admin_pad)", begin)
        gamepad = section(USB, "case MA_GAMEPAD:", "case MA_POINTER:")
        pointer = section(USB, "case MA_POINTER:", "default:break;")
        self.assertIn("admin_assets_idle()", gamepad)
        self.assertIn("admin_assets_idle()", pointer)
        pointer_get = section(USB, "int exo_usb_admin_pointer(",
                              "void exo_usb_admin_cancel_pointer")
        gamepad_get = section(USB, "int exo_usb_admin_gamepad(",
                              "static usb_ops_t passive_ops")
        self.assertIn("!admin_assets_idle()", pointer_get)
        self.assertIn("!admin_assets_idle()", gamepad_get)

    def test_all_gui_input_paths_and_tasks_are_gated(self):
        functions = (
            ("static bool _exo_remote_pointer_read(",
             "static bool _fts_touch_read_raw("),
            ("static bool _fts_touch_read(", "static lv_obj_t *_exo_hit("),
            ("static bool _jc_virt_mouse_read(",
             "typedef struct _system_maintenance_tasks_t"),
        )
        for start, end in functions:
            self.assertIn("!exo_usb_linux_direct14_assets_idle()",
                          section(GUI, start, end), start)
        quiet = section(GUI, "static bool _exo_ld14_assets_can_stage(",
                        "#endif")
        for token in ("exo_linux_direct14_job.state==LINUX_DIRECT14_LAB_IDLE",
                      "!exo_linux_direct14_quarantined",
                      "nyx_payload_chainloader_is_inactive()",
                      "!touchpad.touch", "exo_local_input_at)>=250u",
                      "exo_usb_admin_input_idle()"):
            self.assertIn(token, quiet)
        confirm = section(GUI, "static void _exo_boot_confirm_tick(void)",
                          "static void _exo_passive_tick(void)")
        self.assertIn("if(!exo_usb_linux_direct14_assets_idle())return;",
                      confirm)
        self.assertGreaterEqual(
            GUI.count("if(exo_usb_linux_direct14_assets_idle()){"), 2)
        self.assertGreaterEqual(
            GUI.count("else manual_system_maintenance(false);"), 2)
        maintenance = section(GUI,
            "typedef struct _system_maintenance_tasks_t",
            "lv_img_dsc_t *bmp_to_lvimg_obj")
        self.assertIn("lv_task_t *tasks[2]", maintenance)
        self.assertIn("lv_task_t *status_bar", maintenance)
        self.assertIn("lv_task_t *dram_periodic_comp", maintenance)

    def test_shared_interface_observation_keeps_the_gui_ticket_fence(self):
        # A nominal read can expire a preview lease and invoke LVGL. Merely
        # setting can_write=0 after admission does not preserve this fence.
        interface = section(USB, "case MA_INTERFACE:",
                            "case MA_TELEMETRY_SNAPSHOT:")
        self.assertRegex(interface,
            r"if\(n>=12&&n<=MA_MAX_BODY&&admin_interface&&admin_assets_idle\(\)\)\{")
        self.assertLess(interface.index("admin_assets_idle()"),
                        interface.index("admin_interface(gen"))

        loops = GUI.split("// Gui loop.", 1)[1]
        idle_block = re.compile(
            r"#ifdef EXO_R228_PROFILE14_LAB\s+"
            r"(?:/\*.*?\*/\s*)?"
            r"if\(exo_usb_linux_direct14_assets_idle\(\)\)\{(.*?)"
            r"\}else manual_system_maintenance\(false\);\s*"
            r"#else.*?#endif", re.S)
        blocks = idle_block.findall(loops)
        self.assertEqual(len(blocks), 2)
        for body in blocks:
            self.assertIn("lv_task_handler();", body)
            self.assertIn("exo_interface_tick();", body)
            self.assertIn("exo_shared_nav_tick();", body)
        outside = idle_block.sub("", loops)
        self.assertNotIn("exo_interface_tick();", outside)
        self.assertNotIn("exo_shared_nav_tick();", outside)

    def test_offsets_phases_and_ready_follow_checked_operations(self):
        data = section(MODULE,
            "unsigned exo_usb_linux_direct14_asset_data(",
            "unsigned exo_usb_linux_direct14_asset_finish(")
        self.assertLess(data.index("_asset_f_write("),
                        data.index("linux_direct14_asset_chunk_commit("))
        finish = section(MODULE,
            "unsigned exo_usb_linux_direct14_asset_finish(",
            "unsigned exo_usb_linux_direct14_asset_abort(")
        self.assertLess(finish.index("_asset_f_rename("),
                        finish.index("LINUX_DIRECT14_ASSET_PHASE_RENAMED"))
        self.assertLess(finish.index("_asset_ticket_end("),
                        finish.index("linux_direct14_asset_session_publish("))
        status = section(MODULE,
            "size_t exo_usb_linux_direct14_asset_status(",
            "unsigned exo_usb_linux_direct14_asset_begin(")
        self.assertLess(status.index("_asset_ticket_current("),
                        status.index("_asset_write_status("))

    def test_execute_captures_strong_ready_before_running_transition(self):
        execute = section(LAB,
            "static void _exo_linux_direct14_execute(void)",
            "\n}\n\n#endif")
        capture = "const bool assets_ready=exo_usb_linux_direct14_assets_ready&&"
        reset = "memset(&exo_linux_direct14_job,0,sizeof exo_linux_direct14_job);"
        running = "exo_linux_direct14_job.state=LINUX_DIRECT14_LAB_RUNNING;"
        self.assertLess(execute.index(capture), execute.index(reset))
        self.assertLess(execute.index(capture), execute.index(running))
        after_running = execute[execute.index(running):]
        self.assertIn("if(!assets_ready||", after_running)
        self.assertNotIn("exo_usb_linux_direct14_assets_ready()",
                         after_running)


if __name__ == "__main__":
    unittest.main()
