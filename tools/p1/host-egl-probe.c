/* SPDX-License-Identifier: MIT
 * Native host qualification only: EGLDevice, GLES2 pbuffer, shader/readback.
 * No window system, modeset, VT switch, guest GPU or presentation is tested.
 * API declarations come from the Khronos headers supplied by libglvnd.
 */
#define _GNU_SOURCE
#define EGL_NO_PLATFORM_SPECIFIC_TYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <dlfcn.h>
#include <errno.h>
#include <inttypes.h>
#include <link.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/utsname.h>
#include <time.h>
#include <unistd.h>

#define WIDTH 64
#define HEIGHT 64
#define MAX_DEVICES 64
#define EGL_FUNCTIONS(X) \
    X(PFNEGLGETERRORPROC, eglGetError) \
    X(PFNEGLGETPROCADDRESSPROC, eglGetProcAddress) \
    X(PFNEGLQUERYSTRINGPROC, eglQueryString) \
    X(PFNEGLINITIALIZEPROC, eglInitialize) \
    X(PFNEGLTERMINATEPROC, eglTerminate) \
    X(PFNEGLBINDAPIPROC, eglBindAPI) \
    X(PFNEGLCHOOSECONFIGPROC, eglChooseConfig) \
    X(PFNEGLGETCONFIGATTRIBPROC, eglGetConfigAttrib) \
    X(PFNEGLCREATECONTEXTPROC, eglCreateContext) \
    X(PFNEGLDESTROYCONTEXTPROC, eglDestroyContext) \
    X(PFNEGLCREATEPBUFFERSURFACEPROC, eglCreatePbufferSurface) \
    X(PFNEGLDESTROYSURFACEPROC, eglDestroySurface) \
    X(PFNEGLMAKECURRENTPROC, eglMakeCurrent)
#define GL_FUNCTIONS(X) \
    X(PFNGLGETSTRINGPROC, glGetString) \
    X(PFNGLGETERRORPROC, glGetError) \
    X(PFNGLVIEWPORTPROC, glViewport) \
    X(PFNGLDISABLEPROC, glDisable) \
    X(PFNGLCLEARCOLORPROC, glClearColor) \
    X(PFNGLCLEARPROC, glClear) \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei) \
    X(PFNGLREADPIXELSPROC, glReadPixels) \
    X(PFNGLFINISHPROC, glFinish) \
    X(PFNGLCREATESHADERPROC, glCreateShader) \
    X(PFNGLSHADERSOURCEPROC, glShaderSource) \
    X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
    X(PFNGLDELETESHADERPROC, glDeleteShader) \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) \
    X(PFNGLBINDATTRIBLOCATIONPROC, glBindAttribLocation) \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
    X(PFNGLUSEPROGRAMPROC, glUseProgram) \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram) \
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
    X(PFNGLUNIFORM4FPROC, glUniform4f) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) \
    X(PFNGLBINDBUFFERPROC, glBindBuffer) \
    X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
    X(PFNGLDISABLEVERTEXATTRIBARRAYPROC, glDisableVertexAttribArray) \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays)
#define DECLARE(type, name) static type p_##name;
EGL_FUNCTIONS(DECLARE)
GL_FUNCTIONS(DECLARE)
#undef DECLARE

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

static void string_event(const char *event, const char *value)
{
    fputs("{\"event\":", stdout); json_string(event);
    fputs(",\"value\":", stdout); json_string(value); puts("}");
}

static int fail(const char *step, const char *message)
{
    fputs("{\"event\":\"error\",\"step\":", stdout); json_string(step);
    fputs(",\"message\":", stdout); json_string(message); puts("}");
    return 0;
}

static int egl_ok(EGLBoolean ok, const char *step)
{
    if (ok) return 1;
    printf("{\"event\":\"egl_error\",\"code\":%d,\"step\":", p_eglGetError());
    json_string(step); puts("}"); return 0;
}

