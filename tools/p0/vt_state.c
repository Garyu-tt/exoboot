/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Fixed tty1/fb0 diagnostics; display changes require --unblank-text. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <unistd.h>

typedef struct { int attempted, rc, error; } Result;
typedef struct {
    int mode;
    struct vt_stat vt;
    struct winsize size;
    struct fb_con2fbmap map;
    Result kd, active, dimensions, mapping;
} State;

static Result query(int fd, unsigned long request, void *arg) {
    Result r = {1, -1, 0};
    r.rc = ioctl(fd, request, arg);
    if (r.rc < 0) r.error = errno;
    return r;
}

static State capture(int tty, int fb) {
    State s = {0};
    s.mode = -1; s.map.console = 1; s.map.framebuffer = UINT32_MAX;
    s.kd = query(tty, KDGETMODE, &s.mode);
    s.active = query(tty, VT_GETSTATE, &s.vt);
    s.dimensions = query(tty, TIOCGWINSZ, &s.size);
    s.mapping = query(fb, FBIOGET_CON2FBMAP, &s.map);
    return s;
}

static int complete(const State *s) {
    return !s->kd.rc && !s->active.rc && !s->dimensions.rc && !s->mapping.rc;
}

static int expected(const State *s, int require_text) {
    return complete(s) && s->vt.v_active == 1 && s->map.console == 1 &&
        s->map.framebuffer == 0 && (s->mode == KD_TEXT || s->mode == KD_GRAPHICS) &&
        (!require_text || s->mode == KD_TEXT);
}

static void result(const Result *r) {
    printf("{\"attempted\":%s,\"rc\":%d,\"errno\":%d}",
           r->attempted ? "true" : "false", r->rc, r->error);
}

static void state(const State *s) {
    printf("{\"all_queries_ok\":%s,\"mode\":%d,\"active_vt\":%u,"
        "\"vt_mask\":%u,\"rows\":%u,\"columns\":%u,"
        "\"pixel_width\":%u,\"pixel_height\":%u,\"console\":%u,\"framebuffer\":%u,"
        "\"KDGETMODE\":", complete(s) ? "true" : "false", s->mode,
        (unsigned)s->vt.v_active, (unsigned)s->vt.v_state,
        (unsigned)s->size.ws_row, (unsigned)s->size.ws_col,
        (unsigned)s->size.ws_xpixel, (unsigned)s->size.ws_ypixel,
        s->map.console, s->map.framebuffer);
    result(&s->kd); fputs(",\"VT_GETSTATE\":", stdout); result(&s->active);
    fputs(",\"TIOCGWINSZ\":", stdout); result(&s->dimensions);
    fputs(",\"FBIOGET_CON2FBMAP\":", stdout); result(&s->mapping);
    fputc('}', stdout);
}

static int open_device(const char *path, int writable, unsigned want_major,
                       unsigned want_minor, Result *r) {
    r->attempted = 1;
    int fd = open(path, (writable ? O_RDWR : O_RDONLY) | O_NOFOLLOW | O_CLOEXEC | O_NOCTTY);
    r->rc = fd < 0 ? -1 : 0;
    if (fd < 0) { r->error = errno; return -1; }
    struct stat st;
    if (fstat(fd, &st) < 0) { r->rc = -1; r->error = errno; close(fd); return -1; }
    if (!S_ISCHR(st.st_mode) || major(st.st_rdev) != want_major || minor(st.st_rdev) != want_minor) {
        r->rc = -1; r->error = EINVAL; close(fd); return -1;
    }
    return fd;
}

int main(int argc, char **argv) {
    const int change = argc == 2 && !strcmp(argv[1], "--unblank-text");
    if (argc != 1 && !change) {
        fprintf(stderr, "Usage: %s [--unblank-text]\n", argv[0]);
        return 2;
    }
    Result tty_open = {0}, fb_open = {0};
    int tty = open_device("/dev/tty1", change, 4, 1, &tty_open);
    int fb = open_device("/dev/fb0", change, 29, 0, &fb_open);
    State before = capture(tty, fb), after = {0}, gate = {0};
    Result text = {0}, unblank_tty = {0}, unblank_fb = {0};
    int have_after = 0, success = complete(&before);
    const char *reason = success ? "read-only-state" : "query-failure";
    if (change) {
        success = 0;
        if (tty < 0 || fb < 0 || !expected(&before, 0)) {
            reason = "refused-unexpected-vt-mode-or-framebuffer";
            goto report;
        }
        /* Recheck the active VT and mapping before each individual change. */
        gate = capture(tty, fb);
        if (!expected(&gate, 0)) { reason = "refused-before-KDSETMODE"; goto report; }
        text.attempted = 1; text.rc = ioctl(tty, KDSETMODE, KD_TEXT);
        if (text.rc < 0) { text.error = errno; reason = "KDSETMODE-failed"; goto report; }
        gate = capture(tty, fb);
        if (!expected(&gate, 1)) { reason = "refused-before-TIOCLINUX"; goto report; }
        unsigned char command = 4; /* TIOCLINUX subcode 4: unblank screen. */
        unblank_tty = query(tty, TIOCLINUX, &command);
        if (unblank_tty.rc < 0) { reason = "TIOCLINUX-unblank-failed"; goto report; }
        gate = capture(tty, fb);
        if (!expected(&gate, 1)) { reason = "refused-before-FBIOBLANK"; goto report; }
        unblank_fb.attempted = 1; unblank_fb.rc = ioctl(fb, FBIOBLANK, FB_BLANK_UNBLANK);
        if (unblank_fb.rc < 0) { unblank_fb.error = errno; reason = "FBIOBLANK-failed"; goto report; }
        success = 1; reason = "requested-unblank-ioctls-completed";
    }
report:
    if (change) {
        after = capture(tty, fb); have_after = 1;
        if (success && !expected(&after, 1)) {
            success = 0; reason = "unexpected-state-after-ioctls";
        }
    }
    fputs("{\n\"schema\":\"exoboot.p0.vt-state.v1\",\n", stdout);
    printf("\"requested_unblank_text\":%s,\n\"success\":%s,\n\"reason\":\"%s\",\n",
           change ? "true" : "false", success ? "true" : "false", reason);
    fputs("\"tty1_open\":", stdout); result(&tty_open);
    fputs(",\n\"fb0_open\":", stdout); result(&fb_open);
    fputs(",\n\"before\":", stdout); state(&before);
    fputs(",\n\"actions\":{\"KDSETMODE_KD_TEXT\":", stdout); result(&text);
    fputs(",\"TIOCLINUX_4\":", stdout); result(&unblank_tty);
    fputs(",\"FBIOBLANK_0\":", stdout); result(&unblank_fb);
    fputs("},\n\"after\":", stdout);
    if (have_after) state(&after); else fputs("null", stdout);
    fputs(",\n\"qualification\":\"Default mode performs only queries. Explicit action changes only tty1 text mode and tty/fb0 blanking after active-VT1 and framebuffer0 checks. Checks and changes are sequential, not atomic; prior successful changes are retained on a later failure. No VT switch, device-memory access, permission change or reboot. Successful ioctls do not prove visible panel pixels or guest execution.\"\n}\n", stdout);
    if (tty >= 0) close(tty);
    if (fb >= 0) close(fb);
    if (ferror(stdout) || fflush(stdout) != 0) return 1;
    return success ? 0 : 1;
}
