import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
JOB = (ROOT / "nyx/nyx_gui/frontend/linux_direct14_lab_job.h").read_text()
GUI = (ROOT / "nyx/nyx_gui/frontend/gui.c").read_text()
MAKE = (ROOT / "nyx/Makefile").read_text()


class LinuxDirect14DiagnosticSource(unittest.TestCase):
    def test_critical_poll_has_no_gui_minerva_or_tach(self):
        poll = JOB.split("case LINUX_DIRECT14_TX_STOP_POLL:", 1)[1].split(
            "case LINUX_DIRECT14_TX_CPU_STOP:", 1)[0]
        for forbidden in ("manual_system_maintenance", "minerva_periodic_training",
                          "lv_", "fan_get_speed"):
            self.assertNotIn(forbidden, poll)
        self.assertIn("tmp451_get_soc_temp_checked", JOB)

    def test_deadline_has_one_final_bounded_stop_sample(self):
        self.assertIn(
            "#ifdef EXO_R228_PROFILE14_CACHE_MMU\n"
            "static int _exo_linux_direct14_record_stop_poll", JOB
        )
        helper = JOB.split(
            "static int _exo_linux_direct14_record_stop_poll", 1
        )[1].split("static int _exo_linux_direct14_capture", 1)[0]
        self.assertEqual(helper.count("++exo_linux_direct14_job.poll_count"), 1)
        self.assertEqual(helper.count("_exo_linux_direct14_poll_stop()"), 1)

        poll = JOB.split("case LINUX_DIRECT14_TX_STOP_POLL:", 1)[1].split(
            "case LINUX_DIRECT14_TX_CPU_STOP:", 1)[0]
        self.assertEqual(
            poll.count("#ifdef EXO_R228_PROFILE14_CACHE_MMU"), 2
        )
        self.assertEqual(poll.count("_exo_linux_direct14_record_stop_poll()"), 2)
        terminal = poll.rindex("_exo_linux_direct14_record_stop_poll()")
        timeout = poll.index("LINUX_DIRECT14_LAB_ERROR_TIMEOUT", terminal)
        self.assertLess(poll.index("not a blind window"), terminal)
        self.assertLess(terminal, timeout)

    def test_fan_is_armed_before_checked_cpu_release(self):
        start = JOB.split("case LINUX_DIRECT14_TX_CPU_START:", 1)[1].split(
            "case LINUX_DIRECT14_TX_STOP_POLL:", 1)[0]
        self.assertLess(start.index("_exo_linux_direct14_arm_fan()"),
                        start.index("ccplex_boot_cpu0_checked("))

    def test_fan_hold_survives_quarantine_and_sensor_failure(self):
        arm = JOB.split("static int _exo_linux_direct14_arm_fan",1)[1].split(
            "static int _exo_linux_direct14_sample_thermal",1)[0]
        release = JOB.split(
            "static void _exo_linux_direct14_release_fan_after_cleanup",1
        )[1].split("#endif",1)[0]
        self.assertLess(arm.index("exo_linux_direct14_fan_hold=true"),
                        arm.index("fan_set_duty("))
        self.assertIn("!exo_linux_direct14_quarantined",release)
        self.assertLess(release.index("tmp451_get_soc_temp_checked"),
                        release.index("linux_direct14_thermal_sample_allowed"))
        self.assertLess(release.index("linux_direct14_thermal_sample_allowed"),
                        release.index("fan_set_from_temp"))
        self.assertLess(release.index("fan_set_from_temp"),
                        release.index("exo_linux_direct14_fan_hold=false"))
        status_bar = GUI.split("static void _update_status_bar",1)[1].split(
            "static lv_res_t _create_mbox_payloads",1)[0]
        self.assertIn("if (!exo_linux_direct14_fan_hold && soc_ok)",
                      status_bar)
        self.assertIn("if (soc_ok)", status_bar)
        self.assertLess(status_bar.index("if (!exo_linux_direct14_fan_hold && soc_ok)"),
                        status_bar.index("fan_set_from_temp(soc_whole)"))

    def test_viewport_header_precedes_detail_and_scroll_helpers(self):
        include = '#include "widgets/viewport.h"'
        self.assertEqual(GUI.count(include), 1)
        self.assertLess(GUI.index(include), GUI.index("scrollbar.body.radius = EXO_SCROLL_WIDTH"))
        self.assertLess(GUI.index(include), GUI.index("lv_obj_set_size(win, EXO_VIEW_W"))

    def test_live_and_timing_buffers_use_the_portable_abi_word_type(self):
        self.assertIn("const uint32_t *record=ld15_live_at(", JOB)
        self.assertIn("uint32_t a[LD15_LIVE_WORDS],b[LD15_LIVE_WORDS];", JOB)
        self.assertIn("uint32_t final[LD15_LIVE_WORDS];", JOB)
        self.assertIn("uint32_t timing[LD15_TIMING_WORDS];", JOB)

    def test_diagnostic_gate_keeps_recovery_profiles_separate(self):
        block = MAKE.split("ifeq ($(EXO_R228_PROFILE14_DIAGNOSTIC),1)", 2)[2]
        self.assertIn("cannot be combined with EXO_MEAPI_WDT_EXPERIMENTAL", block)
        self.assertIn("cannot be combined with EXO_R228_PROFILE7_LAB", block)
        self.assertIn("-DEXO_R228_PROFILE14_DIAGNOSTIC", block)


if __name__ == "__main__":
    unittest.main()
