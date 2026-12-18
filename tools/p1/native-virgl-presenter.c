/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Native host sink: the existing NVIDIA backend owns the EGL output. Images
 * come directly from upstream VirGL; the CPU never supplies displayed pixels.
 * Shader copies canonical texture storage, as QEMU's FBO presentation does.
 */
#define _POSIX_C_SOURCE 200809L
#define EGL_NO_PLATFORM_SPECIFIC_TYPES 1
#include "native-virgl-presenter.h"
#include "native-output-device.h"
#include "native-presenter-geometry.h"
#include <epoxy/egl.h>
#include <epoxy/gl.h>
#include <virgl_hw.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <math.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define CAPTURE_PPM_PART "frame.ppm.part"
#define CAPTURE_JSON_PART "frame.json.part"
#define CAPTURE_MAX_RGBA (16u * 1024u * 1024u)

typedef struct NativeCapture {
    unsigned char *pixels;
    size_t rgba_bytes;
    int directory, pixels_fd, metadata_fd, signal_request;
    uint64_t after_frame;
    struct timespec requested;
} NativeCapture;

typedef struct ImportedImage {
    SkrVirglTexture source;
    EGLImageKHR image;
    GLuint texture;
    int opaque;
} ImportedImage;
typedef struct NativeState {
    P1NativeOutputDevice native;
    P1NativePresenter *owner;
    FILE *log;
    ImportedImage scanout, cursor;
    SkrVirtioGpuRect crop;
    SkrVirtioGpuCursor pointer;
    GLuint program;
    GLint sampler, opaque;
    unsigned char *readback;
    size_t readback_bytes;
    NativeCapture *capture;
} NativeState;
typedef enum PresentCause {
    PRESENT_SCANOUT, PRESENT_FLUSH, PRESENT_CURSOR, PRESENT_DISABLE, PRESENT_RESET
} PresentCause;

static volatile sig_atomic_t capture_signal_requested;
static NativeState *capture_signal_owner;
static struct sigaction capture_previous_action;

