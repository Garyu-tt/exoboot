/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Reuse the actual Mesa context/import fixture. Only device/stream counters
 * are substitutes; capture inputs below are rendered by GPU FBO clears with
 * NULL texture uploads. This is not a guest, NVIDIA or optical qualification. */
#define main counter_fixture_main
#include "native_presenter_counters.c"
#undef main
#include "../tools/p1/replay-native-output.c"
#include <sys/resource.h>

typedef struct CaptureDirectory { char name[64]; int fd; } CaptureDirectory;
static unsigned capture_reads;
static int fail_readback;
static void (*real_read_pixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);

static void observed_read_pixels(GLint x, GLint y, GLsizei w, GLsizei h,
                                 GLenum format, GLenum type, void *data) {
    ++capture_reads;
    real_read_pixels(x, y, w, h, fail_readback ? 0 : format, type, data);
}
static void capture_fixture(Fixture *f) {
    init(f);
    assert(p1_native_presenter_readback(&f->out, NULL, 0));
    /* Resolve epoxy's dispatch before replacing its pointer. */
    unsigned char one[4];
    glReadPixels(0,0,1,1,GL_RGBA,GL_UNSIGNED_BYTE,one);
    assert(glGetError() == GL_NO_ERROR);
    real_read_pixels = epoxy_glReadPixels;
    epoxy_glReadPixels = observed_read_pixels;
    capture_reads = 0; fail_readback = 0;
}
static CaptureDirectory directory(void) {
    CaptureDirectory d = {.name="/tmp/p1-composed-capture-XXXXXX"};
    assert(mkdtemp(d.name));
    d.fd = open(d.name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    assert(d.fd >= 0);
    return d;
}
static void remove_directory(CaptureDirectory *d) {
    const char *files[] = {"frame.ppm", "frame.json", CAPTURE_PPM_PART, CAPTURE_JSON_PART};
    for (unsigned i = 0; i < sizeof files / sizeof files[0]; ++i)
        assert(!unlinkat(d->fd, files[i], 0) || errno == ENOENT);
    assert(!close(d->fd) && !rmdir(d->name));
}
static void absent(CaptureDirectory *d, const char *name) {
    struct stat st;
    assert(fstatat(d->fd, name, &st, AT_SYMLINK_NOFOLLOW) == -1 && errno == ENOENT);
}
static void empty_partial(CaptureDirectory *d) {
    struct stat st;
    assert(!fstatat(d->fd, CAPTURE_PPM_PART, &st, AT_SYMLINK_NOFOLLOW) && !st.st_size);
    assert(!fstatat(d->fd, CAPTURE_JSON_PART, &st, AT_SYMLINK_NOFOLLOW) && !st.st_size);
    absent(d, "frame.ppm"); absent(d, "frame.json");
}
static size_t artifact(CaptureDirectory *d, const char *name, unsigned char *buffer, size_t capacity) {
    int fd = openat(d->fd, name, O_RDONLY | O_NOFOLLOW | O_CLOEXEC); assert(fd >= 0);
    struct stat st;
    assert(!fstat(fd, &st) && S_ISREG(st.st_mode) && (st.st_mode & 0777) == 0600);
    assert(st.st_size >= 0 && (uint64_t)st.st_size < capacity);
    size_t size = (size_t)st.st_size;
    assert(read(fd, buffer, size) == (ssize_t)size && !close(fd));
    buffer[size] = 0; return size;
}
static void occupied_final(CaptureDirectory *d) {
    int fd = openat(d->fd, "frame.ppm", O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    assert(fd >= 0 && write(fd, "retain", 6) == 6 && !close(fd));
}
static SkrVirglTexture gpu_texture(Fixture *f, uint32_t id, unsigned w, unsigned h, int cursor) {
    producer(f);
    GLuint texture_name, framebuffer;
    glGenTextures(1, &texture_name); glBindTexture(GL_TEXTURE_2D, texture_name);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w,h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glGenFramebuffers(1, &framebuffer); glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture_name, 0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glViewport(0,0,w,h); glDisable(GL_SCISSOR_TEST);
    glClearColor(cursor ? 0.5f : 0, 0, cursor ? 0 : 1, cursor ? 0.5f : 1);
    glClear(GL_COLOR_BUFFER_BIT);
    if (!cursor) {
        glEnable(GL_SCISSOR_TEST); glScissor(0,0,w/2,h);
        glClearColor(1,0,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glScissor(w/2,h/2,w-w/2,h-h/2);
        glClearColor(0,1,0,1); glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glDeleteFramebuffers(1, &framebuffer);
    assert(texture_name && glGetError() == GL_NO_ERROR);
    return (SkrVirglTexture){.resource_id=id, .texture_id=texture_name, .target=2,
        .format=VIRGL_FORMAT_R8G8B8A8_UNORM, .width=w, .height=h};
}
static SkrVirtioGpuResult flush_resource(Fixture *f, const SkrVirglTexture *image) {
    producer(f);
    SkrVirtioGpuRect crop = {0,0,image->width,image->height};
    return sink_present(f->state, 0, image, crop, crop);
}
static void finish(Fixture *f, CaptureDirectory *d, int expected) {
    epoxy_glReadPixels = real_read_pixels;
    end(f, expected);
    assert(!fclose(f->log));
    remove_directory(d);
}
static void live_signal_capture(void) {
    Fixture f; capture_fixture(&f);
    assert(!unsetenv("EXO_NATIVE_CAPTURE_DIR"));
    struct sigaction initial, now;
    assert(!sigaction(SIGUSR2, NULL, &initial));
    assert(configure_capture(&f.out) && !f.state->capture);
    SkrVirglTexture scanout = gpu_texture(&f, 7, WIDTH, HEIGHT, 0);
    SkrVirtioGpuRect crop = {0,0,WIDTH,HEIGHT};
    assert(sink_scanout(f.state, 0, &scanout, crop) == SKR_VIRTIO_GPU_OK && !capture_reads);
    CaptureDirectory d = directory();
    assert(!setenv("EXO_NATIVE_CAPTURE_DIR", d.name, 1));
    assert(configure_capture(&f.out));
    assert(!unsetenv("EXO_NATIVE_CAPTURE_DIR"));
    /* Same live factory path, but early boot frames do not trigger capture. */
    assert(f.out.capture_status == P1_CAPTURE_WAITING);
    assert(flush_resource(&f, &scanout) == SKR_VIRTIO_GPU_OK && !capture_reads);
    SkrVirglTexture cursor = gpu_texture(&f, 9, 64,64, 1);
    SkrVirtioGpuCursor pointer = {.resource_id=9, .x=6, .y=4};
    assert(sink_cursor(f.state, &pointer, &cursor) == SKR_VIRTIO_GPU_OK);
    empty_partial(&d);
    uint64_t before = f.out.frames;
    assert(!raise(SIGUSR2));
    assert(f.out.capture_status == P1_CAPTURE_WAITING && f.out.frames == before && !capture_reads);
    producer(&f);
    assert(sink_cursor(f.state, &pointer, &cursor) == SKR_VIRTIO_GPU_OK);
    assert(f.out.capture_status == P1_CAPTURE_ARMED && !capture_reads);
    empty_partial(&d);
    assert(flush_resource(&f, &scanout) == SKR_VIRTIO_GPU_OK);
    assert(!f.out.failed && f.out.capture_status == P1_CAPTURE_COMPLETE && capture_reads == 1);
    unsigned char ppm[512], meta[2048], rgba[WIDTH*HEIGHT*4], again[512];
    size_t bytes = artifact(&d, "frame.ppm", ppm, sizeof ppm);
    const char header[] = "P6\n8 6\n255\n";
    assert(bytes == sizeof header - 1 + WIDTH*HEIGHT*3 && !memcmp(ppm, header, sizeof header - 1));
    /* Independent framebuffer read after publication proves the file is the
     * actual composed native image, including the cursor and row orientation. */
    real_read_pixels(0,0,WIDTH,HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    assert(glGetError() == GL_NO_ERROR);
    unsigned red=0, green=0, blue=0, blend=0;
    for (unsigned y=0; y<HEIGHT; ++y) for (unsigned x=0; x<WIDTH; ++x) {
        const unsigned char *p = ppm + sizeof header - 1 + (y*WIDTH+x)*3;
        assert(!memcmp(p, rgba+((HEIGHT-1-y)*WIDTH+x)*4, 3));
        red += p[0] == 255 && !p[1] && !p[2];
        green += !p[0] && p[1] == 255 && !p[2];
        blue += !p[0] && !p[1] && p[2] == 255;
        blend += p[0] == 128 && (p[1] == 127 || p[2] == 127);
    }
    assert(red && green && blue && blend);
    artifact(&d, "frame.json", meta, sizeof meta);
    assert(strstr((char *)meta, "\"resource_id\":7") && strstr((char *)meta, "\"cursor_resource_id\":9"));
    assert(strstr((char *)meta, "\"frame\":5") && strstr((char *)meta, "\"resource_frame\":3"));
    assert(strstr((char *)meta, "\"presentation_confirmed\":true"));
    assert(strstr((char *)meta, "\"physical_panel_observed\":false"));
    assert(strstr((char *)meta, "\"performance_measurement\":false"));
    assert(!raise(SIGUSR2) && flush_resource(&f, &scanout) == SKR_VIRTIO_GPU_OK);
    assert(capture_reads == 1 && artifact(&d, "frame.ppm", again, sizeof again) == bytes);
    assert(!memcmp(ppm, again, bytes) && !p1_native_presenter_capture_request(&f.out));
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 0));
    require_log(&f, "capture=complete frame=5 resource=7");
    finish(&f, &d, 1);
    assert(!sigaction(SIGUSR2, NULL, &now) && now.sa_handler == initial.sa_handler);
    puts("live signal: early/cursor exclusion, GPU pixels+cursor, PPM orientation, metadata, once and restoration PASS");
}
static void clear_and_rotation(void) {
    Fixture f; capture_fixture(&f);
    CaptureDirectory d = directory();
    assert(p1_native_presenter_capture_configure(&f.out, d.fd, 0));
    assert(p1_native_presenter_capture_request(&f.out));
    sink_reset(f.state);
    assert(sink_scanout(f.state, 0, NULL, (SkrVirtioGpuRect){0}) == SKR_VIRTIO_GPU_OK);
    assert(f.out.capture_status == P1_CAPTURE_ARMED && !capture_reads);
    empty_partial(&d);
    f.out.rotation = 90;
    SkrVirglTexture scanout = gpu_texture(&f, 17, HEIGHT, WIDTH, 0);
    assert(sink_scanout(f.state, 0, &scanout, (SkrVirtioGpuRect){0,0,HEIGHT,WIDTH}) == SKR_VIRTIO_GPU_OK);
    assert(f.out.capture_status == P1_CAPTURE_COMPLETE && capture_reads == 1);
    unsigned char ppm[512], rgba[WIDTH*HEIGHT*4], meta[2048];
    artifact(&d, "frame.ppm", ppm, sizeof ppm);
    real_read_pixels(0,0,WIDTH,HEIGHT,GL_RGBA,GL_UNSIGNED_BYTE,rgba);
    for (unsigned y=0; y<HEIGHT; ++y) for (unsigned x=0; x<WIDTH; ++x)
        assert(!memcmp(ppm+11+(y*WIDTH+x)*3, rgba+((HEIGHT-1-y)*WIDTH+x)*4, 3));
    artifact(&d, "frame.json", meta, sizeof meta);
    assert(strstr((char *)meta, "\"rotation\":90") && strstr((char *)meta, "\"resource_id\":17"));
    finish(&f, &d, 1);
    puts("clear/reset exclusion and rotated composed resource PASS");
}
static void capture_failures(unsigned failure_kind) {
    Fixture f; capture_fixture(&f);
    CaptureDirectory d = directory();
    SkrVirglTexture scanout = gpu_texture(&f, 7, WIDTH, HEIGHT, 0);
    assert(sink_scanout(f.state, 0, &scanout, (SkrVirtioGpuRect){0,0,WIDTH,HEIGHT}) == SKR_VIRTIO_GPU_OK);
    assert(p1_native_presenter_capture_configure(&f.out, d.fd, 0));
    assert(p1_native_presenter_capture_request(&f.out));
    EGLBoolean (*saved_swap)(EGLDisplay,EGLSurface) = epoxy_eglSwapBuffers;
    if (failure_kind == 0) epoxy_eglSwapBuffers = swap_failure;
    if (failure_kind == 1) query_failure = 1;
    if (failure_kind == 2) fail_readback = 1;
    if (failure_kind == 3) occupied_final(&d); /* publish race must not overwrite */
    struct rlimit file_limit;
    struct sigaction file_signal;
    if (failure_kind == 4) {
        assert(!getrlimit(RLIMIT_FSIZE, &file_limit));
        struct sigaction ignored = {0};
        ignored.sa_handler = SIG_IGN; sigemptyset(&ignored.sa_mask);
        assert(!sigaction(SIGXFSZ, &ignored, &file_signal));
        struct rlimit limited = file_limit; limited.rlim_cur = 64;
        assert(file_limit.rlim_cur >= 64 && !setrlimit(RLIMIT_FSIZE, &limited));
    }
    uint64_t frames = f.out.frames;
    SkrVirtioGpuResult result = flush_resource(&f, &scanout);
    if (failure_kind == 4) {
        assert(!setrlimit(RLIMIT_FSIZE, &file_limit));
        assert(!sigaction(SIGXFSZ, &file_signal, NULL));
    }
    epoxy_eglSwapBuffers = saved_swap;
    assert(result == (failure_kind < 2 ? SKR_VIRTIO_GPU_ERROR : SKR_VIRTIO_GPU_OK));
    assert(f.out.failed == (failure_kind < 2) && f.out.frames == frames + (failure_kind >= 2));
    assert(f.out.capture_status == P1_CAPTURE_FAILED && capture_reads == 1);
    absent(&d, "frame.json");
    if (failure_kind == 3) {
        unsigned char prior[32];
        assert(artifact(&d, "frame.ppm", prior, sizeof prior) == 6 && !memcmp(prior, "retain", 6));
    } else absent(&d, "frame.ppm");
    if (failure_kind == 4) {
        struct stat st;
        assert(f.out.capture_error == EFBIG);
        assert(!fstatat(d.fd, CAPTURE_PPM_PART, &st, AT_SYMLINK_NOFOLLOW) && st.st_size == 64);
        require_log(&f, "capture=failed stage=write");
    }
    require_log(&f, "capture=failed");
    finish(&f, &d, failure_kind >= 2);
    printf("capture failure=%u: no accepted JSON, presentation semantics preserved PASS\n", failure_kind);
}
static void setup_guards(void) {
    Fixture f; capture_fixture(&f);
    CaptureDirectory d = directory();
    assert(!fchmod(d.fd, 0755));
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 0) && errno == EPERM);
    assert(!fchmod(d.fd, 0700));
    assert(p1_native_presenter_readback(&f.out, f.pixels, sizeof f.pixels));
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 0) && errno == EBUSY);
    assert(p1_native_presenter_readback(&f.out, NULL, 0));
    struct sigaction ignored = {0}, previous;
    ignored.sa_handler = SIG_IGN; sigemptyset(&ignored.sa_mask);
    assert(!sigaction(SIGUSR2, &ignored, &previous));
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 1) && errno == EBUSY);
    assert(!sigaction(SIGUSR2, &previous, NULL));
    sigset_t set, old_mask;
    sigemptyset(&set); sigaddset(&set, SIGUSR2);
    assert(!sigprocmask(SIG_BLOCK, &set, &old_mask));
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 1) && errno == EBUSY);
    assert(!sigprocmask(SIG_SETMASK, &old_mask, NULL));
    f.out.native_width = f.state->native.width = 4096;
    f.out.native_height = f.state->native.height = 4096;
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 0) && errno == EOVERFLOW);
    f.out.native_width = f.state->native.width = WIDTH;
    f.out.native_height = f.state->native.height = HEIGHT;
    assert(!symlinkat("/dev/null", d.fd, "frame.ppm"));
    assert(!p1_native_presenter_capture_configure(&f.out, d.fd, 0) && errno == EEXIST);
    assert(!unlinkat(d.fd, "frame.ppm", 0));
    absent(&d, CAPTURE_PPM_PART); absent(&d, CAPTURE_JSON_PART);
    assert(p1_native_presenter_capture_configure(&f.out, d.fd, 0));
    assert(!p1_native_presenter_readback(&f.out, f.pixels, sizeof f.pixels));
    empty_partial(&d);
    finish(&f, &d, 1);
    assert(f.out.capture_status == P1_CAPTURE_FAILED && !f.out.failed && !capture_reads);
    puts("private directory, signal ownership/mask, size, symlink, readback exclusivity and cancellation PASS");
}
int main(void) {
    live_signal_capture(); clear_and_rotation();
    for (unsigned i=0; i<5; ++i) capture_failures(i);
    setup_guards();
    puts("native presenter capture: PASS (Mesa composed pixels; no physical/guest/performance claim)");
    return 0;
}
