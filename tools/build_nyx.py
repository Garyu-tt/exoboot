#!/usr/bin/env python3
"""Reproducible Nyx (exoboot UI) build driver.

This script replaces the GNU Make invocation for Nyx. It is required because
the MSYS2 host toolchain in this environment cannot spawn its own children
(``couldn't create signal pipe, Win32 error 5``), so ``make`` and ``cc`` from
MSYS2 are unusable. The driver reproduces every step the Nyx Makefile performs:

* the exact object list, in link order (153 translation units);
* the ``VPATH`` search set derived from ``nyx/nyx_gui`` and ``bdk``;
* the compiler flags and ``-D`` defines;
* the link line, including ``nyx/nyx_gui/link.ld`` and the
  ``NYX_LOAD_ADDR=0x81000000`` defsym;
* ``objcopy -S -O binary`` into ``output/nyx.bin``.

Usage
-----
    python tools/build_nyx.py [--cc PATH] [--jobs N]

Environment overrides
---------------------
``NYX_CC``       arm-none-eabi-gcc executable
``NYX_OBJCOPY``  arm-none-eabi-objcopy executable
``NYX_ROOT``     repository root (defaults to the parent of ``tools/``)

The driver exits non-zero on the first compile/link failure so it can be used
directly as a CI gate.
"""

import argparse
import concurrent.futures
import os
import pathlib
import subprocess
import sys

ROOT = pathlib.Path(os.environ.get("NYX_ROOT") or pathlib.Path(__file__).resolve().parent.parent)

CC = os.environ.get("NYX_CC") or r"C:\devkitPro\devkitARM\bin\arm-none-eabi-gcc.exe"
OBJCOPY = os.environ.get("NYX_OBJCOPY") or r"C:\devkitPro\devkitARM\bin\arm-none-eabi-objcopy.exe"

BUILD = ROOT / "build" / "nyx"
OUTPUT = ROOT / "output"

# Link order matters: this mirrors the Makefile object list.
OBJECTS = """
start exception_handlers nyx heap gfx
gui gui_info gui_tools gui_options gui_emmc_tools gui_emummc_tools gui_tools_partition_manager
fe_emummc_tools fe_emmc_tools exo_modal exo_operation
actmon bpmp ccplex clock di vic i2c irq timer
gpio pinmux pmc se smmu tsec uart
fuse kfuse
mc sdram minerva ramdisk
sdmmc sdmmc_driver emmc sd nx_emmc_bis
bm92t36 bq24193 max17050 max7762x max77620-rtc regulator_5v
touch joycon tmp451 fan
usbd xusbd usb_descriptors usb_gadget_ums usb_gadget_hid usb_gadget_exr
hw_init meapi_wlan meapi_pcie meapi_wlan_platform meapi_fullmac meapi_nvram meapi_fw_bundle meapi_fw_manifest meapi_wlan_capture meapi_pcie_config meapi_pcie_afi meapi_pcie_resource meapi_pcie_bdk meapi_pcie_phy meapi_pcie_power meapi_pcie_power_bdk meapi_pcie_handoff
btn dirlist ianos ini util config sprintf
hos pkg1 pkg2
diskio ff ffunicode ffsystem
elfload elfreloc_arm blz lz4
lv_group lv_indev lv_obj lv_refr lv_style lv_vdb
lv_draw lv_draw_rbasic lv_draw_vbasic lv_draw_arc lv_draw_img
lv_draw_label lv_draw_line lv_draw_rect lv_draw_triangle
lv_hal_disp lv_hal_indev lv_hal_tick
interui_20 interui_30 ubuntu_mono hekate_symbol_20 hekate_symbol_30 hekate_symbol_120 lv_font_builtin
lv_anim lv_area lv_circ lv_color lv_font lv_ll lv_math lv_mem lv_task lv_txt lv_gc
lv_bar lv_btn lv_btnm lv_cb lv_cont lv_ddlist lv_img lv_label lv_line lv_list lv_lmeter lv_mbox
lv_page lv_roller lv_slider lv_sw lv_tabview lv_ta lv_win lv_log lv_imgbtn
lv_theme lv_theme_hekate
""".split()


def vpath_dirs():
    """Reproduce the Makefile VPATH list for ``nyx/nyx_gui`` plus ``bdk``."""
    dirs = []
    for pattern in (
        "nyx/nyx_gui/*/",
        "nyx/nyx_gui/*/*/",
        "nyx/nyx_gui/*/*/*/",
        "nyx/nyx_gui/*/*/*/*/",
        "bdk/*/",
        "bdk/*/*/",
        "bdk/*/*/*/",
    ):
        for path in sorted(ROOT.glob(pattern)):
            if path.is_dir():
                dirs.append(path)
    dirs.append(ROOT / "nyx" / "nyx_gui")
    dirs.append(ROOT / "bdk")
    return dirs


VPATH = vpath_dirs()