static void capture_signal(int number) {
    (void)number;
    capture_signal_requested = 1;
}
static void capture_failed(NativeState *s, const char *stage, int code) {
    if (!s->capture || s->owner->capture_status == P1_CAPTURE_COMPLETE ||
        s->owner->capture_status == P1_CAPTURE_FAILED) return;
    s->owner->capture_status = P1_CAPTURE_FAILED;
    s->owner->capture_error = code ? code : EIO;
    fprintf(s->log, "native-presenter capture=failed stage=%s code=%d\n",
            stage, s->owner->capture_error);
}
static void capture_storage_close(NativeCapture *c) {
    if (!c) return;
    if (c->pixels_fd >= 0) (void)close(c->pixels_fd);
    if (c->metadata_fd >= 0) (void)close(c->metadata_fd);
    if (c->directory >= 0) (void)close(c->directory);
    free(c->pixels); free(c);
}
static int capture_write(int fd, const void *data, size_t bytes) {
    const unsigned char *p = data;
    unsigned interruptions = 0;
    while (bytes) {
        ssize_t n = write(fd, p, bytes);
        if (n < 0 && errno == EINTR && ++interruptions <= 16) continue;
        if (n <= 0) { if (!n) errno = EIO; return 0; }
        p += (size_t)n; bytes -= (size_t)n;
    }
    return 1;
}
static void capture_publish(NativeState *s, PresentCause cause) {
    NativeCapture *c = s->capture;
    const size_t row = (size_t)s->native.width * 3;
    const size_t pixels = (size_t)s->native.width * s->native.height;
    /* Compact RGBA in place, then reverse rows with the preallocated scratch
     * row. PPM is top-left RGB; glReadPixels returns bottom-left RGBA. */
    for (size_t i = 0; i < pixels; ++i)
        for (size_t k = 0; k < 3; ++k) c->pixels[3*i+k] = c->pixels[4*i+k];
    unsigned char *temporary = c->pixels + c->rgba_bytes;
    for (unsigned y = 0; y < s->native.height / 2; ++y) {
        unsigned char *a = c->pixels + y * row;
        unsigned char *b = c->pixels + (s->native.height - 1 - y) * row;
        memcpy(temporary, a, row); memcpy(a, b, row); memcpy(b, temporary, row);
    }
    char header[64], metadata[1536];
    int h = snprintf(header, sizeof header, "P6\n%u %u\n255\n",
                     s->native.width, s->native.height);
    struct timespec confirmed;
    if (clock_gettime(CLOCK_MONOTONIC, &confirmed)) {
        capture_failed(s, "clock", errno); return;
    }
    int m = snprintf(metadata, sizeof metadata,
        "{\"schema\":\"p1-composed-resource-capture-v1\",\"kind\":\"resource\","
        "\"cause\":\"%s\",\"native_width\":%u,\"native_height\":%u,\"rotation\":%u,"
        "\"resource_id\":%u,\"texture_id\":%u,\"cursor_resource_id\":%u,"
        "\"crop\":[%u,%u,%u,%u],\"frame\":%" PRIu64 ",\"resource_frame\":%" PRIu64 ","
        "\"producer\":%" PRIu64 ",\"consumer\":%" PRIu64 ","
        "\"requested_after_frame\":%" PRIu64 ",\"request_seen_monotonic\":[%" PRId64 ",%ld],"
        "\"confirmed_monotonic\":[%" PRId64 ",%ld],\"pixel_bytes\":%zu,"
        "\"format\":\"P6 RGB8 top-left\",\"capture_source\":\"composed-back-buffer\","
        "\"capture_uploaded_pixels\":false,\"physical_panel_observed\":false,"
        "\"performance_measurement\":false,\"presentation_confirmed\":true}\n",
        cause == PRESENT_SCANOUT ? "scanout" : "flush",
        s->native.width, s->native.height, s->owner->rotation,
        s->scanout.source.resource_id, s->scanout.source.texture_id,
        s->cursor.source.resource_id, s->crop.x, s->crop.y, s->crop.width, s->crop.height,
        s->owner->frames, s->owner->resource_frames,
        s->owner->producer_frame, s->owner->consumer_frame, c->after_frame,
        (int64_t)c->requested.tv_sec, c->requested.tv_nsec,
        (int64_t)confirmed.tv_sec, confirmed.tv_nsec, pixels * 3);
    if (h < 0 || (size_t)h >= sizeof header || m < 0 || (size_t)m >= sizeof metadata) {
        capture_failed(s, "metadata_size", EOVERFLOW); return;
    }
    if (!capture_write(c->pixels_fd, header, (size_t)h) ||
        !capture_write(c->pixels_fd, c->pixels, pixels * 3) || fsync(c->pixels_fd) ||
        !capture_write(c->metadata_fd, metadata, (size_t)m) || fsync(c->metadata_fd)) {
        capture_failed(s, "write", errno); return;
    }
    int image_close = close(c->pixels_fd); c->pixels_fd = -1;
    int image_errno = errno;
    int meta_close = close(c->metadata_fd); c->metadata_fd = -1;
    if (image_close || meta_close) {
        capture_failed(s, "close", image_close ? image_errno : errno); return;
    }
    /* linkat is atomic and refuses an existing final name. The final JSON is
     * published last; an image without it is not an accepted capture. */
    if (linkat(c->directory, CAPTURE_PPM_PART, c->directory, "frame.ppm", 0) ||
        linkat(c->directory, CAPTURE_JSON_PART, c->directory, "frame.json", 0)) {
        capture_failed(s, "publish", errno); return;
    }
    (void)unlinkat(c->directory, CAPTURE_PPM_PART, 0);
    (void)unlinkat(c->directory, CAPTURE_JSON_PART, 0);
    s->owner->capture_status = P1_CAPTURE_COMPLETE;
    fprintf(s->log, "native-presenter capture=complete frame=%" PRIu64
            " resource=%u producer=%" PRIu64 " consumer=%" PRIu64
            " files=frame.ppm,frame.json physical_panel_observed=false performance_measurement=false\n",
            s->owner->frames, s->scanout.source.resource_id,
            s->owner->producer_frame, s->owner->consumer_frame);
}

static SkrVirtioGpuResult failure(NativeState *s, const char *where) {
    capture_failed(s, "presentation", EIO);
    s->owner->failed = 1;
    fprintf(s->log, "native-presenter error stage=%s egl=0x%x gl=0x%x errno=%d\n",
            where, eglGetError(), eglGetCurrentContext() == EGL_NO_CONTEXT ?
                0u : glGetError(), errno);
    fflush(s->log);
    return SKR_VIRTIO_GPU_ERROR;
}
static int current(NativeState *s) {
    return eglBindAPI(EGL_OPENGL_ES_API) &&
        eglMakeCurrent(s->native.display, s->native.surface,
                       s->native.surface, s->native.context);
}
/* Synchronize the current producer with the consumer before sharing storage.
 * Both the renderer and native output use this initialized EGL display.
 * No glFinish, implicit infinite wait or CPU readback is used. */
