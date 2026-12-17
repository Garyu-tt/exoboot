/* SPDX-License-Identifier: GPL-2.0-only
 * Explicit synthetic-host service for exercising the actual shared runtime.
 * It renders a separate CPU frame and accepts bounded semantic input on stdin.
 * It is not a native-OS display binding, physical device or installed overlay.
 */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "zephyr_interface.h"
#include "catalog.h"
#include "theme.h"
#include "zephyr_runtime.h"
#include "iris_compose.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

enum { WIDTH = 480, HEIGHT = 270, DRAWER = WIDTH / 3 };
static unsigned char os_pixels[WIDTH * HEIGHT * 4];
static unsigned char drawer_pixels[DRAWER * HEIGHT * 4];
static unsigned char composed_pixels[WIDTH * HEIGHT * 4];
static exui_registry registry;
static exui_router router;
static exui_theme_owner theme;
static struct exo_zr lifecycle;
static struct exo_zcap_registry capabilities;
static exui_zephyr panel;
static unsigned has_focus;
static uint64_t request_id;

static uint64_t monotonic_ms(void)
{
#ifdef _WIN32
    return GetTickCount64();
#else
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now)) return 0;
    return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
#endif
}

static exui_result focus(void *context, int acquire)
{
    (void)context;
    has_focus = acquire != 0;
    return EXUI_OK;
}

static exui_result accent_read(void *context, const exui_feature *feature,
    exui_value *value, exui_version *version)
{
    exui_theme_owner *owner = context;
    if (strcmp(feature->id, "exoboot.theme.accent")) return EXUI_UNAVAILABLE;
    memset(value, 0, sizeof(*value));
    value->type = EXUI_RGB;
    value->number = owner->live.values.value[EXUI_THEME_ACCENT];
    *version = owner->live.version;
    return EXUI_OK;
}

static exui_result accent_change(void *context, const exui_feature *feature,
    const exui_change *change, exui_version *version)
{
    exui_theme_owner *owner = context;
    if (strcmp(feature->id, "exoboot.theme.accent")) return EXUI_UNAVAILABLE;
    exui_theme_request q;
    memset(&q, 0, sizeof(q));
    q.operation = EXUI_THEME_PREVIEW; q.expected = change->expected;
    q.origin = change->origin; q.request_id = change->request_id; q.transaction = 1;
    q.changed = UINT64_C(1) << EXUI_THEME_ACCENT;
    q.values.value[EXUI_THEME_ACCENT] = (uint32_t)change->value.number;
    exui_theme_event event;
    exui_result result = exui_theme_apply(owner, &q, &event);
    if (result == EXUI_OK) *version = event.version;
    return result;
}

static void rectangle(exui_rect bounds, uint32_t rgb, unsigned opacity)
{
    for (uint32_t y = bounds.y; y < bounds.y + bounds.height && y < HEIGHT; ++y)
        for (uint32_t x = bounds.x; x < bounds.x + bounds.width && x < WIDTH; ++x) {
            if (x < WIDTH - DRAWER) continue;
            unsigned char *pixel = drawer_pixels + (y * DRAWER + x - (WIDTH - DRAWER)) * 4u;
            pixel[0] = (unsigned char)rgb;
            pixel[1] = (unsigned char)(rgb >> 8);
            pixel[2] = (unsigned char)(rgb >> 16);
            pixel[3] = (unsigned char)opacity;
        }
}

