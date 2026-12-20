/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Test stand-in for the output wrapper. No vendor headers or library calls. */
#ifndef CPU_ONLY_DEMO_STUB
#define CPU_ONLY_DEMO_STUB
#include <stddef.h>
#define EGL_NO_DISPLAY NULL
#define EGL_NO_SURFACE NULL
#define EGL_NO_CONTEXT NULL
#define EGL_NO_STREAM_KHR NULL
enum { EGL_OPENGL_ES_API=1 };
typedef struct { void *display,*surface,*context,*stream; int width,height; } DummyState;
extern DummyState demoState;
int eglBindAPI(int api);
int NvGlDemoInitialize(int *argc, char **argv, const char *name, int v, int a, int b);
void NvGlDemoShutdown(void);
#endif
