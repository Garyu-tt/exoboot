/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Executes production presenter callbacks and the portable GPU cleanup with
 * a Mesa pbuffer. Only the native device and EGLStream counter are replaced.
 * CPU uploads seed software-only test resources, never a production path.
 */
#ifndef P1_PRESENTER_SOURCE
#define P1_PRESENTER_SOURCE "../tools/p1/native-virgl-presenter.c"
#endif
#include P1_PRESENTER_SOURCE
#include <assert.h>

enum { WIDTH = 8, HEIGHT = 6 };
typedef struct Fixture {
    P1NativePresenter out;
    NativeState *state;
    EGLConfig config;
    EGLContext producer;
    FILE *log;
    unsigned char pixels[WIDTH * HEIGHT * 4];
} Fixture;
static EGLuint64KHR sequence;
static int query_failure;

int p1_native_output_device_open(P1NativeOutputDevice *out, unsigned w, unsigned h) {
    (void)out; (void)w; (void)h;
    assert(!"production native open must not run in this software control");
    return 0;
}
void p1_native_output_device_close(P1NativeOutputDevice *out) {
    assert(eglMakeCurrent(out->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT));
    assert(eglDestroyContext(out->display, out->context));
    assert(eglDestroySurface(out->display, out->surface));
    assert(eglTerminate(out->display));
    *out = (P1NativeOutputDevice){0};
}
static EGLBoolean stream_query(EGLDisplay d, EGLStreamKHR stream, EGLenum attribute,
                                EGLuint64KHR *value) {
    (void)d; (void)stream;
    if (attribute == EGL_PRODUCER_FRAME_KHR) ++sequence;
    else {
        assert(attribute == EGL_CONSUMER_FRAME_KHR);
        if (query_failure) return EGL_FALSE;
    }
    *value = sequence;
    return EGL_TRUE;
}
static EGLBoolean swap_failure(EGLDisplay d, EGLSurface surface) {
    (void)d; (void)surface;
    return EGL_FALSE;
}
static void init(Fixture *f) {
    memset(f, 0, sizeof *f);
    f->log = tmpfile(); assert(f->log);
    NativeState *s = calloc(1, sizeof *s); assert(s);
    f->state = s;
    f->out = (P1NativePresenter){.state=s, .native_width=WIDTH, .native_height=HEIGHT};
    s->owner = &f->out; s->log = f->log;
    EGLDisplay display = eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA,
                                                  EGL_DEFAULT_DISPLAY, NULL);
    assert(display != EGL_NO_DISPLAY);
    EGLint major, minor; assert(eglInitialize(display, &major, &minor));
    assert(eglBindAPI(EGL_OPENGL_ES_API));
    const EGLint ca[] = {EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,
        EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLint count = 0;
    assert(eglChooseConfig(display, ca, &f->config, 1, &count) && count == 1);
    const EGLint pa[] = {EGL_WIDTH,WIDTH,EGL_HEIGHT,HEIGHT,EGL_NONE};
    EGLSurface surface = eglCreatePbufferSurface(display, f->config, pa);
    assert(surface != EGL_NO_SURFACE);
    const EGLint co[] = {EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EGLContext context = eglCreateContext(display, f->config, EGL_NO_CONTEXT, co);
    assert(context != EGL_NO_CONTEXT);
    assert(eglMakeCurrent(display, surface, surface, context));
    s->native = (P1NativeOutputDevice){.display=display, .surface=surface,
        .context=context, .stream=(void *)1, .width=WIDTH, .height=HEIGHT, .ready=1};
    f->out.display = display;
    const char *vs = "attribute vec2 p; attribute vec2 t; varying highp vec2 uv;"
        "void main(){gl_Position=vec4(p,0.,1.);uv=t;}";
    const char *fs = "precision highp float; varying highp vec2 uv; uniform sampler2D s;"
        "uniform float opaque; void main(){vec4 c=texture2D(s,uv);"
        "gl_FragColor=vec4(c.rgb,mix(c.a,1.,opaque));}";
    GLuint vertex = compile_shader(GL_VERTEX_SHADER, vs, f->log);
    GLuint fragment = compile_shader(GL_FRAGMENT_SHADER, fs, f->log);
    assert(vertex && fragment);
    s->program = glCreateProgram();
    glAttachShader(s->program, vertex); glAttachShader(s->program, fragment);
    glBindAttribLocation(s->program, 0, "p"); glBindAttribLocation(s->program, 1, "t");
    glLinkProgram(s->program); glDeleteShader(vertex); glDeleteShader(fragment);
    GLint linked = 0; glGetProgramiv(s->program, GL_LINK_STATUS, &linked); assert(linked);
    s->sampler = glGetUniformLocation(s->program, "s");
    s->opaque = glGetUniformLocation(s->program, "opaque");
    assert(s->sampler >= 0 && s->opaque >= 0 && glGetError() == GL_NO_ERROR);
    s->readback = f->pixels; s->readback_bytes = sizeof f->pixels;
    sequence = 0; query_failure = 0;
    epoxy_eglQueryStreamu64KHR = stream_query;
    printf("software-control renderer=%s physical=false\n", glGetString(GL_RENDERER));
}
static char *log_text(Fixture *f) {
    assert(!fflush(f->log) && !fseek(f->log, 0, SEEK_END));
    long length = ftell(f->log); assert(length >= 0);
    char *text = calloc((size_t)length + 1, 1); assert(text);
    rewind(f->log);
    assert(fread(text, 1, (size_t)length, f->log) == (size_t)length);
    assert(!fseek(f->log, 0, SEEK_END));
    return text;
}
static void require_log(Fixture *f, const char *expected) {
    char *text = log_text(f);
    if (!strstr(text, expected)) {
        fprintf(stderr, "missing diagnostic: %s\nactual log:\n%s", expected, text);
        fflush(stderr);
        abort();
    }
    free(text);
}
static void end(Fixture *f, int expected_success) {
    if (f->producer) assert(eglDestroyContext(f->state->native.display, f->producer));
    assert(p1_native_presenter_close(&f->out) == expected_success);
    assert(!f->out.state && !f->out.display && !f->out.sink.context);
    assert(p1_native_presenter_close(&f->out) == 1);
}
static void report(Fixture *f, const char *name) {
    char *text = log_text(f);
    printf("control=%s\n%s", name, text); free(text);
    assert(!fclose(f->log));
}

/* Init/cleanup use the actual portable GPU; no virtqueue command is issued.
 * Every command-bearing backend callback would abort if reached. */
static SkrVirtioGpuResult cap_info(void *p, uint32_t i, SkrVirtioGpuCapset *out) {
    (void)p; assert(i == 0); *out = (SkrVirtioGpuCapset){1,1,1}; return SKR_VIRTIO_GPU_OK;
}
static SkrVirtioGpuResult no_cap(void *p, uint32_t a, uint32_t b, uint8_t *c, size_t d) {
    (void)p; (void)a; (void)b; (void)c; (void)d; abort();
}
static SkrVirtioGpuResult no_create(void *p, uint32_t a, const char *b, uint32_t c) {
    (void)p; (void)a; (void)b; (void)c; abort();
}
static SkrVirtioGpuResult no_id(void *p, uint32_t a) { (void)p; (void)a; abort(); }
static SkrVirtioGpuResult no_link(void *p, uint32_t a, uint32_t b, int c) {
    (void)p; (void)a; (void)b; (void)c; abort();
}
static SkrVirtioGpuResult no_resource(void *p, const SkrVirtioGpuResourceCreate *a) {
    (void)p; (void)a; abort();
}
static SkrVirtioGpuResult no_attach(void *p, uint32_t a, uint8_t *b, size_t c) {
    (void)p; (void)a; (void)b; (void)c; abort();
}
static SkrVirtioGpuResult no_transfer(void *p, const SkrVirtioGpuTransfer *a, int b) {
    (void)p; (void)a; (void)b; abort();
}
static SkrVirtioGpuResult no_submit(void *p, uint32_t a, const uint32_t *b, size_t c) {
    (void)p; (void)a; (void)b; (void)c; abort();
}
static void zero_command_cleanup(void) {
    Fixture f; init(&f);
    SkrVirtioGpu gpu = {0}; SkrMachine machine = {0}; SkrVirtioMmio transport = {0};
    SkrVirtioGpuBackend backend = {.context=f.state, .num_capsets=1, .capset_info=cap_info,
        .capset=no_cap, .context_create=no_create, .context_destroy=no_id,
        .context_resource=no_link, .resource_create=no_resource, .resource_unref=no_id,
        .attach_backing=no_attach, .detach_backing=no_id, .transfer=no_transfer,
        .submit=no_submit, .finish=no_id, .reset=sink_reset};
    assert(skr_virtio_gpu_init(&gpu, &machine, &transport, backend,
                              skr_virtio_gpu_default_limits(), 1));
    assert(gpu.stats.commands == 0 && f.out.frames == 0);
    skr_virtio_gpu_cleanup(&gpu);
    assert(!gpu.state && gpu.stats.commands == 0 && f.out.frames == 1 && !f.out.failed);
    for (size_t n = 0; n < sizeof f.pixels; n += 4)
        assert(!memcmp(f.pixels + n, (unsigned char[]){0,0,0,255}, 4));
    end(&f, 1);
    require_log(&f, "resource=0 cursor=0 readback=1 kind=clear cause=reset resource_frames=0 cursor_frames=0 clear_frames=1");
    require_log(&f, "native-presenter close frames=1 success=1 resource_frames=0 cursor_frames=0 clear_frames=1");
    report(&f, "zero_guest_commands_cleanup_clear");
}
static void producer(Fixture *f) {
    if (!f->producer) {
        const EGLint attrs[] = {EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
        f->producer = eglCreateContext(f->state->native.display, f->config, EGL_NO_CONTEXT, attrs);
        assert(f->producer != EGL_NO_CONTEXT);
    }
    assert(eglMakeCurrent(f->state->native.display, f->state->native.surface,
                          f->state->native.surface, f->producer));
}
static SkrVirglTexture texture(Fixture *f, uint32_t id, unsigned w, unsigned h) {
    producer(f);
    GLuint name = 0; glGenTextures(1, &name); glBindTexture(GL_TEXTURE_2D, name);
    unsigned char pixels[64*64*4]; memset(pixels, 255, sizeof pixels);
    assert(w <= 64 && h <= 64);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w,h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    assert(name && glGetError() == GL_NO_ERROR);
    return (SkrVirglTexture){.resource_id=id, .texture_id=name, .target=2,
        .format=VIRGL_FORMAT_R8G8B8A8_UNORM, .width=w, .height=h};
}
static void callback_kinds(void) {
    Fixture f; init(&f);
    SkrVirtioGpuCursor pointer = {0};
    assert(sink_cursor(f.state, &pointer, NULL) == SKR_VIRTIO_GPU_OK && !f.out.frames);
    SkrVirglTexture scanout = texture(&f, 7, WIDTH, HEIGHT);
    SkrVirtioGpuRect crop = {0,0,WIDTH,HEIGHT};
    assert(sink_scanout(f.state, 0, &scanout, crop) == SKR_VIRTIO_GPU_OK);
    require_log(&f, "kind=resource cause=scanout resource_frames=1 cursor_frames=0 clear_frames=0");
    producer(&f);
    assert(sink_present(f.state, 0, &scanout, crop, crop) == SKR_VIRTIO_GPU_OK);
    require_log(&f, "kind=resource cause=flush resource_frames=2 cursor_frames=0 clear_frames=0");
    SkrVirglTexture cursor = texture(&f, 9, 64,64);
    pointer.resource_id = 9;
    assert(sink_cursor(f.state, &pointer, &cursor) == SKR_VIRTIO_GPU_OK);
    require_log(&f, "kind=cursor cause=cursor resource_frames=2 cursor_frames=1 clear_frames=0");
    pointer.resource_id = 0;
    assert(sink_cursor(f.state, &pointer, NULL) == SKR_VIRTIO_GPU_OK);
    require_log(&f, "kind=cursor cause=cursor resource_frames=2 cursor_frames=2 clear_frames=0");
    assert(sink_scanout(f.state, 0, NULL, (SkrVirtioGpuRect){0}) == SKR_VIRTIO_GPU_OK);
    require_log(&f, "kind=clear cause=disable resource_frames=2 cursor_frames=2 clear_frames=1");
    assert(sink_cursor(f.state, &pointer, NULL) == SKR_VIRTIO_GPU_OK && f.out.frames == 5);
    assert(sink_scanout(f.state, 0, &scanout, (SkrVirtioGpuRect){0}) == SKR_VIRTIO_GPU_INVALID);
    assert(sink_present(f.state, 0, &scanout, crop, crop) == SKR_VIRTIO_GPU_INVALID);
    assert(f.out.frames == 5 && !f.out.failed);
    sink_reset(f.state);
    assert(f.out.frames == 6 && !f.out.failed);
    require_log(&f, "kind=clear cause=reset resource_frames=2 cursor_frames=2 clear_frames=2");
    end(&f, 1);
    require_log(&f, "native-presenter close frames=6 success=1 resource_frames=2 cursor_frames=2 clear_frames=2");
    report(&f, "resource_cursor_disable_reset_and_invalid_calls");
}
static void failed_publication(int fail_query) {
    Fixture f; init(&f);
    /* A rejected swap or consumer query never publishes a success counter. */
    EGLBoolean (*saved_swap)(EGLDisplay,EGLSurface) = epoxy_eglSwapBuffers;
    if (fail_query) query_failure = 1;
    else epoxy_eglSwapBuffers = swap_failure;
    sink_reset(f.state);
    epoxy_eglSwapBuffers = saved_swap;
    assert(f.out.failed && f.out.frames == 0 && !f.out.producer_frame && !f.out.consumer_frame);
    end(&f, 0);
    require_log(&f, fail_query ? "error stage=consumer_counter" : "error stage=swap");
    require_log(&f, "native-presenter close frames=0 success=0 resource_frames=0 cursor_frames=0 clear_frames=0");
    report(&f, fail_query ? "failed_consumer_query_no_frame" : "failed_swap_no_frame");
}
int main(void) {
    zero_command_cleanup(); callback_kinds(); failed_publication(0); failed_publication(1);
    puts("native presenter counters: PASS (software control, no physical presentation claim)");
    return 0;
}