static int gl_ok(const char *step)
{
    GLenum e = p_glGetError();
    if (e == GL_NO_ERROR) return 1;
    printf("{\"event\":\"gl_error\",\"code\":%u,\"step\":", e);
    json_string(step); puts("}"); return 0;
}

static int extension(const char *list, const char *name)
{
    if (!list) return 0;
    size_t n = strlen(name);
    for (const char *p = list; (p = strstr(p, name)); p += n)
        if ((p == list || p[-1] == ' ') && (p[n] == '\0' || p[n] == ' ')) return 1;
    return 0;
}

static int software_renderer(const char *text)
{
    static const char *const names[] = {
        "llvmpipe", "softpipe", "lavapipe", "swrast", "swiftshader",
        "software rasterizer", "software renderer"
    };
    for (size_t i = 0; text && i < sizeof(names) / sizeof(names[0]); ++i)
        if (strcasestr(text, names[i])) return 1;
    return 0;
}

static int load_symbol(void *library, const char *name, void *target, size_t size)
{
    void *symbol = dlsym(library, name);
    if (!symbol || size != sizeof(symbol)) return fail(name, dlerror());
    memcpy(target, &symbol, size); /* POSIX dlsym function-pointer representation. */
    return 1;
}

static uint64_t monotonic_ns(void)
{
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) return 0;
    return (uint64_t)t.tv_sec * UINT64_C(1000000000) + (uint64_t)t.tv_nsec;
}

static uint64_t framebuffer_hash(const unsigned char *pixels, size_t size)
{
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < size; ++i) { h ^= pixels[i]; h *= UINT64_C(1099511628211); }
    return h;
}

static void print_pixel(const unsigned char *p)
{
    printf("[%u,%u,%u,%u]", p[0], p[1], p[2], p[3]);
}

static int pixel_is(const unsigned char *p, const unsigned char expected[4])
{
    for (unsigned c = 0; c < 4; ++c)
        if (abs((int)p[c] - (int)expected[c]) > 1) return 0;
    return 1;
}

static GLuint shader(GLenum kind, const char *source)
{
    GLuint object = p_glCreateShader(kind);
    if (!object) { fail("glCreateShader", "zero shader"); return 0; }
    p_glShaderSource(object, 1, &source, NULL);
    p_glCompileShader(object);
    GLint good = 0, length = 0;
    p_glGetShaderiv(object, GL_COMPILE_STATUS, &good);
    p_glGetShaderiv(object, GL_INFO_LOG_LENGTH, &length);
    if (length > 1) {
        char log[4096] = {0}; GLsizei used = 0;
        p_glGetShaderInfoLog(object, sizeof(log), &used, log);
        log[sizeof(log) - 1] = '\0';
        string_event(kind == GL_VERTEX_SHADER ? "vertex_shader_log" : "fragment_shader_log", log);
    }
    if (!good || !gl_ok("shader_compile")) {
        fail("shader_compile", "compilation failed"); p_glDeleteShader(object); return 0;
    }
    return object;
}

