/* SPDX-License-Identifier: MIT
 * Native host VirGL qualification through upstream virglrenderer.
 * Uses upstream tests/testvirgl_encode.c unchanged to produce real VirGL
 * commands. EGLDevice callbacks supply contexts; no guest, DRM node, window,
 * scanout, VT or physical presentation is involved.
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#define EGL_NO_PLATFORM_SPECIFIC_TYPES 1
#include <epoxy/egl.h>
#include <epoxy/gl.h>
#include <virglrenderer.h>
#ifdef P1_NATIVE_OUTPUT
#include "native-egloutput.h"
#endif
#include "virgl_hw.h"
#include "virgl_protocol.h"
#include "testvirgl_encode.h"
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <link.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#define WIDTH 64
#define HEIGHT 64
#define FRAME_BYTES (WIDTH * HEIGHT * 4)
#define MAX_DEVICES 64
#define VIRGL_SOURCE_COMMIT "ca50e008863837e094747a69974dde3ae148aeaa"

struct backend {
    EGLDisplay display;
    EGLConfig config;
    EGLSurface surface;
    EGLContext anchor;
    EGLContext share;
    int gles;
    int software;
    int callback_error;
    unsigned contexts_created;
    unsigned contexts_destroyed;
    uint32_t last_fence;
};

struct vertex { float position[4]; float color[4]; };
static const char *output_dir;
static unsigned submission_count;
static int submission_error;
static int native_output_enabled;
static unsigned native_presentations;
#ifdef P1_NATIVE_OUTPUT
static P1NativeOutput native_output;
#endif

static void json_string(const char *s)
{
    if (!s) { fputs("null", stdout); return; }
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        if (*p == '"' || *p == '\\') printf("\\%c", *p);
        else if (*p < 0x20) printf("\\u%04x", *p);
        else putchar(*p);
    }
    putchar('"');
}

static void string_event(const char *name, const char *value)
{
    fputs("{\"event\":", stdout); json_string(name);
    fputs(",\"value\":", stdout); json_string(value); puts("}");
}

static int fail(const char *stage, int code)
{
    fputs("{\"event\":\"error\",\"stage\":", stdout); json_string(stage);
    printf(",\"code\":%d}\n", code); return 0;
}

static uint64_t now_ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + (uint64_t)t.tv_nsec;
}

static uint64_t hash_bytes(const void *data, size_t size)
{
    const unsigned char *p = data;
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < size; ++i) { hash ^= p[i]; hash *= UINT64_C(1099511628211); }
    return hash;
}

static int save_bytes(const char *name, const void *data, size_t size)
{
    if (!output_dir) return 1;
    char path[4096];
    int n = snprintf(path, sizeof(path), "%s/%s", output_dir, name);
    if (n < 0 || (size_t)n >= sizeof(path)) return fail("artifact_path", ENAMETOOLONG);
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (fd < 0) return fail("artifact_open", errno);
    size_t written = 0;
    while (written < size) {
        ssize_t result = write(fd, (const char *)data + written, size - written);
        if (result < 0 && errno == EINTR) continue;
        if (result <= 0) { int err = errno; close(fd); return fail("artifact_write", err); }
        written += (size_t)result;
    }
    if (close(fd)) return fail("artifact_close", errno);
    return 1;
}

static int has_extension(const char *list, const char *wanted)
{
    if (!list) return 0;
    size_t n = strlen(wanted);
    for (const char *p = list; (p = strstr(p, wanted)); p += n)
        if ((p == list || p[-1] == ' ') && (p[n] == ' ' || p[n] == '\0')) return 1;
    return 0;
}

static int is_software(const char *text)
{
    static const char *const names[] = { "llvmpipe", "softpipe", "lavapipe", "swrast",
        "swiftshader", "software rasterizer", "software renderer" };
    for (size_t i = 0; text && i < sizeof(names) / sizeof(names[0]); ++i)
        if (strcasestr(text, names[i])) return 1;
    return 0;
}

static EGLContext create_context(struct backend *b, int major, int minor,
                                 EGLContext share, int compat)
{
    EGLint attrs[9], n = 0;
    attrs[n++] = EGL_CONTEXT_MAJOR_VERSION_KHR; attrs[n++] = major;
    attrs[n++] = EGL_CONTEXT_MINOR_VERSION_KHR; attrs[n++] = minor;
    if (!b->gles && major >= 3) {
        attrs[n++] = EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR;
        attrs[n++] = compat ? EGL_CONTEXT_OPENGL_COMPATIBILITY_PROFILE_BIT_KHR
                           : EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR;
    }
    attrs[n++] = EGL_NONE;
    if (!eglBindAPI(b->gles ? EGL_OPENGL_ES_API : EGL_OPENGL_API)) return EGL_NO_CONTEXT;
    return eglCreateContext(b->display, b->config, share, attrs);
}

static virgl_renderer_gl_context create_gl_context(void *cookie, int scanout,
                                                   struct virgl_renderer_gl_ctx_param *p)
{
    struct backend *b = cookie;
    if (scanout || !p || (p->shared && b->share == EGL_NO_CONTEXT)) {
        b->callback_error = 1; fail("callback_context_parameters", EINVAL); return NULL;
    }
    EGLContext context = create_context(b, p->major_ver, p->minor_ver,
                                        p->shared ? b->share : EGL_NO_CONTEXT, p->compat_ctx);
    EGLint error = context == EGL_NO_CONTEXT ? eglGetError() : EGL_SUCCESS;
    printf("{\"event\":\"context_create\",\"major\":%d,\"minor\":%d,"
           "\"shared\":%s,\"compat\":%s,\"success\":%s,\"egl_error\":%d}\n",
           p->major_ver, p->minor_ver, p->shared ? "true" : "false",
           p->compat_ctx ? "true" : "false", context != EGL_NO_CONTEXT ? "true" : "false", error);
    if (context != EGL_NO_CONTEXT) {
        ++b->contexts_created;
        if (!p->shared) b->share = context;
    }
    return (virgl_renderer_gl_context)context;
}

static void destroy_gl_context(void *cookie, virgl_renderer_gl_context context)
{
    struct backend *b = cookie;
    EGLContext c = (EGLContext)context;
    /* Upstream cleanup also visits optional, never-created helper contexts. */
    if (c == EGL_NO_CONTEXT) return;
    if (c == b->share) b->share = EGL_NO_CONTEXT;
    if (!eglDestroyContext(b->display, c)) {
        b->callback_error = 1; fail("callback_context_destroy", eglGetError());
    } else ++b->contexts_destroyed;
}

