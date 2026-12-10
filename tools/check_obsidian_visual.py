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
    def boxes(self, rectangles):
        for name, (x, y, w, h) in rectangles:
            with self.subTest(box=name):
                self.assertGreater(w, 0)
                self.assertGreater(h, 0)
                self.assertGreaterEqual(x, 0)
                self.assertGreaterEqual(y, 0)
                self.assertLessEqual(x + w, tok("UI_WIDTH") - tok("UI_SIDEBAR_WIDTH"))
                self.assertLessEqual(y + h, tok("UI_CONTENT_HEIGHT"))
        for (a, (x, y, w, h)), (b, (X, Y, W, H)) in itertools.combinations(rectangles, 2):
            with self.subTest(pair=(a, b)):
                self.assertFalse(x < X + W and X < x + w and y < Y + H and Y < y + h)

    def test_sidebar(self):
        body = function(GUI, "static void _exo_create_sidebar")
        entries = re.findall(r'\{EXO_ROUTE_\w+, "[^"]+", SYMBOL_\w+\}', body)
        self.assertEqual(len(entries), 12)
        self.assertLessEqual(tok("UI_NAV_Y") + (len(entries) - 1) * tok("UI_NAV_STEP") +
                             tok("UI_NAV_HEIGHT"), tok("UI_CONTENT_HEIGHT"))
        self.assertIn("lv_tabview_set_btns_hidden(tv, true);", GUI)

    def test_boot_menu(self):
        self.check_rows(GUI, "static void _create_tab_home", 3)

    def test_ez_mode(self):
        body = function(GUI, "static void _create_tab_ez")
        self.assertEqual(len(re.findall(r"_exo_ez_metric\(parent, \d+,", body)), 6)
        ys = [int(y) for y in re.findall(r"lv_obj_set_pos\((?:boot|setup|hardware|storage),\s*EXO_UI_MARGIN,\s*(\d+)\)", body)]
        self.assertEqual(len(ys), 4)
        rects=[(str(y), (tok("UI_MARGIN"), y, tok("UI_ROW_WIDTH"), tok("UI_ROW_HEIGHT"))) for y in ys]
        rects += [(f"metric {i}", (tok("UI_MARGIN")+(i%3)*tok("UI_METRIC_STEP"),
                                  tok("UI_ROW_Y")+(i//3)*112,
                                  tok("UI_METRIC_WIDTH"),tok("UI_METRIC_HEIGHT"))) for i in range(6)]
        self.boxes(rects)

    def check_rows(self, source, name, count):
        body = function(source, name)
        rows = [int(r) for r in re.findall(r"exo_ui_row\(parent,\s*(\d+),", body)]
        self.assertEqual(len(rows), count)
        self.assertEqual(len(set(rows)), count)
        self.boxes([(str(r), row_rect(r)) for r in rows])

    def test_service_pages(self):
        for file, name, count in (
            ("gui.c", "static void _create_tab_recovery", 5),
            ("gui.c", "static void _create_tab_virtual_platform", 4),
            ("gui.c", "static void _create_tab_usb", 4),
            ("gui.c", "static void _create_tab_exit", 3),
            ("gui_info.c", "void create_tab_info", 7),
            ("gui_tools.c", "void create_tab_tools", 4),
            ("gui_tools.c", "void create_tab_storage", 5),
        ):
            with self.subTest(page=name):
                self.check_rows((FRONT / file).read_text(), name, count)

    def test_setup_buttons(self):
        self.check_rows((FRONT / "gui_options.c").read_text(), "void create_tab_options", 5)

    def test_palette_contrast(self):
        for fg, bg in (("TEXT", "SURFACE"), ("MUTED", "SURFACE"),
                       ("ACCENT", "ACTIVE"), ("TEXT", "CHROME"),
                       ("DISABLED_TEXT", "DISABLED")):
            with self.subTest(fg=fg, bg=bg):
                a, b = sorted((luminance(tok(fg)), luminance(tok(bg))))
                self.assertGreaterEqual((b + 0.05) / (a + 0.05), 4.5)

    def test_shared_geometry_contract(self):
        row = function(GUI, "lv_obj_t *exo_ui_row")
        for token in ("EXO_UI_MARGIN", "EXO_UI_ROW_STEP", "EXO_UI_ROW_Y", "EXO_UI_ROW_WIDTH", "EXO_UI_ROW_HEIGHT"):
            self.assertIn(token, row)
        self.assertIn("EXO_UI_CONTENT_HEIGHT", function(GUI, "void exo_ui_page"))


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
