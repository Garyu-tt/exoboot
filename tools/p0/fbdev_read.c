/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Read-only capture of an existing fbdev mode; never changes the display. */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <linux/fb.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define MAX_BYTES (UINT64_C(64) * 1024 * 1024)
#define MAX_DIM 8192u

static void json_string(FILE *f, const char *s) {
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        if (*p == '"' || *p == '\\') fprintf(f, "\\%c", *p);
        else if (*p < 32 || *p >= 127) fprintf(f, "\\u%04x", *p);
        else fputc(*p, f);
    }
    fputc('"', f);
}

static void layout(FILE *out, const struct fb_fix_screeninfo *f,
                   const struct fb_var_screeninfo *v) {
    char id[17];
    memcpy(id, f->id, 16); id[16] = 0;
    fputs("{\"id\":", out); json_string(out, id);
    fprintf(out, ",\"type\":%u,\"visual\":%u,\"smem_len\":%u,"
        "\"line_length\":%u,\"xres\":%u,\"yres\":%u,"
        "\"xres_virtual\":%u,\"yres_virtual\":%u,"
        "\"xoffset\":%u,\"yoffset\":%u,\"bits_per_pixel\":%u,"
        "\"grayscale\":%u,\"nonstd\":%u,\"rotate\":%u,\"vmode\":%u",
        f->type, f->visual, f->smem_len, f->line_length, v->xres, v->yres,
        v->xres_virtual, v->yres_virtual, v->xoffset, v->yoffset,
        v->bits_per_pixel, v->grayscale, v->nonstd, v->rotate, v->vmode);
    const struct fb_bitfield *b[] = {&v->red, &v->green, &v->blue, &v->transp};
    const char *names[] = {"red", "green", "blue", "transp"};
    for (unsigned i = 0; i < 4; ++i)
        fprintf(out, ",\"%s\":{\"offset\":%u,\"length\":%u,\"msb_right\":%u}",
                names[i], b[i]->offset, b[i]->length, b[i]->msb_right);
    fputc('}', out);
}

static int same_layout(const struct fb_fix_screeninfo *a,
                       const struct fb_var_screeninfo *b,
                       const struct fb_fix_screeninfo *c,
                       const struct fb_var_screeninfo *d) {
    return a->smem_start == c->smem_start && a->smem_len == c->smem_len &&
        a->line_length == c->line_length &&
        a->type == c->type && a->visual == c->visual &&
        b->xres == d->xres && b->yres == d->yres &&
        b->xres_virtual == d->xres_virtual && b->yres_virtual == d->yres_virtual &&
        b->xoffset == d->xoffset && b->yoffset == d->yoffset &&
        b->bits_per_pixel == d->bits_per_pixel && b->rotate == d->rotate &&
        b->vmode == d->vmode &&
        b->grayscale == d->grayscale && b->nonstd == d->nonstd &&
        !memcmp(&b->red, &d->red, sizeof b->red) &&
        !memcmp(&b->green, &d->green, sizeof b->green) &&
        !memcmp(&b->blue, &d->blue, sizeof b->blue) &&
        !memcmp(&b->transp, &d->transp, sizeof b->transp);
}

static int write_all(int fd, const unsigned char *p, size_t n, uint64_t *total) {
    while (n) {
        ssize_t sent = write(fd, p, n);
        if (sent < 0 && errno == EINTR) continue;
        if (sent <= 0) { if (!sent) errno = EIO; return 0; }
        p += sent; n -= (size_t)sent; *total += (uint64_t)sent;
    }
    return 1;
}