static int make_current(void *cookie, int scanout, virgl_renderer_gl_context context)
{
    struct backend *b = cookie;
    if (scanout) { b->callback_error = 1; return -EINVAL; }
    EGLSurface surface = context ? b->surface : EGL_NO_SURFACE;
    if (!eglBindAPI(b->gles ? EGL_OPENGL_ES_API : EGL_OPENGL_API) ||
        !eglMakeCurrent(b->display, surface, surface, (EGLContext)context)) {
        b->callback_error = 1; fail("callback_make_current", eglGetError()); return -EIO;
    }
    return 0;
}

static void write_fence(void *cookie, uint32_t fence)
{
    struct backend *b = cookie;
    b->last_fence = fence;
    printf("{\"event\":\"fence_retired\",\"fence\":%u}\n", fence);
}

static int init_egl(struct backend *b, unsigned device_index, const char *expected_vendor,
                    int allow_software)
{
    const char *client = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    string_event("egl_client_extensions", client);
    if (!has_extension(client, "EGL_EXT_platform_device") ||
        !(has_extension(client, "EGL_EXT_device_enumeration") ||
          has_extension(client, "EGL_EXT_device_base"))) return fail("egl_device_extensions", ENOTSUP);
    EGLDeviceEXT devices[MAX_DEVICES]; EGLint count = 0;
    if (!eglQueryDevicesEXT(MAX_DEVICES, devices, &count)) return fail("eglQueryDevicesEXT", eglGetError());
    printf("{\"event\":\"egl_devices\",\"count\":%d,\"selected\":%u}\n", count, device_index);
    if (device_index >= (unsigned)count) return fail("device_index", ERANGE);
    const char *device_ext = eglQueryDeviceStringEXT(devices[device_index], EGL_EXTENSIONS);
    string_event("egl_device_extensions", device_ext);
    b->software = has_extension(device_ext, "EGL_MESA_device_software");
    if (b->software && !allow_software) return fail("software_device_rejected", ENODEV);
    b->display = eglGetPlatformDisplayEXT(EGL_PLATFORM_DEVICE_EXT, devices[device_index], NULL);
    if (b->display == EGL_NO_DISPLAY) return fail("eglGetPlatformDisplayEXT", eglGetError());
    EGLint major = 0, minor = 0;
#ifdef P1_NATIVE_OUTPUT
    if (native_output_enabled) {
        if (b->display != (EGLDisplay)native_output.display)
            return fail("native_output_display_identity", EXDEV);
        const char *version = eglQueryString(b->display, EGL_VERSION);
        if (!version || sscanf(version, "%d.%d", &major, &minor) != 2)
            return fail("borrowed_egl_version", EIO);
    } else
#endif
    if (!eglInitialize(b->display, &major, &minor)) return fail("eglInitialize", eglGetError());
    printf("{\"event\":\"egl_version\",\"major\":%d,\"minor\":%d}\n", major, minor);
    string_event("egl_vendor", eglQueryString(b->display, EGL_VENDOR));
    string_event("egl_display_extensions", eglQueryString(b->display, EGL_EXTENSIONS));
    if (!eglBindAPI(b->gles ? EGL_OPENGL_ES_API : EGL_OPENGL_API)) return fail("eglBindAPI", eglGetError());
    const EGLint config_attrs[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, b->gles ? EGL_OPENGL_ES3_BIT_KHR : EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE };
    count = 0;
    if (!eglChooseConfig(b->display, config_attrs, &b->config, 1, &count) || count != 1)
        return fail("eglChooseConfig", eglGetError());
    const EGLint surface_attrs[] = { EGL_WIDTH, WIDTH, EGL_HEIGHT, HEIGHT, EGL_NONE };
    b->surface = eglCreatePbufferSurface(b->display, b->config, surface_attrs);
    if (b->surface == EGL_NO_SURFACE) return fail("eglCreatePbufferSurface", eglGetError());
    static const int gl_versions[][2] = { {4,6}, {4,5}, {4,3}, {3,3}, {3,2}, {3,0} };
    static const int es_versions[][2] = { {3,2}, {3,1}, {3,0} };
    const int (*versions)[2] = b->gles ? es_versions : gl_versions;
    size_t versions_count = b->gles ? sizeof(es_versions) / sizeof(es_versions[0])
                                  : sizeof(gl_versions) / sizeof(gl_versions[0]);
    for (size_t i = 0; i < versions_count; ++i) {
        b->anchor = create_context(b, versions[i][0], versions[i][1], EGL_NO_CONTEXT, 0);
        if (b->anchor != EGL_NO_CONTEXT) break;
        printf("{\"event\":\"anchor_attempt\",\"major\":%d,\"minor\":%d,\"egl_error\":%d}\n",
               versions[i][0], versions[i][1], eglGetError());
    }
    if (b->anchor == EGL_NO_CONTEXT) return fail("anchor_context", ENOTSUP);
    if (!eglMakeCurrent(b->display, b->surface, b->surface, b->anchor)) return fail("anchor_current", eglGetError());
    const char *vendor = (const char *)glGetString(GL_VENDOR);
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    string_event("gl_vendor", vendor); string_event("gl_renderer", renderer);
    string_event("gl_version", (const char *)glGetString(GL_VERSION));
    string_event("glsl_version", (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION));
    if (!vendor || !renderer || glGetError() != GL_NO_ERROR) return fail("gl_identity", EIO);
    b->software |= is_software(renderer) || is_software(vendor);
    if (b->software && !allow_software) return fail("software_renderer_rejected", ENODEV);
    if (!strcasestr(vendor, expected_vendor)) return fail("unexpected_gl_vendor", ENODEV);
    return 1;
}