static int completed(NativeState *s) {
    EGLSyncKHR fence = eglCreateSyncKHR(s->native.display, EGL_SYNC_FENCE_KHR, NULL);
    if (fence == EGL_NO_SYNC_KHR) return 0;
    EGLint status = eglClientWaitSyncKHR(s->native.display, fence,
        EGL_SYNC_FLUSH_COMMANDS_BIT_KHR, UINT64_C(500000000));
    EGLBoolean destroyed = eglDestroySyncKHR(s->native.display, fence);
    return status == EGL_CONDITION_SATISFIED_KHR && destroyed;
}
static void discard(NativeState *s, ImportedImage *image, int native_current) {
    if (image->texture && native_current) glDeleteTextures(1, &image->texture);
    if (image->image != EGL_NO_IMAGE_KHR)
        (void)eglDestroyImageKHR(s->native.display, image->image);
    *image = (ImportedImage){0};
}
static int same_image(const ImportedImage *a, const SkrVirglTexture *b) {
    return a->image != EGL_NO_IMAGE_KHR && a->source.resource_id == b->resource_id &&
        a->source.texture_id == b->texture_id && a->source.target == b->target &&
        a->source.width == b->width && a->source.height == b->height &&
        a->source.format == b->format && a->source.flags == b->flags;
}
static int source_format(uint32_t format, int *opaque, int *srgb) {
    *opaque = 0; *srgb = 0;
    switch (format) {
    case VIRGL_FORMAT_B8G8R8A8_UNORM: case VIRGL_FORMAT_R8G8B8A8_UNORM: return 1;
    case VIRGL_FORMAT_B8G8R8X8_UNORM: case VIRGL_FORMAT_R8G8B8X8_UNORM:
        *opaque = 1; return 1;
    case VIRGL_FORMAT_B8G8R8A8_SRGB: case VIRGL_FORMAT_R8G8B8A8_SRGB:
        *srgb = 1; return 1;
    case VIRGL_FORMAT_B8G8R8X8_SRGB: case VIRGL_FORMAT_R8G8B8X8_SRGB:
        *srgb = 1; *opaque = 1; return 1;
    default: return 0;
    }
}
/* Called with the upstream renderer current. No source sampler state is
 * changed or guessed from BGRA naming; EGLImage contains canonical storage. */
static SkrVirtioGpuResult import_image(NativeState *s, ImportedImage *slot,
                                       const SkrVirglTexture *source) {
    int opaque = 0, srgb = 0;
    if (!source || source->target != 2 || !source->resource_id || !source->texture_id ||
        !source->width || !source->height || source->width > 16384 || source->height > 16384 ||
        !source_format(source->format, &opaque, &srgb)) return SKR_VIRTIO_GPU_INVALID;
    if (eglGetCurrentDisplay() != s->native.display ||
        eglGetCurrentContext() == EGL_NO_CONTEXT ||
        eglGetCurrentContext() == s->native.context || !glIsTexture(source->texture_id))
        return failure(s, "source_context");
    if (!completed(s)) return failure(s, "producer_fence");
    if (same_image(slot, source)) return SKR_VIRTIO_GPU_OK;
    const EGLint attrs[] = {EGL_GL_TEXTURE_LEVEL_KHR, 0,
        EGL_IMAGE_PRESERVED_KHR, EGL_TRUE, EGL_NONE};
    EGLImageKHR image = eglCreateImageKHR(s->native.display, eglGetCurrentContext(),
        EGL_GL_TEXTURE_2D_KHR, (EGLClientBuffer)(uintptr_t)source->texture_id, attrs);
    if (image == EGL_NO_IMAGE_KHR) return failure(s, "create_image");
    if (!current(s)) {
        (void)eglDestroyImageKHR(s->native.display, image);
        return failure(s, "import_context");
    }
    if (srgb && !epoxy_has_gl_extension("GL_EXT_texture_sRGB_decode")) {
        (void)eglDestroyImageKHR(s->native.display, image);
        return failure(s, "srgb_copy_capability");
    }
    GLuint texture = 0;
    glGenTextures(1, &texture); glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glEGLImageTargetTexture2DOES(GL_TEXTURE_2D, (GLeglImageOES)image);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    /* Scanout copies encoded framebuffer values; it is not a new lighting
     * pass. Skip sRGB decode on sRGB storage to match a framebuffer blit. */
    if (srgb) glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SRGB_DECODE_EXT, GL_SKIP_DECODE_EXT);
    if (!texture || glGetError() != GL_NO_ERROR) {
        if (texture) glDeleteTextures(1, &texture);
        (void)eglDestroyImageKHR(s->native.display, image);
        return failure(s, "import_storage");
    }
    discard(s, slot, 1);
    *slot = (ImportedImage){*source, image, texture, opaque};
    fprintf(s->log, "native-presenter import resource=%u texture=%u size=%ux%u format=%u flags=%u\n",
        source->resource_id, source->texture_id, source->width, source->height,
        source->format, source->flags);
    return SKR_VIRTIO_GPU_OK;
}