static int render_frames(unsigned frames)
{
    static const char vertex[] =
        "attribute vec2 position;\nvoid main(){gl_Position=vec4(position,0.0,1.0);}\n";
    static const char fragment[] =
        "precision mediump float;\nuniform vec4 color;\nvoid main(){gl_FragColor=color;}\n";
    static const GLfloat vertices[] = { -0.75f,-0.75f, 0.75f,-0.75f, 0.0f,0.75f };
    unsigned char pixels[WIDTH * HEIGHT * 4];
    GLuint vs = shader(GL_VERTEX_SHADER, vertex), fs = 0, program = 0, buffer = 0;
    int passed = 0;
    if (!vs || !(fs = shader(GL_FRAGMENT_SHADER, fragment))) goto done;
    program = p_glCreateProgram();
    if (!program) { fail("glCreateProgram", "zero program"); goto done; }
    p_glAttachShader(program, vs); p_glAttachShader(program, fs);
    p_glBindAttribLocation(program, 0, "position"); p_glLinkProgram(program);
    GLint linked = 0;
    p_glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[4096] = {0}; GLsizei used = 0;
        p_glGetProgramInfoLog(program, sizeof(log), &used, log);
        log[sizeof(log) - 1] = '\0'; string_event("program_log", log);
        fail("glLinkProgram", "link failed"); goto done;
    }
    p_glUseProgram(program);
    GLint uniform = p_glGetUniformLocation(program, "color");
    if (uniform < 0) { fail("glGetUniformLocation", "color uniform missing"); goto done; }
    p_glViewport(0, 0, WIDTH, HEIGHT);
    p_glDisable(GL_BLEND); p_glDisable(GL_DITHER); p_glDisable(GL_SCISSOR_TEST);
    p_glDisable(GL_DEPTH_TEST); p_glDisable(GL_STENCIL_TEST); p_glDisable(GL_CULL_FACE);
    p_glPixelStorei(GL_PACK_ALIGNMENT, 1);
    p_glGenBuffers(1, &buffer);
    p_glBindBuffer(GL_ARRAY_BUFFER, buffer);
    p_glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    p_glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, NULL);
    p_glEnableVertexAttribArray(0);
    if (!gl_ok("render_setup")) goto done;

    for (unsigned frame = 0; frame < frames; ++frame) {
        const unsigned char background[4] = { 0, 0, 255, 255 };
        const unsigned char foreground[4] = {
            (frame & 1) ? 0 : 255, (frame & 1) ? 255 : 0, 0, 255
        };
        uint64_t start = monotonic_ns();
        p_glClearColor(0, 0, 1, 1); p_glClear(GL_COLOR_BUFFER_BIT);
        memset(pixels, 0xa5, sizeof(pixels));
        p_glReadPixels(0, 0, WIDTH, HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        if (!gl_ok("clear_readback")) goto done;
        unsigned clear_bad = 0;
        for (size_t i = 0; i < sizeof(pixels); i += 4)
            clear_bad += !pixel_is(pixels + i, background);
        if (clear_bad) {
            printf("{\"event\":\"clear_mismatch\",\"frame\":%u,\"pixels\":%u}\n", frame, clear_bad);
            goto done;
        }
        p_glUniform4f(uniform, foreground[0] / 255.0f, foreground[1] / 255.0f, 0, 1);
        p_glDrawArrays(GL_TRIANGLES, 0, 3); p_glFinish();
        memset(pixels, 0xa5, sizeof(pixels));
        p_glReadPixels(0, 0, WIDTH, HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        if (!gl_ok("triangle_readback")) goto done;
        unsigned fg_count = 0, bg_count = 0, unknown = 0, patch_bad = 0;
        for (size_t i = 0; i < sizeof(pixels); i += 4) {
            if (pixel_is(pixels + i, foreground)) ++fg_count;
            else if (pixel_is(pixels + i, background)) ++bg_count;
            else ++unknown;
        }
        /* Interior/exterior patches avoid implementation-dependent edge rules. */
        for (unsigned y = 20; y < 28; ++y)
            for (unsigned x = 28; x < 36; ++x)
                patch_bad += !pixel_is(pixels + (y * WIDTH + x) * 4, foreground);
        for (unsigned y = 54; y < 62; ++y)
            for (unsigned x = 2; x < 10; ++x)
                patch_bad += !pixel_is(pixels + (y * WIDTH + x) * 4, background);
        int good = unknown == 0 && patch_bad == 0 && fg_count >= 1000 && fg_count <= 1300;
        printf("{\"event\":\"frame\",\"frame\":%u,\"clear_pixels_verified\":%u,"
               "\"triangle_pixels\":%u,\"background_pixels\":%u,\"unknown_pixels\":%u,"
               "\"patch_mismatches\":%u,\"center_rgba\":", frame, WIDTH * HEIGHT,
               fg_count, bg_count, unknown, patch_bad);
        print_pixel(pixels + (24 * WIDTH + 32) * 4);
        fputs(",\"corner_rgba\":", stdout); print_pixel(pixels + (60 * WIDTH + 4) * 4);
        fputs(",\"expected_triangle_rgba\":", stdout); print_pixel(foreground);
        printf(",\"framebuffer_fnv1a64\":\"%016" PRIx64 "\",\"elapsed_ns\":%" PRIu64
               ",\"pass\":%s}\n", framebuffer_hash(pixels, sizeof(pixels)),
               monotonic_ns() - start, good ? "true" : "false");
        if (!good) { fail("triangle_pixels", "readback does not match shader draw"); goto done; }
    }
    passed = 1;
done:
    if (program) { p_glDisableVertexAttribArray(0); p_glUseProgram(0); p_glDeleteProgram(program); }
    if (buffer) { p_glBindBuffer(GL_ARRAY_BUFFER, 0); p_glDeleteBuffers(1, &buffer); }
    if (fs) p_glDeleteShader(fs);
    if (vs) p_glDeleteShader(vs);
    return passed;
}

static int object_event(struct dl_phdr_info *info, size_t size, void *unused)
{
    (void)size; (void)unused;
    if (info->dlpi_name && *info->dlpi_name) string_event("loaded_object", info->dlpi_name);
    return 0;
}

static int probe(unsigned selected, unsigned frames, const char *expected_vendor)
{
    void *egl = dlopen("libEGL.so.1", RTLD_NOW | RTLD_LOCAL), *gles = NULL;
    int passed = 0, initialized = 0, current = 0;
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    if (!egl) return fail("dlopen_libEGL", dlerror());
#define LOAD_EGL(type, name) if (!load_symbol(egl, #name, &p_##name, sizeof(p_##name))) goto done;
    EGL_FUNCTIONS(LOAD_EGL)
#undef LOAD_EGL
    const char *client_ext = p_eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    string_event("egl_client_extensions", client_ext);
    if ((!extension(client_ext, "EGL_EXT_device_enumeration") && !extension(client_ext, "EGL_EXT_device_base")) ||
        !extension(client_ext, "EGL_EXT_platform_device")) {
        fail("EGLDevice", "required device/platform extensions absent"); goto done;
    }
    PFNEGLQUERYDEVICESEXTPROC query_devices = (PFNEGLQUERYDEVICESEXTPROC)p_eglGetProcAddress("eglQueryDevicesEXT");
    PFNEGLQUERYDEVICESTRINGEXTPROC device_string = (PFNEGLQUERYDEVICESTRINGEXTPROC)p_eglGetProcAddress("eglQueryDeviceStringEXT");
    PFNEGLGETPLATFORMDISPLAYEXTPROC platform_display = (PFNEGLGETPLATFORMDISPLAYEXTPROC)p_eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (!query_devices || !device_string || !platform_display) {
        fail("eglGetProcAddress", "EGLDevice entry points absent"); goto done;
    }
    EGLDeviceEXT devices[MAX_DEVICES]; EGLint count = 0;
    if (!egl_ok(query_devices(MAX_DEVICES, devices, &count), "eglQueryDevicesEXT")) goto done;
    printf("{\"event\":\"device_count\",\"count\":%d,\"selected\":%u}\n", count, selected);
    if (count < 1 || count > MAX_DEVICES || selected >= (unsigned)count) {
        fail("device_selection", "requested device unavailable"); goto done;
    }
    int selected_software = 0;
    for (EGLint i = 0; i < count; ++i) {
        const char *ext = device_string(devices[i], EGL_EXTENSIONS);
        printf("{\"event\":\"device\",\"index\":%d,\"extensions\":", i); json_string(ext);
        if (extension(ext, "EGL_EXT_device_drm")) {
            fputs(",\"drm_device\":", stdout); json_string(device_string(devices[i], EGL_DRM_DEVICE_FILE_EXT));
        }
        puts("}");
        if ((unsigned)i == selected) selected_software = extension(ext, "EGL_MESA_device_software");
    }
    display = platform_display(EGL_PLATFORM_DEVICE_EXT, devices[selected], NULL);
    if (display == EGL_NO_DISPLAY) { egl_ok(EGL_FALSE, "eglGetPlatformDisplayEXT"); goto done; }
    EGLint major = 0, minor = 0;
    if (!egl_ok(p_eglInitialize(display, &major, &minor), "eglInitialize")) goto done;
    initialized = 1;
    printf("{\"event\":\"egl_initialized\",\"major\":%d,\"minor\":%d}\n", major, minor);
    string_event("egl_vendor", p_eglQueryString(display, EGL_VENDOR));
    string_event("egl_version", p_eglQueryString(display, EGL_VERSION));
    string_event("egl_client_apis", p_eglQueryString(display, EGL_CLIENT_APIS));
    string_event("egl_display_extensions", p_eglQueryString(display, EGL_EXTENSIONS));
    const EGLint config_attributes[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 0, EGL_STENCIL_SIZE, 0, EGL_SAMPLE_BUFFERS, 0, EGL_SAMPLES, 0, EGL_NONE
    };
    const EGLint context_attributes[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    const EGLint surface_attributes[] = { EGL_WIDTH, WIDTH, EGL_HEIGHT, HEIGHT, EGL_NONE };
    EGLConfig config; EGLint configs = 0;
    puts("{\"event\":\"context_request\",\"api\":\"OpenGL_ES\",\"client_version\":2,"
         "\"surface\":\"pbuffer\",\"width\":64,\"height\":64,\"rgba_min_bits\":[8,8,8,8],\"samples\":0}");
    if (!egl_ok(p_eglBindAPI(EGL_OPENGL_ES_API), "eglBindAPI") ||
        !egl_ok(p_eglChooseConfig(display, config_attributes, &config, 1, &configs), "eglChooseConfig")) goto done;
    if (configs < 1) { fail("eglChooseConfig", "no RGBA8 GLES2 pbuffer config"); goto done; }
    const EGLint attrs[] = { EGL_CONFIG_ID, EGL_RED_SIZE, EGL_GREEN_SIZE, EGL_BLUE_SIZE,
        EGL_ALPHA_SIZE, EGL_DEPTH_SIZE, EGL_STENCIL_SIZE, EGL_SAMPLES, EGL_SURFACE_TYPE, EGL_RENDERABLE_TYPE };
    const char *names[] = { "id", "red", "green", "blue", "alpha", "depth", "stencil", "samples", "surface_type", "renderable_type" };
    fputs("{\"event\":\"config\"", stdout);
    for (size_t i = 0; i < sizeof(attrs) / sizeof(attrs[0]); ++i) {
        EGLint value = -1; p_eglGetConfigAttrib(display, config, attrs[i], &value);
        printf(",\"%s\":%d", names[i], value);
    }
    puts("}");
    context = p_eglCreateContext(display, config, EGL_NO_CONTEXT, context_attributes);
    if (context == EGL_NO_CONTEXT) { egl_ok(EGL_FALSE, "eglCreateContext"); goto done; }
    surface = p_eglCreatePbufferSurface(display, config, surface_attributes);
    if (surface == EGL_NO_SURFACE) { egl_ok(EGL_FALSE, "eglCreatePbufferSurface"); goto done; }
    if (!egl_ok(p_eglMakeCurrent(display, surface, surface, context), "eglMakeCurrent")) goto done;
    current = 1;
    gles = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!gles) { fail("dlopen_libGLESv2", dlerror()); goto done; }
#define LOAD_GL(type, name) if (!load_symbol(gles, #name, &p_##name, sizeof(p_##name))) goto done;
    GL_FUNCTIONS(LOAD_GL)
#undef LOAD_GL
    const char *vendor = (const char *)p_glGetString(GL_VENDOR);
    const char *renderer = (const char *)p_glGetString(GL_RENDERER);
    string_event("gl_vendor", vendor); string_event("gl_renderer", renderer);
    string_event("gl_version", (const char *)p_glGetString(GL_VERSION));
    string_event("gl_shading_language_version", (const char *)p_glGetString(GL_SHADING_LANGUAGE_VERSION));
    if (!vendor || !renderer || !gl_ok("renderer_identity")) goto done;
    if (selected_software || software_renderer(vendor) || software_renderer(renderer)) {
        fail("renderer_identity", "software renderer rejected"); goto done;
    }
    if (!strcasestr(vendor, expected_vendor)) {
        fail("renderer_identity", "GL vendor does not match required vendor"); goto done;
    }
    passed = render_frames(frames);
done:
    dl_iterate_phdr(object_event, NULL);
    if (current && !egl_ok(p_eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT), "release_context")) passed = 0;
    if (surface != EGL_NO_SURFACE && !egl_ok(p_eglDestroySurface(display, surface), "eglDestroySurface")) passed = 0;
    if (context != EGL_NO_CONTEXT && !egl_ok(p_eglDestroyContext(display, context), "eglDestroyContext")) passed = 0;
    if (initialized && !egl_ok(p_eglTerminate(display), "eglTerminate")) passed = 0;
    if (gles) dlclose(gles);
    dlclose(egl);
    return passed;
}

