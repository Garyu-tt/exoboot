/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Qualification of the real native sink and upstream renderer. Resource
 * contents come only from GPU FBO clears. CPU pixels are an explicit readback
 * oracle; they are never uploaded. This is not a guest-driver or optical test.
 */
#define _POSIX_C_SOURCE 200809L
#include "native-virgl-presenter.h"
#include "egl_device.h"
#include <epoxy/gl.h>
#include <virgl_hw.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { SIZE = 64, WATCHDOG_SECONDS = 45 };
typedef struct Paint {
    int x, y, w, h;
    unsigned char rgba[4];
} Paint;
static const Paint image_paint[] = {
    {0,0,64,64,{17,33,65,255}}, {0,0,23,64,{200,30,10,255}},
    {23,31,41,33,{10,180,40,255}}, {23,0,41,31,{20,40,210,255}},
    {11,17,9,13,{220,190,20,255}}, {7,43,46,3,{80,20,160,255}}
};
static const Paint changed = {11,13,17,19,{8,112,224,255}};
static const Paint cursor_paint[] = {
    {0,0,64,64,{0,0,0,0}}, {0,0,19,64,{96,24,8,128}},
    {19,0,45,21,{8,72,24,96}}, {19,21,45,43,{12,8,60,160}},
    {6,9,12,8,{20,180,60,255}}
};
static const SkrVirtioGpuRect crop = {3,5,53,47};
static FILE *report;

static void emit(const char *format, ...) {
    va_list a, b;
    va_start(a, format); va_copy(b, a);
    vfprintf(stdout, format, a); fflush(stdout);
    if (report) { vfprintf(report, format, b); fflush(report); }
    va_end(b); va_end(a);
}
static void watchdog(int signo) {
    (void)signo;
    static const char message[] = "native-presenter-probe watchdog expired after 45 seconds\n";
    ssize_t written = write(STDERR_FILENO, message, sizeof(message)-1);
    (void)written;
    _exit(124);
}
static int error(const char *stage, int code) {
    emit("{\"event\":\"error\",\"stage\":\"%s\",\"code\":%d}\n", stage, code);
    return 0;
}
static uint64_t hash_bytes(const unsigned char *bytes, size_t count) {
    uint64_t h = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < count; ++i) h = (h ^ bytes[i]) * UINT64_C(1099511628211);
    return h;
}
static int write_pixels(const char *directory, unsigned frame, const char *name,
                        const unsigned char *pixels, size_t count) {
    char path[4096];
    int n = snprintf(path, sizeof(path), "%s/%02u-%s.rgba", directory, frame, name);
    if (n < 0 || (size_t)n >= sizeof(path)) return error("pixel_path", ENAMETOOLONG);
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
    if (fd < 0) return error("pixel_open", errno);
    size_t written = 0;
    while (written < count) {
        ssize_t part = write(fd, pixels + written, count - written);
        if (part < 0 && errno == EINTR) continue;
        if (part <= 0) { int code = errno; close(fd); return error("pixel_write", code); }
        written += (size_t)part;
    }
    if (close(fd)) return error("pixel_close", errno);
    return 1;
}
static int result(const char *stage, SkrVirtioGpuResult r) {
    if (r != SKR_VIRTIO_GPU_OK) return error(stage, r);
    return 1;
}
static void storage_pixel(int cursor_image, unsigned x, unsigned y, int phase,
                           unsigned char out[4]) {
    const Paint *p = cursor_image ? cursor_paint : image_paint;
    size_t n = cursor_image ? sizeof(cursor_paint)/sizeof(cursor_paint[0])
                            : sizeof(image_paint)/sizeof(image_paint[0]);
    memset(out, 0, 4);
    for (size_t i = 0; i < n; ++i)
        if (x >= (unsigned)p[i].x && x < (unsigned)(p[i].x+p[i].w) &&
            y >= (unsigned)p[i].y && y < (unsigned)(p[i].y+p[i].h))
            memcpy(out, p[i].rgba, 4);
    if (!cursor_image && phase && x >= (unsigned)changed.x &&
        x < (unsigned)(changed.x+changed.w) && y >= (unsigned)changed.y &&
        y < (unsigned)(changed.y+changed.h)) memcpy(out, changed.rgba, 4);
}

