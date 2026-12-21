/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Isolated llvmpipe storage control. No virglrenderer calls here. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "filter.inc"

/* Minimal Linux EGL 1.5 / GLVND ABI. Runtime libraries only. */
typedef unsigned U;
typedef void *P;
typedef void (*Proc)(void);
extern P eglGetPlatformDisplay(U,P,const intptr_t *);
extern U eglInitialize(P,int *,int *), eglTerminate(P), eglBindAPI(U);
extern U eglChooseConfig(P,const int *,P *,int,int *);
extern P eglCreateContext(P,P,P,const int *), eglCreatePbufferSurface(P,P,const int *);
extern P eglCreateImage(P,P,U,P,const intptr_t *);
extern Proc eglGetProcAddress(const char *);
extern U eglMakeCurrent(P,P,P,P), eglDestroyImage(P,P), eglDestroyContext(P,P), eglDestroySurface(P,P);
extern const unsigned char *glGetString(U);
extern U glGetError(void), glCreateShader(U), glCreateProgram(void);
extern void glGenTextures(int,U *), glBindTexture(U,U), glTexParameteri(U,U,int), glFinish(void);
extern void glTexImage2D(U,int,int,int,int,int,U,U,const void *), glGetTexImage(U,int,U,U,P);
extern void glShaderSource(U,int,const char *const *,const int *), glCompileShader(U), glGetShaderiv(U,U,int *);
extern void glAttachShader(U,U), glBindAttribLocation(U,U,const char *), glLinkProgram(U), glGetProgramiv(U,U,int *);
extern void glUseProgram(U), glUniform1i(int,int), glUniform1f(int,float);
extern int glGetUniformLocation(U,const char *);
extern void glEnableVertexAttribArray(U), glVertexAttribPointer(U,int,U,unsigned char,int,const void *);
extern void glViewport(int,int,int,int), glEnable(U), glDisable(U), glBlendEquation(U), glBlendFunc(U,U);
extern void glClearColor(float,float,float,float), glClear(U), glDrawArrays(U,int,int), glReadPixels(int,int,int,int,U,U,P);

enum { END=0x3038, TEX=0x0de1, BGRA=0x80e1, RGBA=0x1908, BYTE=0x1401, BLEND=0x0be2,
       RGBA8=0x8058, NEAREST=0x2600, LINEAR=0x2601, CLAMP=0x812f, ONE=1, ONE_MINUS_SRC_ALPHA=0x303, ADD=0x8006 };

static void attach(U program, U type, const char *src) {
    U shader=glCreateShader(type);
    int ok=0;
    glShaderSource(shader,1,&src,NULL);
    glCompileShader(shader);
    glGetShaderiv(shader,0x8b81,&ok);
    assert(ok);
    glAttachShader(program,shader);
}