static int valid_rect(const SkrVirglTexture *t, SkrVirtioGpuRect r) {
    return r.width && r.height && r.x < t->width && r.y < t->height &&
        r.width <= t->width - r.x && r.height <= t->height - r.y;
}
static void draw_image(NativeState *s, const ImportedImage *image,
                       const P1PresenterGeometry *geometry, SkrVirtioGpuRect source,
                       double x, double y, double width, double height, int opaque) {
    float positions[8];
    p1_presenter_quad(geometry, x, y, width, height, positions);
    float x0 = (float)source.x / image->source.width;
    float x1 = (float)((uint64_t)source.x + source.width) / image->source.width;
    float y0 = (float)source.y / image->source.height;
    float y1 = (float)((uint64_t)source.y + source.height) / image->source.height;
    /* QEMU window presentation blits without flipping Y_0_TOP storage. In
     * top-left logical coordinates that means texture top is t=1-y/H.
     * Nonzero crop uses the same resource coordinates before host rotation. */
    if (image->source.flags & VIRGL_RESOURCE_Y_0_TOP) { y0 = 1-y0; y1 = 1-y1; }
    const float texcoords[] = {x0,y0, x1,y0, x0,y1, x1,y1};
    glBindTexture(GL_TEXTURE_2D, image->texture);
    glUniform1f(s->opaque, opaque || image->opaque ? 1.0f : 0.0f);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, positions);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, texcoords);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