static void timeout_handler(int signal_number)
{
    (void)signal_number;
    static const char message[] = "{\"event\":\"result\",\"pass\":false,\"reason\":\"timeout\"}\n";
    ssize_t written = write(STDOUT_FILENO, message, sizeof(message) - 1);
    (void)written;
    _exit(124);
}

static unsigned number(const char *arg, unsigned maximum)
{
    char *end = NULL; errno = 0; unsigned long n = strtoul(arg, &end, 10);
    if (errno || !*arg || *end || n > maximum) { fprintf(stderr, "invalid integer: %s\n", arg); exit(2); }
    return (unsigned)n;
}

int main(int argc, char **argv)
{
    unsigned device = 0, frames = 4, seconds = 30;
    const char *vendor = "NVIDIA";
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--help")) {
            puts("host-egl-probe [--device N] [--frames 1..120] [--timeout 1..120] [--expect-vendor TEXT]");
            return 0;
        }
        if (i + 1 == argc) { fprintf(stderr, "missing option value\n"); return 2; }
        const char *option = argv[i], *value = argv[++i];
        if (!strcmp(option, "--device")) device = number(value, MAX_DEVICES - 1);
        else if (!strcmp(option, "--frames")) frames = number(value, 120);
        else if (!strcmp(option, "--timeout")) seconds = number(value, 120);
        else if (!strcmp(option, "--expect-vendor")) vendor = value;
        else { fprintf(stderr, "unknown option: %s\n", option); return 2; }
    }
    if (!frames || !seconds || !*vendor) { fprintf(stderr, "zero/empty option rejected\n"); return 2; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    struct sigaction action; memset(&action, 0, sizeof(action));
    action.sa_handler = timeout_handler; sigemptyset(&action.sa_mask);
    if (sigaction(SIGALRM, &action, NULL)) { perror("sigaction"); return 2; }
    alarm(seconds);
    struct utsname identity;
    if (!uname(&identity)) {
        fputs("{\"event\":\"host\",\"sysname\":", stdout); json_string(identity.sysname);
        fputs(",\"release\":", stdout); json_string(identity.release);
        fputs(",\"machine\":", stdout); json_string(identity.machine); puts("}");
    }
    printf("{\"event\":\"probe\",\"schema\":1,\"device\":%u,\"frames\":%u,\"timeout_seconds\":%u,\"expected_vendor\":", device, frames, seconds);
    json_string(vendor); puts("}");
    string_event("egl_vendor_library_filenames", getenv("__EGL_VENDOR_LIBRARY_FILENAMES"));
    int passed = probe(device, frames, vendor);
    alarm(0);
    printf("{\"event\":\"result\",\"pass\":%s,\"scope\":\"native_host_offscreen_GLES2\","
           "\"guest_gpu_tested\":false,\"presentation_tested\":false}\n", passed ? "true" : "false");
    return passed ? 0 : 1;
}