DEFINES = [
    "-DNYX_LOAD_ADDR=0x81000000",
    "-DNYX_MAGIC=0x43544347",
    "-DNYX_VER_MJ=1",
    "-DNYX_VER_MN=9",
    "-DNYX_VER_HF=5",
    "-DNYX_VER_RL=0",
    "-DBDK_MINERVA_CFG_FROM_RAM",
    "-DBDK_HW_EXTRA_DEINIT",
    "-DBDK_SDMMC_EXTRA_PRINT",
    "-DEXO_PCIE_POWER_BDK",
    '-DGFX_INC="../nyx/nyx_gui/gfx/gfx.h"',
    '-DFFCFG_INC="../nyx/nyx_gui/libs/fatfs/ffconf.h"',
]

CFLAGS = [
    "-march=armv4t",
    "-mtune=arm7tdmi",
    "-mthumb-interwork",
    "-O2",
    "-g",
    "-gdwarf-4",
    "-nostdlib",
    "-ffunction-sections",
    "-fdata-sections",
    "-fomit-frame-pointer",
    "-std=gnu11",
    "-Wall",
    "-Wsign-compare",
    "-Wtype-limits",
    "-Wno-array-bounds",
    "-Wno-stringop-overread",
    "-Wno-stringop-overflow",
] + DEFINES

INCLUDES = ["-I" + str(ROOT / "bdk")]

LDFLAGS = [
    "-march=armv4t",
    "-mtune=arm7tdmi",
    "-mthumb-interwork",
    "-nostartfiles",
    "-lgcc",
    "-Wl,--nmagic,--gc-sections",
    "-Xlinker",
    "--defsym=NYX_LOAD_ADDR=0x81000000",
    "-T",
    str(ROOT / "nyx" / "nyx_gui" / "link.ld"),
]


def find_source(name):
    """Resolve one object name to its ``.c``/``.S`` source in VPATH order."""
    for directory in VPATH:
        for suffix in (".c", ".S"):
            candidate = directory / (name + suffix)
            if candidate.is_file():
                return candidate
    return None


def compile_one(name):
    """Compile a single translation unit. Returns ``(name, error_or_None)``."""
    source = find_source(name)
    if source is None:
        return name, "SOURCE NOT FOUND in VPATH"
    obj = BUILD / (name + ".o")
    cmd = [CC] + CFLAGS + INCLUDES + ["-MMD", "-MP", "-c", str(source), "-o", str(obj)]
    result = subprocess.run(cmd, capture_output=True, text=True, cwd=str(ROOT))
    if result.returncode != 0:
        return name, (result.stderr or result.stdout)[-4000:]
    return name, None


def main():
    global CC, OBJCOPY

    parser = argparse.ArgumentParser(description="Build the Nyx exoboot UI payload.")
    parser.add_argument("--cc", default=CC, help="arm-none-eabi-gcc executable")
    parser.add_argument("--objcopy", default=OBJCOPY, help="arm-none-eabi-objcopy executable")
    parser.add_argument("--jobs", type=int, default=os.cpu_count() or 1,
                        help="parallel compile jobs (default: CPU count)")
    args = parser.parse_args()

    CC = args.cc
    OBJCOPY = args.objcopy

    BUILD.mkdir(parents=True, exist_ok=True)
    OUTPUT.mkdir(parents=True, exist_ok=True)

    failures = []
    objects = []
    done = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futures = {pool.submit(compile_one, name): name for name in OBJECTS}
        for future in concurrent.futures.as_completed(futures):
            name, error = future.result()
            done += 1
            if error is None:
                objects.append(BUILD / (name + ".o"))
            else:
                failures.append((name, error))
            if done % 25 == 0 or done == len(OBJECTS):
                print("progress %d/%d, failures=%d" % (done, len(OBJECTS), len(failures)), flush=True)

    print("compiled %d/%d, failures %d" % (len(objects), len(OBJECTS), len(failures)))
    for name, error in failures[:6]:
        print("=== FAIL %s ===" % name)
        print(error)
    if failures:
        return 1

    # Preserve the Makefile's link order, independent of completion order.
    order = {name: index for index, name in enumerate(OBJECTS)}
    objects.sort(key=lambda path: order[path.stem])

    elf = BUILD / "nyx.elf"
    result = subprocess.run([CC] + LDFLAGS + [str(p) for p in objects] + ["-o", str(elf)],
                            capture_output=True, text=True, cwd=str(ROOT))
    print("link rc %d" % result.returncode)
    if result.returncode != 0:
        print((result.stderr or result.stdout)[-6000:])
        return 1
    # The ROM segment is RWX by design on this payload; keep expecting the warning.
    print((result.stderr or result.stdout)[-2000:])

    binary = OUTPUT / "nyx.bin"
    result = subprocess.run([OBJCOPY, "-S", "-O", "binary", str(elf), str(binary)],
                            capture_output=True, text=True)
    print("objcopy rc %d %s" % (result.returncode, result.stderr[-1000:]))
    if result.returncode != 0 or not binary.is_file():
        return 1
    print("nyx.bin size %d bytes" % binary.stat().st_size)
    return 0


if __name__ == "__main__":
    sys.exit(main())