static int read_caps(void)
{
    for (uint32_t id = 1; id <= 2; ++id) {
        uint32_t version = 0, size = 0;
        virgl_renderer_get_cap_set(id, &version, &size);
        if (!size || size > 65536) return fail("capset_size", EINVAL);
        void *bytes = calloc(1, size);
        if (!bytes) return fail("caps_allocate", ENOMEM);
        virgl_renderer_fill_caps(id, version, bytes);
        printf("{\"event\":\"virgl_caps\",\"id\":%u,\"version\":%u,\"bytes\":%u,"
               "\"fnv1a64\":\"%016" PRIx64 "\"", id, version, size, hash_bytes(bytes, size));
        if (size >= sizeof(struct virgl_caps_v1)) {
            const struct virgl_caps_v1 *v1 = bytes;
            printf(",\"glsl_level\":%u,\"max_render_targets\":%u,\"max_samples\":%u",
                   v1->glsl_level, v1->max_render_targets, v1->max_samples);
        }
        if (id == 2 && size >= sizeof(struct virgl_caps_v2)) {
            const struct virgl_caps_v2 *v2 = bytes;
            printf(",\"max_texture_2d_size\":%u,\"capability_bits\":%u,\"capability_bits_v2\":%u",
                   v2->max_texture_2d_size, v2->capability_bits, v2->capability_bits_v2);
        }
        puts("}");
        char name[64]; snprintf(name, sizeof(name), "caps-%u.bin", id);
        int ok = save_bytes(name, bytes, size); free(bytes);
        if (!ok) return 0;
    }
    return 1;
}