/* Independent scalar oracle: it does not call the production geometry or
 * shader functions. Native x/y are top-left pixel centers; the dump itself is
 * tightly packed GL_RGBA with its first row at the bottom of the surface.
 * Pixel coverage and GL_NEAREST sampling are checked for every output pixel.
 */
static int expected_pixel(unsigned fw, unsigned fh, unsigned rotation,
    unsigned x, unsigned top_y, int active, unsigned flags, int phase,
    int pointer, int pointer_x, int pointer_y, unsigned hot_x, unsigned hot_y,
    unsigned char out[4]) {
    out[0] = out[1] = out[2] = 0; out[3] = 255;
    if (!active) return 0;
    unsigned rw = rotation % 180 ? crop.height : crop.width;
    unsigned rh = rotation % 180 ? crop.width : crop.height;
    double scale = (double)fw / rw;
    if ((double)fh / rh < scale) scale = (double)fh / rh;
    double a = ((double)x + .5 - ((double)fw-rw*scale)/2) / scale;
    double b = ((double)top_y + .5 - ((double)fh-rh*scale)/2) / scale;
    double lx, ly;
    switch (rotation) {
    case 0: lx=a; ly=b; break;
    case 90: lx=b; ly=crop.height-a; break;
    case 180: lx=crop.width-a; ly=crop.height-b; break;
    default: lx=crop.width-b; ly=a; break;
    }
    if (lx < 0 || ly < 0 || lx >= crop.width || ly >= crop.height) return 0;
    unsigned sx = (unsigned)floor(crop.x+lx);
    double sy_value = crop.y+ly;
    if (flags & VIRGL_RESOURCE_Y_0_TOP) sy_value = SIZE-sy_value;
    unsigned sy = (unsigned)floor(sy_value);
    storage_pixel(0, sx, sy, phase, out);
    if (!pointer) return 0;
    double cx = lx - (pointer_x - (int)hot_x);
    double cy = ly - (pointer_y - (int)hot_y);
    if (cx < 0 || cy < 0 || cx >= SIZE || cy >= SIZE) return 0;
    unsigned char foreground[4];
    storage_pixel(1, (unsigned)floor(cx), (unsigned)floor(cy), 0, foreground);
    for (unsigned c = 0; c < 3; ++c) {
        unsigned value = foreground[c]*255u + out[c]*(255u-foreground[3]);
        out[c] = (unsigned char)((value+127u)/255u);
    }
    out[3] = 255;
    return foreground[3] && foreground[3] != 255;
}