static SkrVirtioGpuResult present(NativeState *s, PresentCause cause) {
    if (s->capture && s->capture->signal_request && capture_signal_requested &&
        s->owner->capture_status == P1_CAPTURE_WAITING)
        (void)p1_native_presenter_capture_request(s->owner);
    int capture = s->capture && s->owner->capture_status == P1_CAPTURE_ARMED &&
                  (cause == PRESENT_SCANOUT || cause == PRESENT_FLUSH) &&
                  s->scanout.texture && s->scanout.source.resource_id;
    if (!current(s)) return failure(s, "present_context");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_BLEND); glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, (GLsizei)s->native.width, (GLsizei)s->native.height);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glUseProgram(s->program); glActiveTexture(GL_TEXTURE0);
    glUniform1i(s->sampler, 0); glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    if (s->scanout.texture) {
        P1PresenterGeometry geometry;
        if (!p1_presenter_geometry(&geometry, s->native.width, s->native.height,
                s->crop.width, s->crop.height, s->owner->rotation))
            return failure(s, "scanout_geometry");
        draw_image(s, &s->scanout, &geometry, s->crop,
                   0, 0, s->crop.width, s->crop.height, 1);
        if (s->cursor.texture) {
            /* Clip the rotated cursor to the logical scanout, including the
             * negative positions and hotspot retained by the VirtIO adapter. */
            /* Scissor uses integer pixel boxes, while the scaled quad can
             * start between pixels. Include exactly the pixel centers inside
             * its extent instead of rounding the continuous width twice. */
            int x = (int)ceil(geometry.offset_x - 0.5);
            int y = (int)ceil(geometry.offset_y - 0.5);
            int w = (int)ceil(s->native.width - geometry.offset_x - 0.5) - x;
            int h = (int)ceil(s->native.height - geometry.offset_y - 0.5) - y;
            glEnable(GL_SCISSOR_TEST);
            glScissor(x, y, w, h);
            glEnable(GL_BLEND);
            glBlendEquation(GL_FUNC_ADD);
            glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
            double cx = p1_presenter_signed_position(s->pointer.x) - s->pointer.hot_x;
            double cy = p1_presenter_signed_position(s->pointer.y) - s->pointer.hot_y;
            draw_image(s, &s->cursor, &geometry, (SkrVirtioGpuRect){0,0,64,64}, cx,cy,64,64,0);
            glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST);
        }
    }
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    if (s->readback) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, s->native.width, s->native.height,
                     GL_RGBA, GL_UNSIGNED_BYTE, s->readback);
    }
    /* Do not misattribute an existing draw error to optional readback. */
    if (glGetError() != GL_NO_ERROR) return failure(s, "compose_fence");
    if (capture) {
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, s->native.width, s->native.height,
                     GL_RGBA, GL_UNSIGNED_BYTE, s->capture->pixels);
        GLenum error = glGetError();
        if (error != GL_NO_ERROR) {
            capture_failed(s, "readback_gl", (int)error);
            capture = 0;
        }
    }
    if (!completed(s)) return failure(s, "compose_fence");
    if (!eglSwapBuffers(s->native.display, s->native.surface)) return failure(s, "swap");
    EGLuint64KHR produced = 0, consumed = 0;
    if (!eglQueryStreamu64KHR(s->native.display, s->native.stream,
                             EGL_PRODUCER_FRAME_KHR, &produced)) return failure(s, "producer_counter");
    for (unsigned i = 0; i < 100; ++i) {
        if (!eglQueryStreamu64KHR(s->native.display, s->native.stream,
                                 EGL_CONSUMER_FRAME_KHR, &consumed)) return failure(s, "consumer_counter");
        if (consumed >= produced) break;
        const struct timespec delay = {.tv_sec=0, .tv_nsec=5000000};
        nanosleep(&delay, NULL);
    }
    if (!produced || produced <= s->owner->producer_frame || consumed < produced)
        return failure(s, "consumer_timeout");
    const char *kind, *reason;
    switch (cause) {
    case PRESENT_SCANOUT: case PRESENT_FLUSH:
        ++s->owner->resource_frames; kind = "resource";
        reason = cause == PRESENT_SCANOUT ? "scanout" : "flush";
        break;
    case PRESENT_CURSOR:
        ++s->owner->cursor_frames; kind = "cursor"; reason = "cursor";
        break;
    case PRESENT_DISABLE: case PRESENT_RESET:
        ++s->owner->clear_frames; kind = "clear";
        reason = cause == PRESENT_DISABLE ? "disable" : "reset";
        break;
    default: return failure(s, "present_cause");
    }
    ++s->owner->frames;
    s->owner->producer_frame = produced;
    s->owner->consumer_frame = consumed;
    fprintf(s->log, "native-presenter frame=%" PRIu64 " producer=%" PRIu64
        " consumer=%" PRIu64 " resource=%u cursor=%u readback=%d"
        " kind=%s cause=%s resource_frames=%" PRIu64 " cursor_frames=%" PRIu64
        " clear_frames=%" PRIu64 "\n", s->owner->frames,
        s->owner->producer_frame, s->owner->consumer_frame, s->scanout.source.resource_id,
        s->cursor.source.resource_id, s->readback != NULL || capture, kind, reason,
        s->owner->resource_frames, s->owner->cursor_frames, s->owner->clear_frames);
    if (capture) capture_publish(s, cause);
    return SKR_VIRTIO_GPU_OK;
}