static exui_result frame(const char *path)
{
    exui_zephyr_view view;
    exui_result result = exui_zephyr_view_read(&panel, &view);
    if (result != EXUI_OK) return result;
    const exui_theme_values *colors = &theme.live.values;
    rectangle((exui_rect){WIDTH - DRAWER, 0, DRAWER, HEIGHT},
        colors->value[EXUI_THEME_BASE], colors->value[EXUI_THEME_OPACITY]);
    rectangle(view.layout.status, colors->value[EXUI_THEME_CHROME], 255);
    for (size_t i = 0; i < view.row_count; ++i) {
        exui_zephyr_row *row = &view.rows[i];
        uint32_t fill = colors->value[row->selected ? EXUI_THEME_ACTIVE : EXUI_THEME_SURFACE];
        rectangle(row->bounds, fill, 255);
        exui_rect line = row->bounds;
        line.width = row->selected ? 3 : 1;
        rectangle(line, colors->value[row->availability == EXUI_OK ? EXUI_THEME_ACCENT : EXUI_THEME_DISABLED], 255);
        line = row->bounds;
        if (line.height) { line.y += line.height - 1u; line.height = 1; }
        rectangle(line, colors->value[EXUI_THEME_BORDER], 255);
    }
    if (view.detail) {
        exui_rect indication = view.layout.detail;
        indication.height = indication.height > 6 ? 6 : indication.height;
        rectangle(indication, colors->value[view.detail_result == EXUI_OK ? EXUI_THEME_ACCENT : EXUI_THEME_DISABLED], 255);
    }
    struct exo_iris_view base = {os_pixels, sizeof(os_pixels), WIDTH * 4, WIDTH, HEIGHT};
    struct exo_iris_view drawer = {drawer_pixels, sizeof(drawer_pixels), DRAWER * 4, DRAWER, HEIGHT};
    result = exui_zephyr_compose(&panel, &base, &drawer,
        composed_pixels, sizeof(composed_pixels), WIDTH * 4);
    if (result != EXUI_OK) return result;
    FILE *output = fopen(path, "wb");
    if (!output) return EXUI_IO;
    int failed = fprintf(output, "P6\n# Synthetic host; not a console image\n%d %d\n255\n", WIDTH, HEIGHT) < 0;
    for (size_t i = 0; !failed && i < WIDTH * HEIGHT; ++i) {
        unsigned char rgb[3] = {composed_pixels[i * 4 + 2], composed_pixels[i * 4 + 1], composed_pixels[i * 4]};
        if (fwrite(rgb, 1, sizeof(rgb), output) != sizeof(rgb)) failed = 1;
    }
    if (fclose(output)) failed = 1;
    return failed ? EXUI_IO : EXUI_OK;
}

static exui_result print_view(void)
{
    exui_zephyr_view view;
    exui_result result = exui_zephyr_view_read(&panel, &view);
    if (result != EXUI_OK) return result;
    printf("view route=%s visible=%u focus=%u rows=%lu total=%lu page=%lu\n",
        view.current->id, view.visible, has_focus, (unsigned long)view.row_count,
        (unsigned long)view.total_rows, (unsigned long)view.page);
    for (size_t i = 0; i < view.row_count; ++i)
        printf("row selected=%u route=%s label=%s state=%s\n", view.rows[i].selected,
            view.rows[i].route->id, view.rows[i].route->label_en,
            exui_result_text(view.rows[i].availability));
    if (view.detail) printf("detail state=%s\n", exui_result_text(view.detail_result));
    return EXUI_OK;
}

static exui_result visibility(int show)
{
    if ((lifecycle.visible != 0) == show) return EXUI_OK;
    unsigned effects;
    exui_result result = exui_zephyr_chord(&panel, 1, 0, 0, &effects);
    if (result == EXUI_OK) result = exui_zephyr_chord(&panel, 1, 1, 1, &effects);
    return result;
}