static int check_frame(P1NativePresenter *native, const char *directory,
    const char *name, const unsigned char *pixels, unsigned number,
    int active, unsigned flags, int phase, int pointer, int px, int py,
    unsigned hx, unsigned hy) {
    size_t count = (size_t)native->native_width*native->native_height;
    if (native->frames != number || native->failed || !native->producer_frame ||
        native->consumer_frame < native->producer_frame) return error("frame_counter", (int)native->frames);
    if (!write_pixels(directory, number, name, pixels, count*4)) return 0;
    size_t mismatched=0, rounded=0;
    unsigned max_delta=0, first_x=0, first_y=0;
    unsigned char first_actual[4]={0}, first_expected[4]={0};
    uint64_t expected_hash=UINT64_C(14695981039346656037);
    for (unsigned y=0; y<native->native_height; ++y) {
        for (unsigned x=0; x<native->native_width; ++x) {
            unsigned char expected[4];
            int blended = expected_pixel(native->native_width, native->native_height,
                native->rotation, x, native->native_height-1-y, active, flags, phase,
                pointer,px,py,hx,hy,expected);
            const unsigned char *actual=pixels+((size_t)y*native->native_width+x)*4;
            unsigned delta=0; int wrong=0, different=0;
            for (unsigned c=0; c<4; ++c) {
                unsigned d=(unsigned)abs((int)actual[c]-(int)expected[c]);
                if (d>delta) delta=d;
                if (d) different=1;
                if (d>(unsigned)(blended && c<3)) wrong=1;
                expected_hash=(expected_hash^expected[c])*UINT64_C(1099511628211);
            }
            if (delta>max_delta) max_delta=delta;
            if (wrong) {
                if (!mismatched) {
                    first_x=x;first_y=y;memcpy(first_actual,actual,4);memcpy(first_expected,expected,4);
                }
                ++mismatched;
            } else if (different) ++rounded;
        }
    }
    emit("{\"event\":\"frame\",\"name\":\"%s\",\"frame\":%u,\"width\":%u,\"height\":%u,"
        "\"row_order\":\"bottom_first\",\"format\":\"RGBA8\",\"pixels_checked\":%zu,"
        "\"mismatched_pixels\":%zu,\"blend_rounding_pixels\":%zu,\"max_channel_delta\":%u,"
        "\"fnv1a64\":\"%016" PRIx64 "\",\"expected_fnv1a64\":\"%016" PRIx64 "\","
        "\"producer\":%" PRIu64 ",\"consumer\":%" PRIu64 ",\"source_flags\":%u,"
        "\"active\":%d,\"phase\":%d,\"cursor\":%d,\"cursor_xy\":[%d,%d],\"hotspot\":[%u,%u]}\n",
        name,number,native->native_width,native->native_height,count,mismatched,rounded,max_delta,
        hash_bytes(pixels,count*4),expected_hash,native->producer_frame,native->consumer_frame,
        flags,active,phase,pointer,px,py,hx,hy);
    if (mismatched) {
        emit("{\"event\":\"first_mismatch\",\"frame\":%u,\"bottom_xy\":[%u,%u],"
            "\"actual\":[%u,%u,%u,%u],\"expected\":[%u,%u,%u,%u]}\n",number,first_x,first_y,
            first_actual[0],first_actual[1],first_actual[2],first_actual[3],
            first_expected[0],first_expected[1],first_expected[2],first_expected[3]);
        return 0;
    }
    return 1;
}