static SkrVirtioGpuResult sink_scanout(void *cookie, uint32_t index,
                                      const SkrVirglTexture *image, SkrVirtioGpuRect crop) {
    NativeState *s = cookie;
    if (!s || s->owner->failed || index) return SKR_VIRTIO_GPU_ERROR;
    if (image) {
        if (!valid_rect(image, crop)) return SKR_VIRTIO_GPU_INVALID;
        SkrVirtioGpuResult r = import_image(s, &s->scanout, image);
        if (r != SKR_VIRTIO_GPU_OK) return r;
        s->crop = crop;
    } else {
        if (!current(s)) return failure(s, "disable_context");
        discard(s, &s->scanout, 1);
        s->crop = (SkrVirtioGpuRect){0};
    }
    return present(s, image ? PRESENT_SCANOUT : PRESENT_DISABLE);
}
static SkrVirtioGpuResult sink_present(void *cookie, uint32_t index,
    const SkrVirglTexture *image, SkrVirtioGpuRect crop, SkrVirtioGpuRect damage) {
    NativeState *s = cookie;
    if (!s || s->owner->failed || index || !image ||
        s->scanout.source.resource_id != image->resource_id || !valid_rect(image, damage) ||
        memcmp(&crop, &s->crop, sizeof crop)) return SKR_VIRTIO_GPU_INVALID;
    SkrVirtioGpuResult r = import_image(s, &s->scanout, image);
    return r == SKR_VIRTIO_GPU_OK ? present(s, PRESENT_FLUSH) : r;
}
static SkrVirtioGpuResult sink_cursor(void *cookie, const SkrVirtioGpuCursor *pointer,
                                     const SkrVirglTexture *image) {
    NativeState *s = cookie;
    if (!s || s->owner->failed || !pointer || pointer->scanout) return SKR_VIRTIO_GPU_ERROR;
    if (image) {
        if (image->width != 64 || image->height != 64 || pointer->hot_x >= 64 || pointer->hot_y >= 64)
            return SKR_VIRTIO_GPU_INVALID;
        SkrVirtioGpuResult r = import_image(s, &s->cursor, image);
        if (r != SKR_VIRTIO_GPU_OK) return r;
    } else {
        if (!current(s)) return failure(s, "hide_cursor_context");
        discard(s, &s->cursor, 1);
    }
    s->pointer = *pointer;
    return s->scanout.texture ? present(s, PRESENT_CURSOR) : SKR_VIRTIO_GPU_OK;
}
static SkrVirtioGpuResult sink_release(void *cookie, uint32_t id) {
    NativeState *s = cookie;
    if (!s || s->owner->failed) return SKR_VIRTIO_GPU_ERROR;
    /* The portable adapter disables dependents before release. */
    if (s->scanout.source.resource_id == id || s->cursor.source.resource_id == id)
        return failure(s, "release_live_image");
    return SKR_VIRTIO_GPU_OK;
}
static void sink_reset(void *cookie) {
    NativeState *s = cookie;
    if (!s) return;
    int usable = current(s);
    discard(s, &s->scanout, usable); discard(s, &s->cursor, usable);
    s->crop = (SkrVirtioGpuRect){0}; s->pointer = (SkrVirtioGpuCursor){0};
    if (!usable || present(s, PRESENT_RESET) != SKR_VIRTIO_GPU_OK) s->owner->failed = 1;
}