static void flush_commands(struct virgl_context *ctx)
{
    if (!ctx->cbuf->cdw || submission_error) return;
    size_t size = (size_t)ctx->cbuf->cdw * 4;
    char name[64]; snprintf(name, sizeof(name), "commands-%03u.bin", submission_count);
    if (!save_bytes(name, ctx->cbuf->buf, size)) { submission_error = 1; return; }
    uint64_t hash = hash_bytes(ctx->cbuf->buf, size);
    int result = virgl_renderer_submit_cmd(ctx->cbuf->buf, ctx->ctx_id, (int)ctx->cbuf->cdw);
    printf("{\"event\":\"virgl_submit\",\"index\":%u,\"dwords\":%u,\"fnv1a64\":\"%016" PRIx64 "\",\"result\":%d}\n",
           submission_count++, ctx->cbuf->cdw, hash, result);
    if (result) submission_error = result;
    ctx->cbuf->cdw = 0;
}

static int fence_wait(struct backend *b, unsigned fence, int context)
{
    int rc = virgl_renderer_create_fence((int)fence, (uint32_t)context);
    if (rc) return fail("virgl_create_fence", rc);
    uint64_t deadline = now_ns() + UINT64_C(5000000000);
    while (b->last_fence < fence) {
        virgl_renderer_poll();
        if (now_ns() >= deadline) return fail("virgl_fence_timeout", ETIMEDOUT);
        if (b->last_fence < fence) nanosleep(&(struct timespec){ .tv_nsec = 50000 }, NULL);
    }
    return !b->callback_error;
}

static int resource_create(struct virgl_resource *resource, uint32_t handle,
                            uint32_t target, uint32_t format, uint32_t bind,
                            unsigned width, unsigned height, struct iovec *iov)
{
    memset(resource, 0, sizeof(*resource));
    resource->handle = handle; resource->base.target = target;
    resource->base.format = format; resource->base.bind = bind;
    resource->base.width0 = width; resource->base.height0 = height;
    resource->base.depth0 = 1; resource->base.array_size = 1;
    resource->iovs = iov; resource->niovs = iov ? 1 : 0;
    struct virgl_renderer_resource_create_args args = { .handle = handle,
        .target = target, .format = format, .bind = bind, .width = width,
        .height = height, .depth = 1, .array_size = 1 };
    /* Follow upstream tests: ATTACH_BACKING updates the renderer's pipe resource. */
    int rc = virgl_renderer_resource_create(&args, NULL, 0);
    if (rc) return fail("virgl_resource_create", rc);
    if (iov && (rc = virgl_renderer_resource_attach_iov((int)handle, iov, 1))) {
        virgl_renderer_resource_unref(handle);
        return fail("virgl_resource_attach_iov", rc);
    }
    return 1;
}

static int pixel_is(const unsigned char *p, const unsigned char expected[4])
{
    for (unsigned i = 0; i < 4; ++i)
        if (abs((int)p[i] - (int)expected[i]) > 1) return 0;
    return 1;
}

