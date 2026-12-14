import unittest
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
MAKE=(ROOT/"nyx/Makefile").read_text()
RUNTIME=(ROOT/"exoboot/remote/linux_direct14.h").read_text()
ASSETS=(ROOT/"exoboot/remote/linux_direct14_assets.h").read_text()
ADMIN=(ROOT/"tools/exoboot/meapi_admin.py").read_text()
WORKFLOW=(ROOT/".github/workflows/exoboot-r228-profile14-lab.yml").read_text()
EXPECTED_SHA="fc396a9f7adae01b340dcc32c765ae4bb3ac599532fc4bd2a507ca361226a90e"
EXPECTED_NYX_SHA="5ad6c00fb6573f2f33cc361055aa2b0bae5abcf7a3ce731fff0068892da0ea6c"


class LinuxDirect14CacheV3Source(unittest.TestCase):
    def test_make_gate_is_nonconfirming_checked_and_isolated(self):
        block=MAKE.split("ifeq ($(EXO_R228_PROFILE14_CACHE_MMU),1)",2)[2]
        for text in ("requires EXO_AB_TRIAL_HOLD=1",
                     "requires EXO_CCPLEX_CHECKED_POWER=1",
                     "cannot be combined with EXO_R228_PROFILE14_LAB",
                     "cannot be combined with EXO_R228_PROFILE14_DIAGNOSTIC",
                     "cannot be combined with EXO_R228_PROFILE7_LAB",
                     "cannot be combined with EXO_MEAPI_WDT_EXPERIMENTAL",
                     "-DEXO_R228_PROFILE14_CACHE_MMU",
                     "-DEXO_R228_PROFILE14_DIAGNOSTIC"):
            self.assertIn(text,block)

    def test_v3_selector_precedes_v2_and_paths_are_distinct(self):
        self.assertLess(RUNTIME.index("defined(EXO_R228_PROFILE14_CACHE_MMU)"),
                        RUNTIME.index("defined(EXO_R228_PROFILE14_DIAGNOSTIC)"))
        self.assertIn("linux-direct-elf4-cache-v31.bin\"",RUNTIME)
        self.assertIn("linux-direct-elf4-cache-v31.bin.part",ASSETS)
        self.assertNotIn('"skrillex/linux-direct-elf4-cache-v3.bin"',RUNTIME)
        self.assertNotIn(
            '"skrillex/linux-direct-elf4-cache-v3.bin.part"',ASSETS)
        self.assertIn("old_cache_v3_runtime_path",(
            ROOT/"tests/exoboot_linux_direct14_cache_v3.c").read_text())
        expected_bytes=",".join(
            f"0x{EXPECTED_SHA[i:i+2]}" for i in range(0,len(EXPECTED_SHA),2))
        self.assertIn(expected_bytes,"".join(RUNTIME.split()))
        self.assertIn(EXPECTED_SHA,ADMIN)
        pending="PENDING_"+"SKRLX_CACHE_V3_SHA256"
        self.assertNotIn(pending,RUNTIME)
        self.assertNotIn(pending,ADMIN)
        self.assertIn('test "$nyx_bytes" = 629101',WORKFLOW)
        self.assertIn(EXPECTED_NYX_SHA,WORKFLOW)
        self.assertIn(
            "runtime_path=skrillex/linux-direct-elf4-cache-v31.bin",WORKFLOW)

    def test_host_commands_are_separate(self):
        for command in ("profile14-cache-v3-assets-status",
                        "profile14-stage-cache-v3-asset",
                        "profile14-cache-v3-assets-abort",
                        "linux-direct14-cache-v3-start",
                        "linux-direct14-cache-v3-status",
                        "linux-direct14-cache-v3-snapshot"):
            self.assertGreaterEqual(ADMIN.count(f'"{command}"'),2)


if __name__=="__main__":unittest.main()