static GLuint compile_shader(GLenum kind, const char *source, FILE *log) {
    GLuint shader = glCreateShader(kind);
    glShaderSource(shader, 1, &source, NULL); glCompileShader(shader);
    GLint ok = 0; glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char info[2048] = {0}; glGetShaderInfoLog(shader, sizeof info, NULL, info);
        fprintf(log, "native-presenter shader=%s\n", info);
        glDeleteShader(shader); return 0;
    }
    return shader;
}
static int option_number(const char **cursor, unsigned limit, unsigned *value) {
    const char *p = *cursor;
    if (*p < '0' || *p > '9' || (*p == '0' && p[1] >= '0' && p[1] <= '9')) return 0;
    unsigned result = 0;
    do {
        unsigned digit = (unsigned)(*p - '0');
        if (result > (limit - digit) / 10) return 0;
        result = result * 10 + digit;
        ++p;
    } while (*p >= '0' && *p <= '9');
    *cursor = p; *value = result;
    return 1;
}
static int parse_options(const char *text, unsigned *w, unsigned *h, unsigned *r) {
    if (!text || !*text || strlen(text) > 20) return 0;
    const char *p = text;
    if (!option_number(&p, 4096, w) || *p++ != 'x' ||
        !option_number(&p, 4096, h) || *p++ != ':' ||
        !option_number(&p, 270, r) || *p) return 0;
    return *w && *h && (*r == 0 || *r == 90 || *r == 180 || *r == 270);
}
int p1_native_presenter_open(P1NativePresenter *out, const char *options, FILE *log) {
    unsigned w = 0, h = 0, rotation = 0;
    if (!out || out->state || !parse_options(options, &w,&h,&rotation)) return 0;
    NativeState *s = calloc(1, sizeof *s);
    if (!s) return 0;
    *out = (P1NativePresenter){.state=s, .native_width=w, .native_height=h, .rotation=rotation};
    s->owner = out; s->log = log ? log : stderr;
    if (!p1_native_output_device_open(&s->native, w,h)) goto failed;
    out->display = s->native.display;
    if (!epoxy_has_egl_extension(s->native.display, "EGL_KHR_gl_texture_2D_image") ||
        !epoxy_has_egl_extension(s->native.display, "EGL_KHR_fence_sync") ||
        !epoxy_has_egl_extension(s->native.display, "EGL_KHR_stream") ||
        !epoxy_has_gl_extension("GL_OES_EGL_image")) goto failed;
    const char *renderer = (const char *)glGetString(GL_RENDERER);
    const char *vendor = (const char *)glGetString(GL_VENDOR);
    if (!renderer || !vendor || !strstr(vendor,"NVIDIA") ||
        strstr(renderer,"llvmpipe") || strstr(renderer,"softpipe")) goto failed;
    const char *vs = "attribute vec2 p; attribute vec2 t; varying highp vec2 uv;"
        "void main(){gl_Position=vec4(p,0.,1.);uv=t;}";
    const char *fs = "precision highp float; varying highp vec2 uv; uniform sampler2D s;"
        "uniform float opaque; void main(){vec4 c=texture2D(s,uv);"
        "gl_FragColor=vec4(c.rgb,mix(c.a,1.,opaque));}";
    GLuint vertex = compile_shader(GL_VERTEX_SHADER, vs, s->log);
    GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fs, s->log);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        goto failed;
    }
    s->program = glCreateProgram();
    glAttachShader(s->program, vertex); glAttachShader(s->program, fragment);
    glBindAttribLocation(s->program, 0, "p"); glBindAttribLocation(s->program, 1, "t");
    glLinkProgram(s->program); glDeleteShader(vertex); glDeleteShader(fragment);
    GLint linked = 0; glGetProgramiv(s->program, GL_LINK_STATUS, &linked);
    s->sampler = glGetUniformLocation(s->program, "s");
    s->opaque = glGetUniformLocation(s->program, "opaque");
    if (!linked || s->sampler < 0 || s->opaque < 0 || glGetError() != GL_NO_ERROR) goto failed;
    out->sink = (SkrVirglPresenter){.context=s, .num_scanouts=1,
        .set_scanout=sink_scanout, .present=sink_present, .cursor=sink_cursor,
        .release=sink_release, .reset=sink_reset};
    int rotated = rotation == 90 || rotation == 270;
    out->sink.displays[0] = (SkrVirtioGpuRect){0,0,rotated?h:w,rotated?w:h};
    fprintf(s->log, "native-presenter open native=%ux%u guest=%ux%u rotation=%u"
        " vendor=%s renderer=%s cpu_upload=0 readback=0\n", w,h,
        out->sink.displays[0].width, out->sink.displays[0].height, rotation, vendor,renderer);
    return 1;