#ifdef P1_NATIVE_OUTPUT
static int present_resource(struct virgl_resource *res, const unsigned char *expected,
                            unsigned frame, int drawn)
{
    struct virgl_renderer_resource_info info = {0};
    int rc = virgl_renderer_resource_get_info((int)res->handle, &info);
    if (rc || !info.tex_id || info.width != WIDTH || info.height != HEIGHT)
        return fail("present_resource_info", rc ? rc : EINVAL);
    virgl_renderer_force_ctx_0();
    EGLDisplay display = eglGetCurrentDisplay();
    EGLContext context = eglGetCurrentContext();
    if (display != (EGLDisplay)native_output.display || context == EGL_NO_CONTEXT)
        return fail("present_resource_context", EXDEV);
    const EGLint attrs[] = {EGL_GL_TEXTURE_LEVEL_KHR, 0,
                            EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    EGLImageKHR image = eglCreateImageKHR(display, context, EGL_GL_TEXTURE_2D_KHR,
                                         (EGLClientBuffer)(uintptr_t)info.tex_id, attrs);
    if (image == EGL_NO_IMAGE_KHR) return fail("present_egl_image", eglGetError());
    P1NativeOutputFrame result;
    int pass = p1_native_output_present(&native_output, (uintptr_t)image,
                                       expected, WIDTH, HEIGHT, &result);
    if (!eglDestroyImageKHR(display, image)) pass = 0;
    /* Native presentation changed the actual current context outside VirGL.
     * This upstream API clears both cached contexts and forces make_current. */
    virgl_renderer_force_ctx_0();
    char name[80];
    snprintf(name, sizeof(name), "output-%s-%03u.rgba", drawn ? "draw" : "clear", frame);
    int saved = result.pixels && result.bytes && save_bytes(name, result.pixels, result.bytes);
    printf("{\"event\":\"native_output\",\"frame\":%u,\"drawn\":%s,"
           "\"width\":%u,\"height\":%u,\"mismatched_pixels\":%u,\"swapped\":%s,"
           "\"producer_frame\":%" PRIu64 ",\"consumer_frame\":%" PRIu64 ","
           "\"counters_valid\":%s,\"fnv1a64\":\"%016" PRIx64 "\",\"pass\":%s}\n",
           frame, drawn ? "true" : "false", native_output.width, native_output.height,
           result.mismatched_pixels, result.swapped ? "true" : "false",
           result.producer_frame, result.consumer_frame, result.counters_valid ? "true" : "false",
           result.pixels ? hash_bytes(result.pixels, result.bytes) : 0,
           pass && saved ? "true" : "false");
    if (pass && saved) ++native_presentations;
    return pass && saved;
}
#endif

static int readback(struct virgl_context *ctx, struct virgl_resource *res,
                    unsigned char *pixels, unsigned frame, int drawn, int green)
{
    memset(pixels, 0xa5, FRAME_BYTES);
    struct virgl_box box = { .x = 0, .y = 0, .z = 0, .w = WIDTH, .h = HEIGHT, .d = 1 };
    int rc = virgl_renderer_transfer_read_iov(res->handle, ctx->ctx_id, 0, WIDTH * 4, 0,
                                            &box, 0, NULL, 0);
    if (rc) return fail("virgl_transfer_read_iov", rc);
    const unsigned char blue[4] = {0,0,255,255};
    const unsigned char foreground[4] = { green ? 0 : 255, green ? 255 : 0, 0, 255 };
    unsigned background_count = 0, foreground_count = 0, unknown = 0, patch_mismatches = 0;
    for (unsigned y = 0; y < HEIGHT; ++y) {
        for (unsigned x = 0; x < WIDTH; ++x) {
            const unsigned char *p = pixels + (y * WIDTH + x) * 4;
            if (pixel_is(p, blue)) ++background_count;
            else if (pixel_is(p, foreground)) ++foreground_count;
            else ++unknown;
            if (drawn && x >= 29 && x <= 34 && y >= 29 && y <= 34 && !pixel_is(p, foreground))
                ++patch_mismatches;
            if ((x < 4 || x >= WIDTH - 4 || y < 4 || y >= HEIGHT - 4) && !pixel_is(p, blue))
                ++patch_mismatches;
        }
    }
    int pass = !unknown && !patch_mismatches && (drawn
        ? foreground_count == 1152 && background_count == 2944
        : foreground_count == 0 && background_count == WIDTH * HEIGHT);
    printf("{\"event\":\"virgl_pixels\",\"frame\":%u,\"stage\":\"%s\",\"foreground\":\"%s\","
           "\"background_pixels\":%u,\"foreground_pixels\":%u,\"unknown_pixels\":%u,"
           "\"patch_mismatches\":%u,\"fnv1a64\":\"%016" PRIx64 "\",\"pass\":%s}\n",
           frame, drawn ? "draw" : "clear", green ? "green" : "red", background_count,
           foreground_count, unknown, patch_mismatches, hash_bytes(pixels, FRAME_BYTES), pass ? "true" : "false");
    char name[64]; snprintf(name, sizeof(name), "%s-%03u.rgba", drawn ? "draw" : "clear", frame);
    int saved = save_bytes(name, pixels, FRAME_BYTES);
#ifdef P1_NATIVE_OUTPUT
    if (native_output_enabled && saved && pass)
        return present_resource(res, pixels, frame, drawn);
#endif
    return saved && pass;
}

static int run_commands(struct backend *b, unsigned frames)
{
    uint32_t buffer[VIRGL_MAX_CMDBUF_DWORDS] = {0};
    struct virgl_cmd_buf command_buffer = { .buf = buffer };
    struct virgl_context ctx = { .flush = flush_commands, .cbuf = &command_buffer, .ctx_id = 1 };
    unsigned char pixels[FRAME_BYTES]; struct iovec iov = { .iov_base = pixels, .iov_len = sizeof(pixels) };
    struct virgl_resource target, vertices;
    int context_live = 0, target_live = 0, vertices_live = 0, success = 0;
    const char name[] = "p1-host-virgl-probe";
    int rc = virgl_renderer_context_create(ctx.ctx_id, sizeof(name) - 1, name);
    if (rc) return fail("virgl_context_create", rc);
    context_live = 1;
    if (!resource_create(&target, 1, PIPE_TEXTURE_2D, VIRGL_FORMAT_R8G8B8A8_UNORM,
                         VIRGL_BIND_RENDER_TARGET | VIRGL_BIND_SAMPLER_VIEW, WIDTH, HEIGHT, &iov)) goto cleanup;
    target_live = 1; virgl_renderer_ctx_attach_resource(ctx.ctx_id, target.handle);
    if (!resource_create(&vertices, 2, PIPE_BUFFER, VIRGL_FORMAT_R8_UNORM,
                         VIRGL_BIND_VERTEX_BUFFER, 3 * sizeof(struct vertex), 1, NULL)) goto cleanup;
    vertices_live = 1; virgl_renderer_ctx_attach_resource(ctx.ctx_id, vertices.handle);
    struct virgl_surface surface = { .handle = 1 };
    surface.base.format = PIPE_FORMAT_R8G8B8A8_UNORM; surface.base.texture = &target.base;
    virgl_encoder_create_surface(&ctx, surface.handle, &target, &surface.base);
    struct pipe_framebuffer_state framebuffer = { .nr_cbufs = 1 };
    framebuffer.cbufs[0] = &surface.base;
    virgl_encoder_set_framebuffer_state(&ctx, &framebuffer);
    struct pipe_vertex_element elements[2] = {0};
    elements[0].src_offset = offsetof(struct vertex, position);
    elements[1].src_offset = offsetof(struct vertex, color);
    elements[0].src_format = elements[1].src_format = PIPE_FORMAT_R32G32B32A32_FLOAT;
    virgl_encoder_create_vertex_elements(&ctx, 2, 2, elements);
    virgl_encode_bind_object(&ctx, 2, VIRGL_OBJECT_VERTEX_ELEMENTS);
    struct pipe_vertex_buffer vertex_buffer = { .stride = sizeof(struct vertex), .buffer = &vertices.base };
    virgl_encoder_set_vertex_buffers(&ctx, 1, &vertex_buffer);
    const char vertex_shader[] = "VERT\nDCL IN[0]\nDCL IN[1]\nDCL OUT[0], POSITION\nDCL OUT[1], COLOR\n"
        "0: MOV OUT[1], IN[1]\n1: MOV OUT[0], IN[0]\n2: END\n";
    const char fragment_shader[] = "FRAG\nDCL IN[0], COLOR, LINEAR\nDCL OUT[0], COLOR\n"
        "0: MOV OUT[0], IN[0]\n1: END\n";
    struct pipe_shader_state shader = {0};
    if (virgl_encode_shader_state(&ctx, 3, PIPE_SHADER_VERTEX, &shader, vertex_shader) ||
        virgl_encode_shader_state(&ctx, 4, PIPE_SHADER_FRAGMENT, &shader, fragment_shader)) goto cleanup;
    virgl_encode_bind_shader(&ctx, 3, PIPE_SHADER_VERTEX);
    virgl_encode_bind_shader(&ctx, 4, PIPE_SHADER_FRAGMENT);
    uint32_t shaders[PIPE_SHADER_TYPES] = {0};
    shaders[PIPE_SHADER_VERTEX] = 3; shaders[PIPE_SHADER_FRAGMENT] = 4;
    virgl_encode_link_shader(&ctx, shaders);
    struct pipe_blend_state blend = {0}; blend.rt[0].colormask = PIPE_MASK_RGBA;
    virgl_encode_blend_state(&ctx, 5, &blend); virgl_encode_bind_object(&ctx, 5, VIRGL_OBJECT_BLEND);
    struct pipe_depth_stencil_alpha_state dsa = {0};
    virgl_encode_dsa_state(&ctx, 6, &dsa); virgl_encode_bind_object(&ctx, 6, VIRGL_OBJECT_DSA);
    struct pipe_rasterizer_state rasterizer = {0};
    rasterizer.cull_face = PIPE_FACE_NONE; rasterizer.half_pixel_center = 1;
    rasterizer.bottom_edge_rule = 1; rasterizer.depth_clip = 1;
    virgl_encode_rasterizer_state(&ctx, 7, &rasterizer);
    virgl_encode_bind_object(&ctx, 7, VIRGL_OBJECT_RASTERIZER);
    struct pipe_viewport_state viewport = { .scale = { WIDTH / 2.0f, HEIGHT / 2.0f, 0.5f },
                                          .translate = { WIDTH / 2.0f, HEIGHT / 2.0f, 0.5f } };
    virgl_encoder_set_viewport_states(&ctx, 0, 1, &viewport);
    for (unsigned frame = 0; frame < frames; ++frame) {
        uint64_t start = now_ns();
        int green = frame & 1;
        union pipe_color_union blue = { .f = {0,0,1,1} };
        virgl_encode_clear(&ctx, PIPE_CLEAR_COLOR0, &blue, 0.0, 0);
        flush_commands(&ctx);
        if (submission_error || !fence_wait(b, 1 + frame * 2, ctx.ctx_id) ||
            !readback(&ctx, &target, pixels, frame, 0, green)) goto cleanup;
        struct vertex triangle[3] = {0};
        const float positions[3][4] = { {-0.75f,-0.75f,0,1}, {0.75f,-0.75f,0,1}, {0,0.75f,0,1} };
        for (unsigned v = 0; v < 3; ++v) {
            memcpy(triangle[v].position, positions[v], sizeof(positions[v]));
            triangle[v].color[0] = green ? 0.0f : 1.0f;
            triangle[v].color[1] = green ? 1.0f : 0.0f;
            triangle[v].color[3] = 1.0f;
        }
        struct pipe_box vertex_box = { .width = sizeof(triangle), .height = 1, .depth = 1 };
        virgl_encoder_inline_write(&ctx, &vertices, 0, 0, &vertex_box, triangle, sizeof(triangle), 0);
        struct pipe_draw_info draw = { .count = 3, .mode = PIPE_PRIM_TRIANGLES };
        virgl_encoder_draw_vbo(&ctx, &draw);
        flush_commands(&ctx);
        if (submission_error || !fence_wait(b, 2 + frame * 2, ctx.ctx_id) ||
            !readback(&ctx, &target, pixels, frame, 1, green)) goto cleanup;
        printf("{\"event\":\"frame_complete\",\"frame\":%u,\"elapsed_ns\":%" PRIu64 "}\n", frame, now_ns() - start);
    }
    success = 1;
cleanup:
    if (vertices_live) { virgl_renderer_ctx_detach_resource(ctx.ctx_id, vertices.handle); virgl_renderer_resource_unref(vertices.handle); }
    if (target_live) { virgl_renderer_ctx_detach_resource(ctx.ctx_id, target.handle); virgl_renderer_resource_unref(target.handle); }
    if (context_live) virgl_renderer_context_destroy(ctx.ctx_id);
    return success && !b->callback_error;
}

static void alarm_handler(int signal_number)
{
    (void)signal_number;
    static const char message[] = "{\"event\":\"timeout\",\"pass\":false,\"scope\":\"native_host_virgl\",\"guest_gpu_tested\":false,\"presentation_tested\":false}\n";
    ssize_t ignored = write(STDOUT_FILENO, message, sizeof(message) - 1);
    (void)ignored; _exit(124);
}

static int loaded_object(struct dl_phdr_info *info, size_t size, void *data)
{
    (void)size; (void)data;
    if (info->dlpi_name && *info->dlpi_name) string_event("loaded_object", info->dlpi_name);
    return 0;
}

static int number(const char *s, unsigned max, unsigned *out)
{
    char *end; errno = 0; unsigned long n = strtoul(s, &end, 10);
    if (errno || !*s || *end || n > max) return 0;
    *out = (unsigned)n; return 1;
}

int main(int argc, char **argv)
{
    unsigned device = 0, frames = 4, timeout = 60;
    int allow_software = 0; const char *vendor = "NVIDIA";
    struct backend b = { .display = EGL_NO_DISPLAY, .surface = EGL_NO_SURFACE,
                         .anchor = EGL_NO_CONTEXT, .share = EGL_NO_CONTEXT, .gles = 1 };
    setvbuf(stdout, NULL, _IONBF, 0); setvbuf(stderr, NULL, _IONBF, 0);
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help")) {
            puts("host-virgl-probe [--api gles|gl] [--device N] [--frames 1..64] [--timeout 1..300]"
                 " [--expect-vendor TEXT] [--output NEW_ABSOLUTE_DIRECTORY] [--allow-software-for-testing]"
#ifdef P1_NATIVE_OUTPUT
                 " [--present-egloutput]"
#endif
                 );
            return 0;
        } else if (!strcmp(argv[i], "--present-egloutput")) {
#ifdef P1_NATIVE_OUTPUT
            if (native_output_enabled) return 2;
            native_output_enabled = 1;
#else
            return 2;
#endif
        } else if (!strcmp(argv[i], "--allow-software-for-testing")) allow_software = 1;
        else if (!strcmp(argv[i], "--api") && i + 1 < argc) {
            const char *api = argv[++i];
            if (!strcmp(api, "gles")) b.gles = 1;
            else if (!strcmp(api, "gl")) b.gles = 0;
            else return 2;
        } else if (!strcmp(argv[i], "--device") && i + 1 < argc) {
            if (!number(argv[++i], MAX_DEVICES - 1, &device)) return 2;
        } else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            if (!number(argv[++i], 64, &frames) || !frames) return 2;
        } else if (!strcmp(argv[i], "--timeout") && i + 1 < argc) {
            if (!number(argv[++i], 300, &timeout) || !timeout) return 2;
        } else if (!strcmp(argv[i], "--expect-vendor") && i + 1 < argc) vendor = argv[++i];
        else if (!strcmp(argv[i], "--output") && i + 1 < argc) output_dir = argv[++i];
        else return 2;
    }
    if (!*vendor || (native_output_enabled && (device || allow_software || frames > 8))) return 2;
    if (output_dir && (*output_dir != '/' || mkdir(output_dir, 0700))) {
        fail("new_output_directory", errno ? errno : EINVAL); return 2;
    }
    struct sigaction action = {0}; action.sa_handler = alarm_handler; sigemptyset(&action.sa_mask);
    if (sigaction(SIGALRM, &action, NULL)) return 2;
    alarm(timeout);
    struct utsname identity;
    if (!uname(&identity)) { string_event("host_machine", identity.machine); string_event("host_kernel", identity.release); }
    string_event("virglrenderer_commit", VIRGL_SOURCE_COMMIT);
    string_event("api", b.gles ? "gles" : "gl");
    printf("{\"event\":\"configuration\",\"frames\":%u,\"timeout_seconds\":%u,\"allow_software_for_testing\":%s}\n",
           frames, timeout, allow_software ? "true" : "false");
    int initialized = 0, success = 0;