int main(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "--synthetic-host")) {
        fprintf(stderr, "Usage: ZephyrHostPanel --synthetic-host\n"
            "stdin: view, show, hide, open <canonical>, up/down/back/next/previous,\n"
            "accent <RRGGBB>, cancel, frame <path.ppm>, quit\n"
            "Synthetic framebuffer and host focus only; no physical or OS-display access.\n");
        return 2;
    }
    uint64_t session = monotonic_ms();
    if (!session) { fputs("Monotonic host clock unavailable\n", stderr); return 1; }
    exui_registry_init(&registry); exui_router_init(&router);
    exui_theme_values defaults; exui_theme_defaults(&defaults);
    if (exui_register_platform(&registry) != EXUI_OK ||
        exui_theme_owner_init(&theme, session, &defaults,
            EXUI_THEME_COLORS | (UINT64_C(1) << EXUI_THEME_OPACITY), NULL, NULL) != EXUI_OK) return 1;
    exui_access access = {EXUI_ENV_OS, EXUI_CAP_THEME | EXUI_CAP_ZEPHYR,
        EXUI_PERM_READ | EXUI_PERM_CONFIGURE | EXUI_PERM_OWNER, session, 1};
    exui_zephyr_host host = {NULL, focus};
    if (exui_zephyr_init(&panel, &registry, &router, &lifecycle, &capabilities,
        &access, EXO_ZCTX_NATIVE_OS, 1, WIDTH, HEIGHT, host) != EXUI_OK ||
        exui_zephyr_bind_runtime(&panel) != EXUI_OK) return 1;
    exui_provider theme_binding = {"exoboot.theme", &theme, accent_read, accent_change};
    if (exui_bind(&registry, &theme_binding) != EXUI_OK) return 1;
    for (unsigned y = 0; y < HEIGHT; ++y)
        for (unsigned x = 0; x < WIDTH; ++x) {
            unsigned char *p = os_pixels + (y * WIDTH + x) * 4u;
            p[0] = (unsigned char)(20 + x / 8); p[1] = (unsigned char)(25 + y / 6); p[2] = 18; p[3] = 0;
        }
    puts("Zephyr shared host service: SYNTHETIC HOST, no installed OS adapter; Save unavailable (no persistent owner).\n"
         "Text labels are reported in view records; PPM is a compositor/damage fixture, not the final product UI.");
    char line[512];
    int failed = 0;
    while (fgets(line, sizeof(line), stdin)) {
        size_t size = strlen(line);
        if (size && line[size - 1] != '\n' && !feof(stdin)) {
            fputs("Command exceeds bounded input size\n", stderr); failed = 1; break;
        }
        while (size && (line[size - 1] == '\n' || line[size - 1] == '\r')) line[--size] = 0;
        if (!size) continue;
        if (!strcmp(line, "quit")) break;
        exui_theme_event expiration;
        exui_theme_tick(&theme, monotonic_ms(), &expiration);
        exui_result result = EXUI_INVALID;
        if (!strcmp(line, "view")) result = print_view();
        else if (!strcmp(line, "show")) result = visibility(1);
        else if (!strcmp(line, "hide")) result = visibility(0);
        else if (!strcmp(line, "up")) result = exui_zephyr_input(&panel, EXUI_INPUT_UP);
        else if (!strcmp(line, "down")) result = exui_zephyr_input(&panel, EXUI_INPUT_DOWN);
        else if (!strcmp(line, "back")) result = exui_zephyr_input(&panel, EXUI_INPUT_BACK);
        else if (!strcmp(line, "next")) result = exui_zephyr_input(&panel, EXUI_INPUT_NEXT_SECTION);
        else if (!strcmp(line, "previous")) result = exui_zephyr_input(&panel, EXUI_INPUT_PREV_SECTION);
        else if (!strncmp(line, "open ", 5)) result = exui_zephyr_open(&panel, line + 5);
        else if (!strncmp(line, "frame ", 6) && line[6]) result = frame(line + 6);
        else if (!strncmp(line, "accent ", 7)) {
            char *end = NULL; errno = 0;
            unsigned long color = strtoul(line + 7, &end, 16);
            if (!errno && size == 13 && strspn(line + 7, "0123456789abcdefABCDEF") == 6 &&
                end == line + 13 && !*end && color <= 0xffffff) {
                exui_change change = {{EXUI_RGB, (int64_t)color, {0}}, theme.live.version, 53, ++request_id};
                exui_version version;
                result = exui_zephyr_change(&panel, "exoboot.theme.accent", &change, &version);
            }
        } else if (!strcmp(line, "cancel")) {
            exui_theme_event event;
            result = exui_theme_abort(&theme, 53, &event);
        }
        printf("result=%s\n", exui_result_text(result));
        fflush(stdout);
        if (result != EXUI_OK) failed = 1;
    }
    exui_theme_event event;
    exui_theme_abort(&theme, 53, &event);
    if (exui_zephyr_stop(&panel) != EXUI_OK) failed = 1;
    return failed ? 1 : 0;
}