failed:
    (void)failure(s, "open");
    (void)p1_native_presenter_close(out);
    return 0;
}
int p1_native_presenter_readback(P1NativePresenter *out, unsigned char *buffer, size_t bytes) {
    if (!out || !out->state || out->failed) return 0;
    NativeState *s = out->state;
    size_t needed = (size_t)out->native_width * out->native_height * 4;
    if ((!buffer && bytes) || (buffer && (bytes != needed || s->capture))) return 0;
    s->readback = buffer; s->readback_bytes = bytes;
    fprintf(s->log, "native-presenter qualification_readback=%d bytes=%zu\n", buffer != NULL, bytes);
    return 1;
}
int p1_native_presenter_capture_configure(P1NativePresenter *out, int directory_fd,
                                          int signal_request) {
    if (!out || !out->state || out->failed || (signal_request != 0 && signal_request != 1)) {
        errno = EINVAL; return 0;
    }
    NativeState *s = out->state;
    if (s->capture || s->readback) { errno = EBUSY; return 0; }
    const size_t width = s->native.width, height = s->native.height;
    if (width != out->native_width || height != out->native_height) { errno = EINVAL; return 0; }
    if (!width || !height || width > 4096 || height > 4096 ||
        width * height > CAPTURE_MAX_RGBA / 4) { errno = EOVERFLOW; return 0; }
    struct stat st;
    if (fstat(directory_fd, &st)) return 0;
    if (!S_ISDIR(st.st_mode) || st.st_uid != geteuid() ||
        (st.st_mode & 07777) != 0700) { errno = EPERM; return 0; }
    struct sigaction previous;
    if (signal_request) {
        sigset_t mask;
        if (sigaction(SIGUSR2, NULL, &previous) || sigprocmask(SIG_SETMASK, NULL, &mask)) return 0;
        if (capture_signal_owner || (previous.sa_flags & SA_SIGINFO) || previous.sa_handler != SIG_DFL ||
            sigismember(&mask, SIGUSR2)) { errno = EBUSY; return 0; }
    }
    NativeCapture *c = calloc(1, sizeof *c);
    if (!c) return 0;
    c->directory = c->pixels_fd = c->metadata_fd = -1;
    c->rgba_bytes = width * height * 4;
    c->directory = fcntl(directory_fd, F_DUPFD_CLOEXEC, 3);
    if (c->directory < 0) goto bad;
    const char *final[] = {"frame.ppm", "frame.json"};
    for (unsigned i = 0; i < 2; ++i) {
        if (!fstatat(c->directory, final[i], &st, AT_SYMLINK_NOFOLLOW)) { errno = EEXIST; goto bad; }
        if (errno != ENOENT) goto bad;
    }
    c->pixels = malloc(c->rgba_bytes + width * 3);
    if (!c->pixels) goto bad;
    c->pixels_fd = openat(c->directory, CAPTURE_PPM_PART,
                         O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (c->pixels_fd < 0) goto bad;
    c->metadata_fd = openat(c->directory, CAPTURE_JSON_PART,
                           O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (c->metadata_fd < 0) goto bad;
    if (signal_request) {
        struct sigaction action = {0};
        action.sa_handler = capture_signal; action.sa_flags = SA_RESTART;
        sigemptyset(&action.sa_mask);
        capture_signal_requested = 0;
        if (sigaction(SIGUSR2, &action, &capture_previous_action)) goto bad;
        if ((capture_previous_action.sa_flags & SA_SIGINFO) ||
            capture_previous_action.sa_handler != SIG_DFL) {
            (void)sigaction(SIGUSR2, &capture_previous_action, NULL);
            errno = EBUSY; goto bad;
        }
        capture_signal_owner = s;
    }
    c->signal_request = signal_request;
    s->capture = c; out->capture_status = P1_CAPTURE_WAITING;
    fprintf(s->log, "native-presenter capture=configured trigger=%s pid=%ld rgba_bytes=%zu"
            " physical_panel_observed=false performance_measurement=false\n",
            signal_request ? "SIGUSR2" : "owner-api", (long)getpid(), c->rgba_bytes);
    return 1;
bad: {
        int error = errno;
        capture_storage_close(c); errno = error;
        return 0;
    }
}
int p1_native_presenter_capture_request(P1NativePresenter *out) {
    if (!out || !out->state || out->failed || out->capture_status != P1_CAPTURE_WAITING) {
        errno = EINVAL; return 0;
    }
    NativeState *s = out->state;
    if (!s->capture) { errno = EINVAL; return 0; }
    if (clock_gettime(CLOCK_MONOTONIC, &s->capture->requested)) {
        capture_failed(s, "request_clock", errno); return 0;
    }
    s->capture->after_frame = out->frames;
    out->capture_status = P1_CAPTURE_ARMED;
    fprintf(s->log, "native-presenter capture=requested after_frame=%" PRIu64 "\n", out->frames);
    return 1;
}
int p1_native_presenter_close(P1NativePresenter *out) {
    if (!out) return 0;
    if (!out->state) return 1;
    NativeState *s = out->state;
    capture_failed(s, "closed_without_resource", ECANCELED);
    if (capture_signal_owner == s) {
        struct sigaction action;
        if (!sigaction(SIGUSR2, NULL, &action) && action.sa_handler == capture_signal)
            (void)sigaction(SIGUSR2, &capture_previous_action, NULL);
        capture_signal_owner = NULL;
    }
    capture_storage_close(s->capture); s->capture = NULL;
    int ok = !out->failed;
    int usable = s->native.ready && current(s);
    discard(s, &s->scanout, usable); discard(s, &s->cursor, usable);
    if (s->program && usable) glDeleteProgram(s->program);
    if (s->native.ready && (!usable || glGetError() != GL_NO_ERROR)) ok = 0;
    fprintf(s->log, "native-presenter close frames=%" PRIu64 " success=%d"
        " resource_frames=%" PRIu64 " cursor_frames=%" PRIu64 " clear_frames=%" PRIu64 "\n",
        out->frames, ok, out->resource_frames, out->cursor_frames, out->clear_frames);
    p1_native_output_device_close(&s->native);
    free(s);
    out->state = NULL; out->display = NULL; out->sink = (SkrVirglPresenter){0};
    out->failed = !ok;
    return ok;
}