static int paint_resource(SkrEglDevice *egl, SkrVirtioGpuBackend *backend,
                           unsigned id, int phase) {
    if (!result("paint_context",skr_egl_device_resume(egl))) return 0;
    struct virgl_renderer_resource_info info={0};
    if (virgl_renderer_resource_get_info((int)id,&info) || !info.tex_id ||
        info.width!=SIZE || info.height!=SIZE || !glIsTexture(info.tex_id))
        return error("paint_texture",(int)id);
    GLint old_read=0,old_draw=0,old_scissor[4],old_texture=0,swizzle[4];
    GLfloat old_clear[4];GLboolean old_mask[4];
    GLboolean scissor=glIsEnabled(GL_SCISSOR_TEST),dither=glIsEnabled(GL_DITHER);
    GLboolean srgb=egl->gles?GL_FALSE:glIsEnabled(GL_FRAMEBUFFER_SRGB);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&old_read);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&old_draw);
    glGetIntegerv(GL_SCISSOR_BOX,old_scissor);glGetFloatv(GL_COLOR_CLEAR_VALUE,old_clear);
    glGetBooleanv(GL_COLOR_WRITEMASK,old_mask);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&old_texture);glBindTexture(GL_TEXTURE_2D,info.tex_id);
    for(unsigned i=0;i<4;++i)glGetTexParameteriv(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_R+i,&swizzle[i]);
    glBindTexture(GL_TEXTURE_2D,(GLuint)old_texture);
    GLuint fbo=0;glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,info.tex_id,0);
    GLenum status=glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status==GL_FRAMEBUFFER_COMPLETE) {
        glEnable(GL_SCISSOR_TEST);glDisable(GL_DITHER);
        if(!egl->gles)glDisable(GL_FRAMEBUFFER_SRGB);
        glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        const Paint *p=id==3?cursor_paint:image_paint;
        size_t n=id==3?sizeof(cursor_paint)/sizeof(cursor_paint[0]):sizeof(image_paint)/sizeof(image_paint[0]);
        if(phase){p=&changed;n=1;}
        for(size_t i=0;i<n;++i){
            glScissor(p[i].x,p[i].y,p[i].w,p[i].h);
            glClearColor(p[i].rgba[0]/255.0f,p[i].rgba[1]/255.0f,p[i].rgba[2]/255.0f,p[i].rgba[3]/255.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }
    GLenum draw_error=glGetError();
    glBindFramebuffer(GL_READ_FRAMEBUFFER,(GLuint)old_read);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,(GLuint)old_draw);glDeleteFramebuffers(1,&fbo);
    glScissor(old_scissor[0],old_scissor[1],old_scissor[2],old_scissor[3]);
    if(!scissor)glDisable(GL_SCISSOR_TEST);
    if(dither)glEnable(GL_DITHER);
    if(srgb)glEnable(GL_FRAMEBUFFER_SRGB);
    glClearColor(old_clear[0],old_clear[1],old_clear[2],old_clear[3]);
    glColorMask(old_mask[0],old_mask[1],old_mask[2],old_mask[3]);
    GLenum restore_error=glGetError();
    emit("{\"event\":\"gpu_pattern\",\"resource\":%u,\"texture\":%u,\"format\":%u,\"flags\":%u,"
         "\"phase\":%d,\"swizzle\":[%d,%d,%d,%d],\"fbo_status\":%u,\"draw_error\":%u,"
         "\"restore_error\":%u,\"cpu_upload\":false}\n",id,info.tex_id,info.virgl_format,info.flags,
         phase,swizzle[0],swizzle[1],swizzle[2],swizzle[3],status,draw_error,restore_error);
    return status==GL_FRAMEBUFFER_COMPLETE && draw_error==GL_NO_ERROR && restore_error==GL_NO_ERROR &&
        result("paint_finish",backend->finish(backend->context,0));
}
static int rejected(P1NativePresenter *native, const char *name,
                      SkrVirtioGpuResult actual, uint64_t before) {
    int ok=actual==SKR_VIRTIO_GPU_INVALID && native->frames==before && !native->failed;
    emit("{\"event\":\"negative\",\"name\":\"%s\",\"result\":%u,\"frames_unchanged\":%s,\"pass\":%s}\n",
        name,actual,native->frames==before?"true":"false",ok?"true":"false");
    return ok;
}
static void usage(void) {
    puts("native-virgl-presenter-probe --run-native --readback-dir NEW_DIRECTORY [--native 720x1280:90] [--gles]\n"
         "Real NVIDIA EGLDevice/EGLStream + borrowed EGL + upstream VirGL; native GL is default.\n"
         "Eight bounded presentations; explicit all-pixel RGBA readback, not a performance/guest/optical test.\n"
         "Requires a fresh process for each source API. Refuses software renderers. Watchdog: 45 seconds.");
}
int main(int argc,char **argv){
    const char *directory=NULL,*options="720x1280:90";int run_native=0,gles=0;
    for(int i=1;i<argc;++i){
        if(!strcmp(argv[i],"--help")&&argc==2){usage();return 0;}
        if(!strcmp(argv[i],"--run-native")&&!run_native)run_native=1;
        else if(!strcmp(argv[i],"--gles")&&!gles)gles=1;
        else if(!strcmp(argv[i],"--readback-dir")&&!directory&&i+1<argc)directory=argv[++i];
        else if(!strcmp(argv[i],"--native")&&i+1<argc)options=argv[++i];
        else {usage();return 2;}
    }
    if(!run_native||!directory||!*directory||strlen(directory)>3500){usage();return 2;}
    if(mkdir(directory,0700)){perror("new readback directory");return 2;}
    char report_path[4096];snprintf(report_path,sizeof(report_path),"%s/report.jsonl",directory);
    report=fopen(report_path,"wx");if(!report){perror("new report");return 2;}
    setvbuf(stdout,NULL,_IONBF,0);setvbuf(stderr,NULL,_IONBF,0);
    struct sigaction action;memset(&action,0,sizeof(action));action.sa_handler=watchdog;
    sigemptyset(&action.sa_mask);if(sigaction(SIGALRM,&action,NULL)){error("sigaction",errno);fclose(report);return 1;}
    alarm(WATCHDOG_SECONDS);
    P1NativePresenter native={0};SkrEglDevice egl={0};SkrVirglAdapter adapter={0};
    SkrVirtioGpuBackend backend={0};unsigned char *pixels=NULL;int initialized=0,reset_done=0,ok=0;
    emit("{\"event\":\"start\",\"source_api\":\"%s\",\"crop\":[3,5,53,47],\"watchdog_seconds\":45,"
        "\"source_cpu_upload\":false,\"explicit_readback\":true,\"guest_os\":false,\"optical\":false}\n",gles?"gles":"gl");
    if(!p1_native_presenter_open(&native,options,stderr))goto done;
    size_t bytes=(size_t)native.native_width*native.native_height*4;
    pixels=malloc(bytes);if(!pixels){error("pixels",ENOMEM);goto done;}
    memset(pixels,0xa5,bytes);
    if(!p1_native_presenter_readback(&native,pixels,bytes))goto done;
    if(!skr_virgl_adapter_init(&adapter,1500,&backend)||
        !skr_egl_device_init_on_display(&egl,&adapter,(EGLDisplay)native.display,gles,0,stderr))goto done;
    struct virgl_renderer_callbacks callbacks=skr_egl_device_callbacks();
    int init=virgl_renderer_init(&egl,gles?VIRGL_RENDERER_USE_GLES:0,&callbacks);
    if(init){error("virgl_init",init);goto done;}initialized=1;
    if(!skr_virgl_adapter_set_presenter(&adapter,&backend,&native.sink,skr_egl_device_resume,&egl))goto done;
    for(unsigned i=0;i<backend.num_capsets;++i){
        SkrVirtioGpuCapset cap={0};if(!result("capset",backend.capset_info(backend.context,i,&cap)))goto done;
        emit("{\"event\":\"capset\",\"id\":%u,\"version\":%u,\"bytes\":%u}\n",cap.id,cap.max_version,cap.max_size);
    }
    for(unsigned id=1;id<=3;++id){
        SkrVirtioGpuResourceCreate resource={.id=id,.target=2,
            .format=id==3?VIRGL_FORMAT_B8G8R8A8_UNORM:VIRGL_FORMAT_R8G8B8A8_UNORM,
            .bind=VIRGL_BIND_RENDER_TARGET|VIRGL_BIND_SAMPLER_VIEW|(id==3?VIRGL_BIND_CURSOR:VIRGL_BIND_SCANOUT),
            .width=SIZE,.height=SIZE,.depth=1,.array_size=1,.flags=id==2?VIRGL_RESOURCE_Y_0_TOP:0};
        if(!result("resource_create",backend.resource_create(backend.context,&resource))||
           !paint_resource(&egl,&backend,id,0))goto done;
    }
    SkrVirtioGpuCursor pointer={.resource_id=3,.x=(uint32_t)(int32_t)-5,.y=8,.hot_x=7,.hot_y=9,.update=1};
    SkrVirtioGpuCursor invalid=pointer;invalid.hot_x=64;
    uint64_t before=native.frames;
    if(!rejected(&native,"hotspot_64",backend.cursor(backend.context,&invalid),before))goto done;
    invalid=pointer;invalid.resource_id=999;
    if(!rejected(&native,"unknown_cursor",backend.cursor(backend.context,&invalid),before))goto done;
    if(!rejected(&native,"crop_overflow",backend.scanout(backend.context,0,1,(SkrVirtioGpuRect){60,5,8,47}),before))goto done;
    if(!result("scanout_0",backend.scanout(backend.context,0,1,crop))||
       !check_frame(&native,directory,"flags0",pixels,1,1,0,0,0,0,0,0,0))goto done;
    if(!paint_resource(&egl,&backend,1,1)||
       !result("flush",backend.flush(backend.context,1,(SkrVirtioGpuRect){11,13,17,19}))||
       !check_frame(&native,directory,"flush",pixels,2,1,0,1,0,0,0,0,0))goto done;
    if(!result("scanout_y0",backend.scanout(backend.context,0,2,crop))||
       !check_frame(&native,directory,"y0top",pixels,3,1,VIRGL_RESOURCE_Y_0_TOP,0,0,0,0,0,0))goto done;
    if(!result("cursor_update",backend.cursor(backend.context,&pointer))||
       !check_frame(&native,directory,"cursor-negative",pixels,4,1,VIRGL_RESOURCE_Y_0_TOP,0,1,-5,8,7,9))goto done;
    pointer=(SkrVirtioGpuCursor){.x=24,.y=29,.hot_x=63,.hot_y=63,.update=0};
    if(!result("cursor_move",backend.cursor(backend.context,&pointer))||
       !check_frame(&native,directory,"cursor-move",pixels,5,1,VIRGL_RESOURCE_Y_0_TOP,0,1,24,29,7,9))goto done;
    pointer=(SkrVirtioGpuCursor){.update=1};
    if(!result("cursor_hide",backend.cursor(backend.context,&pointer))||
       !check_frame(&native,directory,"cursor-hide",pixels,6,1,VIRGL_RESOURCE_Y_0_TOP,0,0,0,0,0,0))goto done;
    if(!result("cursor_unref",backend.resource_unref(backend.context,3))||
       !result("scanout_unref",backend.resource_unref(backend.context,2))||
       !check_frame(&native,directory,"unref-disable",pixels,7,0,0,0,0,0,0,0,0))goto done;
    struct virgl_renderer_resource_info removed={0};
    if(!virgl_renderer_resource_get_info(2,&removed)||!virgl_renderer_resource_get_info(3,&removed)){
        error("unref_retained",0);goto done;
    }
    backend.reset(backend.context);reset_done=1;
    if(adapter.restore_error||adapter.resources||adapter.resource_count||
       !virgl_renderer_resource_get_info(1,&removed)||
       !check_frame(&native,directory,"reset",pixels,8,0,0,0,0,0,0,0,0))goto done;
    ok=1;
done:
    if(initialized){
        if(!reset_done)backend.reset(backend.context);
        if(adapter.restore_error)ok=0;
        virgl_renderer_cleanup(&egl);
    }
    if(!skr_egl_device_close(&egl))ok=0;
    if(native.state&&!p1_native_presenter_readback(&native,NULL,0))ok=0;
    if(!p1_native_presenter_close(&native))ok=0;
    free(pixels);alarm(0);
    emit("{\"event\":\"final\",\"pass\":%s,\"frames\":%" PRIu64 ",\"producer\":%" PRIu64
        ",\"consumer\":%" PRIu64 ",\"contexts_created\":%u,\"contexts_destroyed\":%u,"
        "\"fences\":%" PRIu64 ",\"source_api\":\"%s\",\"source_cpu_upload\":false,"
        "\"explicit_readback\":true,\"guest_os\":false,\"optical\":false,\"performance_test\":false}\n",
        ok?"true":"false",native.frames,native.producer_frame,native.consumer_frame,
        egl.contexts_created,egl.contexts_destroyed,egl.fences,gles?"gles":"gl");
    if(fclose(report))return 1;
    return ok?0:1;
}
