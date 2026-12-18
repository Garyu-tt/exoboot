/* SPDX-License-Identifier: MIT
 * Host-only EGLImage presentation using unchanged NVIDIA nvgldemo for native
 * display, DRM/EGLOutput and EGLStream ownership. No guest or physical driver.
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include "native-egloutput.h"
#include "nvgldemo.h"
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static P1NativeOutput *owner;
static GLuint program;
static unsigned char *readback_pixels;
static size_t readback_bytes;
static PFNGLEGLIMAGETARGETTEXTURE2DOESPROC image_target;
static PFNEGLQUERYSTREAMU64KHRPROC query_counter;

static int output_error(const char *stage) {
    fprintf(stderr, "native-egloutput stage=%s egl=0x%x gl=0x%x errno=%d\n",
            stage, eglGetError(), glGetError(), errno);
    return 0;
}
static GLuint shader(GLenum type, const char *text) {
    GLuint s = glCreateShader(type);
    if (!s) return 0;
    glShaderSource(s, 1, &text, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048] = {0};
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "native-egloutput shader: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}
int p1_native_output_open(P1NativeOutput *out) {
    if (!out || owner || out->ready) { errno = EINVAL; return 0; }
    *out = (P1NativeOutput){0};
    owner = out;
    char name[] = "p1-native-egloutput";
    char *args[] = {name, NULL};
    int count = 1;
    if (!eglBindAPI(EGL_OPENGL_ES_API) ||
        !NvGlDemoInitialize(&count, args, name, 2, 0, 0)) {
        output_error("nvgldemo_initialize");
        goto failed;
    }
    if (demoState.display == EGL_NO_DISPLAY ||
        demoState.surface == EGL_NO_SURFACE ||
        demoState.context == EGL_NO_CONTEXT ||
        demoState.stream == EGL_NO_STREAM_KHR ||
        demoState.width < 1 || demoState.height < 1 ||
        demoState.width > 4096 || demoState.height > 4096) {
        errno = EOVERFLOW;
        output_error("native_output_geometry");
        goto failed;
    }
    out->display = demoState.display;
    out->width = (unsigned)demoState.width;
    out->height = (unsigned)demoState.height;
    out->ready = 1;
    readback_bytes = (size_t)out->width * out->height * 4;
    readback_pixels = malloc(readback_bytes);
    image_target = (PFNGLEGLIMAGETARGETTEXTURE2DOESPROC)
        eglGetProcAddress("glEGLImageTargetTexture2DOES");
    query_counter = (PFNEGLQUERYSTREAMU64KHRPROC)
        eglGetProcAddress("eglQueryStreamu64KHR");
    if (!readback_pixels || !image_target || !query_counter) {
        output_error("native_output_functions");
        goto failed;
    }
    const char *vs =
        "attribute vec2 p; varying highp vec2 uv;"
        "void main(){gl_Position=vec4(p,0.0,1.0);uv=p*0.5+0.5;}";
    const char *fs =
        "precision highp float; varying highp vec2 uv; uniform sampler2D s;"
        "void main(){gl_FragColor=texture2D(s,uv);}";
    GLuint vertex = shader(GL_VERTEX_SHADER, vs);
    GLuint fragment = shader(GL_FRAGMENT_SHADER, fs);
    if (!vertex || !fragment) {
        if (vertex) glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        goto failed;
    }
    program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glBindAttribLocation(program, 0, "p");
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked || glGetError() != GL_NO_ERROR) {
        output_error("native_output_program");
        goto failed;
    }
    return 1;
failed:
    (void)p1_native_output_close(out);
    return 0;
}
int p1_native_output_present(P1NativeOutput *out, uintptr_t image,
                            const unsigned char *expected,
                            unsigned source_width, unsigned source_height,
                            P1NativeOutputFrame *result) {
    if (!result) { errno = EINVAL; return 0; }
    *result = (P1NativeOutputFrame){0};
    if (!out || owner != out || !out->ready || !image || !expected ||
        !source_width || !source_height ||
        source_width > out->width || source_height > out->height) {
        errno = EINVAL; return 0;
    }
    if (!eglBindAPI(EGL_OPENGL_ES_API) ||
        !eglMakeCurrent(demoState.display, demoState.surface,
                        demoState.surface, demoState.context))
        return output_error("present_current");
    unsigned scale_x = out->width / source_width;
    unsigned scale_y = out->height / source_height;
    unsigned scale = scale_x < scale_y ? scale_x : scale_y;
    unsigned width = source_width * scale, height = source_height * scale;
    unsigned x0 = (out->width - width) / 2, y0 = (out->height - height) / 2;
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    image_target(GL_TEXTURE_2D, (GLeglImageOES)image);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_BLEND); glDisable(GL_DITHER); glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST); glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glViewport(0, 0, (GLsizei)out->width, (GLsizei)out->height);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
    glViewport((GLint)x0, (GLint)y0, (GLsizei)width, (GLsizei)height);
    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "s"), 0);
    const GLfloat quad[] = {-1,-1, 1,-1, -1,1, 1,1};
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glEnableVertexAttribArray(0);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    memset(readback_pixels, 0xa5, readback_bytes);
    glReadPixels(0, 0, (GLsizei)out->width, (GLsizei)out->height,
                 GL_RGBA, GL_UNSIGNED_BYTE, readback_pixels);
    glDeleteTextures(1, &texture);
    result->pixels = readback_pixels;
    result->bytes = readback_bytes;
    if (glGetError() != GL_NO_ERROR) return output_error("image_blit_readback");
    const unsigned char black[] = {0,0,0,255};
    for (unsigned y = 0; y < out->height; ++y) {
        for (unsigned x = 0; x < out->width; ++x) {
            const unsigned char *want = black;
            if (x >= x0 && x < x0 + width && y >= y0 && y < y0 + height)
                want = expected + (((y-y0)/scale)*source_width + (x-x0)/scale)*4;
            const unsigned char *got = readback_pixels + ((size_t)y*out->width+x)*4;
            int mismatch = 0;
            for (unsigned c = 0; c < 4; ++c)
                if (abs((int)got[c]-(int)want[c]) > 1) mismatch = 1;
            result->mismatched_pixels += (unsigned)mismatch;
        }
    }
    if (result->mismatched_pixels) return output_error("output_pixel_mismatch");
    if (!eglSwapBuffers(demoState.display, demoState.surface))
        return output_error("native_swap");
    result->swapped = 1;
    EGLuint64KHR produced = 0, consumed = 0;
    if (!query_counter(demoState.display, demoState.stream, EGL_PRODUCER_FRAME_KHR, &produced))
        return output_error("producer_counter");
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        if (!query_counter(demoState.display, demoState.stream, EGL_CONSUMER_FRAME_KHR, &consumed))
            return output_error("consumer_counter");
        if (produced && consumed >= produced) break;
        const struct timespec delay = {.tv_sec=0, .tv_nsec=5000000};
        nanosleep(&delay, NULL);
    }
    result->producer_frame = (uint64_t)produced;
    result->consumer_frame = (uint64_t)consumed;
    result->counters_valid = produced > 0 && consumed >= produced;
    return result->counters_valid;
}
int p1_native_output_close(P1NativeOutput *out) {
    if (!out || (owner && owner != out)) { errno = EINVAL; return 0; }
    if (!owner) return 1;
    int ok = 1;
    if (out->ready) {
        if (!eglBindAPI(EGL_OPENGL_ES_API) ||
            !eglMakeCurrent(demoState.display, demoState.surface,
                            demoState.surface, demoState.context)) ok = 0;
        if (ok && program) {
            glDeleteProgram(program);
            if (glGetError() != GL_NO_ERROR) ok = 0;
        }
    }
    program = 0;
    free(readback_pixels); readback_pixels = NULL; readback_bytes = 0;
    NvGlDemoShutdown();
    *out = (P1NativeOutput){0};
    owner = NULL;
    image_target = NULL; query_counter = NULL;
    return ok;
}