void check_storage(const uint8_t *bgra, unsigned fmt, int forced) {
    P d=eglGetPlatformDisplay(0x31dd,NULL,NULL); /* surfaceless */
    int major,minor,n;
    assert(d && eglInitialize(d,&major,&minor) && major==1 && minor>=5 && eglBindAPI(0x30a2));
    P config;
    int attrs[]={0x3033,1,0x3040,12,0x3024,8,0x3023,8,0x3022,8,0x3021,8,END};
    assert(eglChooseConfig(d,attrs,&config,1,&n) && n==1);
    P surface=eglCreatePbufferSurface(d,config,(int[]){0x3057,64,0x3056,64,END});
    P gl=eglCreateContext(d,config,NULL,NULL);
    assert(surface && gl && eglMakeCurrent(d,surface,surface,gl));
    assert(strstr((const char *)glGetString(0x1f01),"llvmpipe"));
    uint8_t rows[16384],pixels[16384];
    for (int y=0;y<64;y++) memcpy(rows+y*256,bgra+(63-y)*256,256);
    U src=0,dst=0;
    glGenTextures(1,&src);
    glBindTexture(TEX,src);
    glTexImage2D(TEX,0,RGBA8,64,64,0,BGRA,BYTE,rows);
    glGetTexImage(TEX,0,BGRA,BYTE,pixels);
    glFinish();
    assert(src && !glGetError() && !memcmp(rows,pixels,sizeof rows));
    P image=eglCreateImage(d,gl,0x30b1,(P)(uintptr_t)src,(intptr_t[]){0x30bc,0,0x30d2,1,END});
    assert(image && eglMakeCurrent(d,NULL,NULL,NULL) && eglBindAPI(0x30a0));
    P es=eglCreateContext(d,config,NULL,(int[]){0x3098,2,END});
    assert(es && eglMakeCurrent(d,surface,surface,es));
    assert(strstr((const char *)glGetString(0x1f01),"llvmpipe"));
    assert(strstr((const char *)glGetString(0x1f02),"OpenGL ES"));
    assert(strstr((const char *)glGetString(0x1f03),"GL_OES_EGL_image "));
    glGenTextures(1,&dst);
    glBindTexture(TEX,dst);
    void (*target)(U,P)=(void (*)(U,P))eglGetProcAddress("glEGLImageTargetTexture2DOES");
    assert(target && dst);
    target(TEX,image);
    glTexParameteri(TEX,0x2801,NEAREST); glTexParameteri(TEX,0x2800,NEAREST);
    glTexParameteri(TEX,0x2802,CLAMP); glTexParameteri(TEX,0x2803,CLAMP);
    assert(!glGetError());

    #include "shader.inc"
    U p=glCreateProgram();
    attach(p,0x8b31,vs); attach(p,0x8b30,fs);
    glBindAttribLocation(p,0,"p"); glBindAttribLocation(p,1,"t");
    glLinkProgram(p);
    int linked=0;
    glGetProgramiv(p,0x8b82,&linked);
    assert(linked);
    glUseProgram(p);
    int s=glGetUniformLocation(p,"s"),opaque=glGetUniformLocation(p,"opaque");
    assert(s>=0 && opaque>=0);
    glUniform1i(s,0);
    const float pos[]={-1,-1,1,-1,-1,1,1,1},uv[]={0,0,1,0,0,1,1,1};
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glVertexAttribPointer(0,2,0x1406,0,0,pos);
    glVertexAttribPointer(1,2,0x1406,0,0,uv);
    glViewport(0,0,64,64);
    glDisable(0x0bd0); /* dither */
    glBlendEquation(ADD); glBlendFunc(ONE,ONE_MINUS_SRC_ALPHA);
    int changed[5]={0};
    /* Pass 0 and 1 are raw sampling probes. Passes 2..4 use G10's decision. */
    assert(p1_hoag_linear(0,0,64,64,64,64) && !p1_hoag_linear(0,0,63,64,64,64));
    for (int pass=0;pass<5;pass++) {
        int blend=pass>=3, bg[3]={pass==4?0:255,pass==4?0:255,255};
        if (pass==1) {
            glTexParameteri(TEX,0x2801,LINEAR); glTexParameteri(TEX,0x2800,LINEAR);
        }
        if (blend) glEnable(BLEND); else glDisable(BLEND);
        glClearColor(bg[0]/255.f,bg[1]/255.f,1,1); glClear(0x4000);
        glUniform1f(opaque,pass>=2?forced:0);
        glDrawArrays(5,0,4);
        glReadPixels(0,0,64,64,RGBA,BYTE,pixels);
        assert(!glGetError());
        for (int i=0;i<4096;i++) {
            const uint8_t *b=bgra+4*((63-i/64)*64+i%64);
            int a=pass>=2 && forced ? 255 : b[3], diff=0;
            assert(pixels[4*i+3]==(blend?255:a));
            for (int c=0;c<3;c++) {
                int got=pixels[4*i+c];
                assert(got==b[2-c]+(blend ? bg[c]*(255-a)/255 : 0));
                if (blend && got!=b[2-c]+bg[c]*(255-b[3])/255) diff=1;
            }
            changed[pass]+=blend?diff:(pixels[4*i+3]!=b[3]);
        }
        assert(changed[pass]==(pass>=2 && fmt==2 ? 2048 : 0));
    }
    assert(eglMakeCurrent(d,NULL,NULL,NULL) && eglDestroyImage(d,image));
    assert(eglDestroyContext(d,es) && eglDestroyContext(d,gl));
    assert(eglDestroySurface(d,surface) && eglTerminate(d));
    printf("PASS llvmpipe-RGBA8 id=%u pixels=4096 raw-nearest=%d raw-linear=%d forced-alpha-changes=%d "
           "vs-premul-white=%d vs-premul-blue=%d\n",fmt,changed[0],changed[1],changed[2],changed[3],changed[4]);
}