#ifdef P1_NATIVE_OUTPUT
    if (native_output_enabled && !p1_native_output_open(&native_output)) goto cleanup;
#endif
    if (!init_egl(&b, device, vendor, allow_software)) goto cleanup;
    struct virgl_renderer_callbacks callbacks = { .version = VIRGL_RENDERER_CALLBACKS_VERSION,
        .write_fence = write_fence, .create_gl_context = create_gl_context,
        .destroy_gl_context = destroy_gl_context, .make_current = make_current };
    int rc = virgl_renderer_init(&b, b.gles ? VIRGL_RENDERER_USE_GLES : 0, &callbacks);
    printf("{\"event\":\"virgl_renderer_init\",\"result\":%d,\"callback_version\":%d}\n", rc, callbacks.version);
    if (rc) goto cleanup;
    initialized = 1;
    if (!read_caps() || !run_commands(&b, frames)) goto cleanup;
    success = 1;
cleanup:
    if (initialized) virgl_renderer_cleanup(&b);
    if (b.callback_error || b.contexts_created != b.contexts_destroyed) success = 0;
    printf("{\"event\":\"context_lifetime\",\"created\":%u,\"destroyed\":%u,\"callback_error\":%s}\n",
           b.contexts_created, b.contexts_destroyed, b.callback_error ? "true" : "false");
    dl_iterate_phdr(loaded_object, NULL);
    if (b.display != EGL_NO_DISPLAY) {
        if (!eglMakeCurrent(b.display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT)) success = 0;
        if (b.anchor != EGL_NO_CONTEXT && !eglDestroyContext(b.display, b.anchor)) success = 0;
        if (b.surface != EGL_NO_SURFACE && !eglDestroySurface(b.display, b.surface)) success = 0;
        if (!native_output_enabled && !eglTerminate(b.display)) success = 0;
    }
#ifdef P1_NATIVE_OUTPUT
    if (native_output_enabled && !p1_native_output_close(&native_output)) success = 0;
#endif
    alarm(0);
    printf("{\"event\":\"result\",\"pass\":%s,\"scope\":\"native_host_virgl\","
           "\"hardware_candidate\":%s,\"software_test\":%s,\"virgl_submissions\":%u,"
           "\"guest_gpu_tested\":false,\"presentation_tested\":%s,"
           "\"native_presentations\":%u,\"optical_confirmation\":false}\n", success ? "true" : "false",
           success && !b.software && !allow_software ? "true" : "false",
           allow_software ? "true" : "false", submission_count,
           native_output_enabled ? "true" : "false", native_presentations);
    return success ? 0 : 1;
}