int main(int argc, char **argv) {
    if (argc != 3 || strcmp(argv[1], "/dev/fb0") || argv[2][0] != '/') {
        fprintf(stderr, "Usage: %s /dev/fb0 /absolute/fresh-prefix\n", argv[0]);
        return 2;
    }
    char raw_path[4096], metadata_path[4096];
    int a = snprintf(raw_path, sizeof raw_path, "%s.pixels.raw", argv[2]);
    int b = snprintf(metadata_path, sizeof metadata_path, "%s.json", argv[2]);
    if (a < 0 || b < 0 || (size_t)a >= sizeof raw_path ||
        (size_t)b >= sizeof metadata_path) { fputs("Output path too long\n", stderr); return 2; }
    int metadata_fd = open(metadata_path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (metadata_fd < 0) { perror("exclusive metadata open"); return 2; }
    FILE *metadata = fdopen(metadata_fd, "w");
    if (!metadata) { perror("metadata fdopen"); close(metadata_fd); return 2; }
    struct fb_fix_screeninfo f = {0}, after_f = {0};
    struct fb_var_screeninfo v = {0}, after_v = {0};
    struct timespec begin = {0}, end = {0};
    struct stat st;
    int fd = -1, raw_fd = -1, err = 0, success = 0;
    int fixed_ok = 0, variable_ok = 0, after_ok = 0, mapped = 0;
    long page_size = 0;
    int clock_ok = clock_gettime(CLOCK_MONOTONIC, &begin) == 0;
    unsigned char *map = MAP_FAILED;
    uint64_t row_bytes = 0, origin = 0, visible_end = 0, expected = 0, written = 0;
    const char *stage = "open-device";
#define FAIL(where, code) do { stage = (where); err = (code); goto finish; } while (0)
    fd = open(argv[1], O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) FAIL("open-device", errno);
    if (fstat(fd, &st) < 0) FAIL("device-stat", errno);
    if (!S_ISCHR(st.st_mode)) FAIL("device-not-character", EINVAL);
    if (ioctl(fd, FBIOGET_FSCREENINFO, &f) < 0) FAIL("FBIOGET_FSCREENINFO", errno);
    fixed_ok = 1;
    if (ioctl(fd, FBIOGET_VSCREENINFO, &v) < 0) FAIL("FBIOGET_VSCREENINFO", errno);
    variable_ok = 1;
    if (f.type != FB_TYPE_PACKED_PIXELS || f.visual != FB_VISUAL_TRUECOLOR ||
        v.nonstd || v.grayscale ||
        (v.bits_per_pixel != 16 && v.bits_per_pixel != 24 && v.bits_per_pixel != 32))
        FAIL("unsupported-pixel-layout", ENOTSUP);
    if (!v.xres || !v.yres || !v.xres_virtual || !v.yres_virtual ||
        v.xres > MAX_DIM || v.yres > MAX_DIM ||
        v.xres_virtual > MAX_DIM || v.yres_virtual > MAX_DIM ||
        (uint64_t)v.xoffset + v.xres > v.xres_virtual ||
        (uint64_t)v.yoffset + v.yres > v.yres_virtual ||
        !f.smem_len || f.smem_len > MAX_BYTES || !f.line_length ||
        f.line_length > MAX_BYTES)
        FAIL("invalid-framebuffer-bounds", EINVAL);
    row_bytes = (uint64_t)v.xres * (v.bits_per_pixel / 8);
    origin = (uint64_t)v.yoffset * f.line_length + (uint64_t)v.xoffset * (v.bits_per_pixel / 8);
    visible_end = origin + (uint64_t)(v.yres - 1) * f.line_length + row_bytes;
    expected = row_bytes * v.yres;
    if ((uint64_t)v.xres_virtual * (v.bits_per_pixel / 8) > f.line_length ||
        visible_end > f.smem_len || expected > MAX_BYTES)
        FAIL("visible-region-outside-framebuffer", EINVAL);
    /* Generic fbdev mappings may include an offset for unaligned smem_start.
     * This narrow capture supports only an exactly page-aligned pixel base. */
    page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0 || (uint64_t)page_size > MAX_BYTES)
        FAIL("invalid-host-page-size", EINVAL);
    if (f.smem_start % (unsigned long)page_size)
        FAIL("framebuffer-start-not-page-aligned", ENOTSUP);
    map = mmap(NULL, f.smem_len, PROT_READ, MAP_SHARED, fd, 0);
    if (map == MAP_FAILED) FAIL("mmap-read-only", errno);
    mapped = 1;
    raw_fd = open(raw_path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (raw_fd < 0) FAIL("exclusive-pixels-open", errno);
    for (uint32_t y = 0; y < v.yres; ++y)
        if (!write_all(raw_fd, map + (size_t)(origin + (uint64_t)y * f.line_length),
                       (size_t)row_bytes, &written)) FAIL("write-visible-pixels", errno);
    if (fsync(raw_fd) < 0) FAIL("pixels-fsync", errno);
    if (close(raw_fd) < 0) { raw_fd = -1; FAIL("pixels-close", errno); }
    raw_fd = -1;
    if (ioctl(fd, FBIOGET_FSCREENINFO, &after_f) < 0) FAIL("after-FBIOGET_FSCREENINFO", errno);
    if (ioctl(fd, FBIOGET_VSCREENINFO, &after_v) < 0) FAIL("after-FBIOGET_VSCREENINFO", errno);
    after_ok = 1;
    if (!same_layout(&f, &v, &after_f, &after_v)) FAIL("layout-changed-during-copy", EAGAIN);
    stage = "complete"; success = 1;
finish:
    if (clock_gettime(CLOCK_MONOTONIC, &end) != 0) clock_ok = 0;
    if (raw_fd >= 0) close(raw_fd);
    if (map != MAP_FAILED) munmap(map, f.smem_len);
    if (fd >= 0) close(fd);
    fputs("{\n\"schema\":\"exoboot.p0.fbdev-read.v1\",\n\"device\":", metadata);
    json_string(metadata, argv[1]); fputs(",\n\"pixels_file\":", metadata);
    json_string(metadata, raw_path);
    fprintf(metadata, ",\n\"success\":%s,\n\"stage\":", success ? "true" : "false");
    json_string(metadata, stage); fprintf(metadata, ",\n\"errno\":%d,\n\"error\":", err);
    json_string(metadata, err ? strerror(err) : "");
    fprintf(metadata, ",\n\"fixed_query_ok\":%s,\n\"variable_query_ok\":%s,"
        "\n\"mmap_read_only_succeeded\":%s,\n\"layout_rechecked\":%s,"
        "\n\"host_page_size\":%ld,"
        "\n\"visible_origin_offset\":%" PRIu64 ",\n\"visible_end_offset\":%" PRIu64
        ",\n\"packed_row_bytes\":%" PRIu64 ",\n\"expected_pixel_bytes\":%" PRIu64
        ",\n\"written_pixel_bytes\":%" PRIu64 ",\n\"monotonic_clock_ok\":%s,"
        "\n\"begin_monotonic\":\"%jd.%09ld\",\n\"end_monotonic\":\"%jd.%09ld\",\n\"layout_before\":",
        fixed_ok ? "true" : "false", variable_ok ? "true" : "false",
        mapped ? "true" : "false", after_ok ? "true" : "false", page_size, origin, visible_end,
        row_bytes, expected, written, clock_ok ? "true" : "false",
        (intmax_t)begin.tv_sec, begin.tv_nsec, (intmax_t)end.tv_sec, end.tv_nsec);
    layout(metadata, &f, &v); fputs(",\n\"layout_after\":", metadata);
    layout(metadata, &after_f, &after_v);
    fputs(",\n\"qualification\":\"Visible rows copied in memory order without row padding or rotation. Pixels may change during copying; this is not an atomic scanout or proof of panel illumination. No device write, VT change or permission change is performed.\"\n}\n", metadata);
    int metadata_ok = !ferror(metadata) && fflush(metadata) == 0 && fsync(metadata_fd) == 0;
    if (fclose(metadata) != 0) metadata_ok = 0;
    fprintf(stderr, "fbdev capture: %s, stage=%s, errno=%d, bytes=%" PRIu64 "\n",
            success && metadata_ok ? "complete" : "failed", stage, err, written);
    return success && metadata_ok ? 0 : 1;
}
