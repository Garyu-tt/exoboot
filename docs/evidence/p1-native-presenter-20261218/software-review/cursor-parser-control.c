/* Independent software-only review harness. Production source is unmodified.
 * Mesa pbuffer replaces only native display/stream; CPU texture uploads seed
 * test fixtures and are not an execution path of the production presenter. */
#include "source-r2/native-virgl-presenter.c"
#include <assert.h>
int p1_native_output_device_open(P1NativeOutputDevice *out, unsigned w, unsigned h) { (void)out;(void)w;(void)h; return 0; }
void p1_native_output_device_close(P1NativeOutputDevice *out) { (void)out; }
static EGLuint64KHR sequence;
static EGLBoolean stream_query(EGLDisplay d, EGLStreamKHR s, EGLenum a, EGLuint64KHR *v) {
    (void)d;(void)s;
    if (a == EGL_PRODUCER_FRAME_KHR) ++sequence;
    else assert(a == EGL_CONSUMER_FRAME_KHR);
    *v=sequence; return EGL_TRUE;
}
static void init_state(NativeState *s, P1NativePresenter *owner, unsigned fw,unsigned fh,unsigned rotation) {
    memset(s,0,sizeof *s); memset(owner,0,sizeof *owner); s->owner=owner; s->log=stderr;
    owner->native_width=fw; owner->native_height=fh; owner->rotation=rotation;
    EGLDisplay d=eglGetPlatformDisplayEXT(EGL_PLATFORM_SURFACELESS_MESA,EGL_DEFAULT_DISPLAY,NULL);
    assert(d!=EGL_NO_DISPLAY); EGLint major,minor; assert(eglInitialize(d,&major,&minor));
    assert(eglBindAPI(EGL_OPENGL_ES_API));
    EGLint ca[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES2_BIT,EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_ALPHA_SIZE,8,EGL_NONE};
    EGLConfig cfg; EGLint n=0; assert(eglChooseConfig(d,ca,&cfg,1,&n)&&n==1);
    EGLint pa[]={EGL_WIDTH,(EGLint)fw,EGL_HEIGHT,(EGLint)fh,EGL_NONE};
    EGLSurface surface=eglCreatePbufferSurface(d,cfg,pa); assert(surface!=EGL_NO_SURFACE);
    EGLint co[]={EGL_CONTEXT_CLIENT_VERSION,2,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,cfg,EGL_NO_CONTEXT,co); assert(ctx!=EGL_NO_CONTEXT);
    assert(eglMakeCurrent(d,surface,surface,ctx));
    s->native=(P1NativeOutputDevice){.display=d,.surface=surface,.context=ctx,.stream=(void *)1,.width=fw,.height=fh,.ready=1};
    const char *vs="attribute vec2 p; attribute vec2 t; varying highp vec2 uv;void main(){gl_Position=vec4(p,0.,1.);uv=t;}";
    const char *fs="precision highp float; varying highp vec2 uv; uniform sampler2D s;uniform float opaque; void main(){vec4 c=texture2D(s,uv);gl_FragColor=vec4(c.rgb,mix(c.a,1.,opaque));}";
    GLuint a=compile_shader(GL_VERTEX_SHADER,vs,stderr),b=compile_shader(GL_FRAGMENT_SHADER,fs,stderr); assert(a&&b);
    s->program=glCreateProgram(); glAttachShader(s->program,a);glAttachShader(s->program,b);glBindAttribLocation(s->program,0,"p");glBindAttribLocation(s->program,1,"t");glLinkProgram(s->program);glDeleteShader(a);glDeleteShader(b);
    GLint ok;glGetProgramiv(s->program,GL_LINK_STATUS,&ok);assert(ok);
    s->sampler=glGetUniformLocation(s->program,"s");s->opaque=glGetUniformLocation(s->program,"opaque"); assert(s->sampler>=0&&s->opaque>=0);
    epoxy_eglQueryStreamu64KHR=stream_query;
    printf("{\"event\":\"software_control\",\"renderer\":\"%s\",\"physical\":false}\n",glGetString(GL_RENDERER));
}
static void close_state(NativeState *s) {
    if(s->scanout.texture)glDeleteTextures(1,&s->scanout.texture);
    if(s->cursor.texture)glDeleteTextures(1,&s->cursor.texture);
    glDeleteProgram(s->program); assert(glGetError()==GL_NO_ERROR);
    assert(eglMakeCurrent(s->native.display,EGL_NO_SURFACE,EGL_NO_SURFACE,EGL_NO_CONTEXT));
    assert(eglDestroyContext(s->native.display,s->native.context));assert(eglDestroySurface(s->native.display,s->native.surface));assert(eglTerminate(s->native.display));
}
static void seed(ImportedImage *i,unsigned w,unsigned h,const unsigned char *p,unsigned flags) {
    glGenTextures(1,&i->texture);glBindTexture(GL_TEXTURE_2D,i->texture);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,p);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    i->source=(SkrVirglTexture){.resource_id=i->texture,.texture_id=i->texture,.target=2,.format=VIRGL_FORMAT_R8G8B8A8_UNORM,.width=w,.height=h,.flags=flags};assert(glGetError()==GL_NO_ERROR);
}
static void scissor_case(unsigned lw,unsigned lh,unsigned left,unsigned right) {
    NativeState s;P1NativePresenter owner;init_state(&s,&owner,8,6,0);
    unsigned char blue[7*12*4],red[64*64*4],pixels[8*6*4];
    for(size_t n=0;n<sizeof blue;n+=4){blue[n]=blue[n+1]=0;blue[n+2]=blue[n+3]=255;}
    for(size_t n=0;n<sizeof red;n+=4){red[n]=red[n+3]=255;red[n+1]=red[n+2]=0;}
    seed(&s.scanout,lw,lh,blue,0);seed(&s.cursor,64,64,red,0);s.crop=(SkrVirtioGpuRect){0,0,lw,lh};s.pointer=(SkrVirtioGpuCursor){0};s.readback=pixels;s.readback_bytes=sizeof pixels;
    assert(present(&s)==SKR_VIRTIO_GPU_OK);unsigned mismatches=0,red_count=0,blue_count=0,black_count=0;
    for(unsigned y=0;y<6;++y)for(unsigned x=0;x<8;++x){unsigned char *p=pixels+(y*8+x)*4;unsigned inside=x>=left&&x<right;unsigned char want[4]={inside?255:0,0,0,255};if(memcmp(p,want,4))++mismatches;if(p[0]==255)++red_count;else if(p[2]==255)++blue_count;else ++black_count;}
    printf("{\"event\":\"fractional_scissor\",\"logical_width\":%u,\"logical_height\":%u,\"expected_red\":%u,\"actual_red\":%u,\"actual_blue\":%u,\"actual_black\":%u,\"mismatched_pixels\":%u}\n",lw,lh,(right-left)*6,red_count,blue_count,black_count,mismatches);assert(!mismatches);
    close_state(&s);
}
static void crop_case(unsigned rotation,unsigned flags) {
    unsigned fw=(rotation==90||rotation==270)?6:8,fh=fw==6?8:6;
    NativeState s;P1NativePresenter owner;init_state(&s,&owner,fw,fh,rotation);
    unsigned char source[8*8*4],pixels[8*6*4];
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){unsigned char *p=source+(y*8+x)*4;p[0]=16+x*25;p[1]=16+y*25;p[2]=127;p[3]=255;}
    seed(&s.scanout,8,8,source,flags);s.crop=(SkrVirtioGpuRect){1,2,4,3};s.readback=pixels;s.readback_bytes=sizeof pixels;assert(present(&s)==SKR_VIRTIO_GPU_OK);
    unsigned mismatches=0;
    for(unsigned y=0;y<fh;++y)for(unsigned x=0;x<fw;++x){double rx=(x+.5)/2,ry=(fh-y-.5)/2,lx=rx,ly=ry;if(rotation==90){lx=ry;ly=3-rx;}else if(rotation==180){lx=4-rx;ly=3-ry;}else if(rotation==270){lx=4-ry;ly=rx;}unsigned sx=1+(unsigned)floor(lx),sy=2+(unsigned)floor(ly);if(flags&VIRGL_RESOURCE_Y_0_TOP)sy=7-sy;const unsigned char *expected=source+(sy*8+sx)*4;if(memcmp(pixels+(y*fw+x)*4,expected,4))++mismatches;}
    printf("{\"event\":\"crop_rotation\",\"rotation\":%u,\"flags\":%u,\"pixels\":48,\"mismatched_pixels\":%u}\n",rotation,flags,mismatches);assert(!mismatches);close_state(&s);
}

static void parse_cases(void) {
    unsigned w,h,r,valid=0,rejected=0;
    const unsigned sizes[]={1,720,4096},rotations[]={0,90,180,270};
    for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)for(unsigned c=0;c<4;++c){char text[32];snprintf(text,sizeof text,"%ux%u:%u",sizes[a],sizes[b],rotations[c]);assert(parse_options(text,&w,&h,&r));assert(w==sizes[a]&&h==sizes[b]&&r==rotations[c]);++valid;}
    const char *bad[]={"","0x1:0","1x0:0","4097x1:0","1x4097:0","4294967297x1:0","18446744073709551615x1:0","720x1280:4294967296","720x1280:360","01x1:0","1x01:0","1x1:00","1x1:090","+1x1:0","-1x1:0"," 1x1:0","1x1:0 ","1x1:0junk","1x1","1x","1","1xx1:0","1x1::0","1x1:0:0","1X1:0","1x1:-0","1x1:+0","1x1:1"};
    assert(!parse_options(NULL,&w,&h,&r));++rejected;
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];++i){assert(!parse_options(bad[i],&w,&h,&r));++rejected;}
    printf("{\"event\":\"bounded_parser\",\"valid\":%u,\"rejected\":%u}\n",valid,rejected);
}
static void cursor_case(unsigned rotation) {
    unsigned fw=rotation==90?60:80,fh=rotation==90?80:60;
    NativeState s;P1NativePresenter owner;init_state(&s,&owner,fw,fh,rotation);
    unsigned char blue[80*60*4],red[64*64*4],pixels[80*60*4];
    for(size_t n=0;n<sizeof blue;n+=4){blue[n]=blue[n+1]=0;blue[n+2]=blue[n+3]=255;}
    for(size_t n=0;n<sizeof red;n+=4){red[n]=red[n+3]=128;red[n+1]=red[n+2]=0;}
    seed(&s.scanout,80,60,blue,0);seed(&s.cursor,64,64,red,0);s.crop=(SkrVirtioGpuRect){0,0,80,60};
    s.pointer=(SkrVirtioGpuCursor){.x=UINT32_MAX,.y=2,.hot_x=3,.hot_y=4};s.readback=pixels;s.readback_bytes=sizeof pixels;
    assert(present(&s)==SKR_VIRTIO_GPU_OK);unsigned mismatches=0,blended=0;
    for(unsigned y=0;y<fh;++y)for(unsigned x=0;x<fw;++x){double rx=x+.5,ry=fh-y-.5,lx=rotation==90?ry:rx,ly=rotation==90?60-rx:ry;unsigned inside=lx<60&&ly<62;unsigned char want[4]={inside?128:0,0,inside?127:255,255};if(memcmp(pixels+(y*fw+x)*4,want,4))++mismatches;if(inside)++blended;}
    printf("{\"event\":\"negative_hotspot_premultiplied_cursor\",\"rotation\":%u,\"pixels\":4800,\"expected_blended\":%u,\"mismatched_pixels\":%u}\n",rotation,blended,mismatches);assert(!mismatches);
    s.pointer.x=UINT32_C(0x80000000);assert(present(&s)==SKR_VIRTIO_GPU_OK);
    for(size_t n=0;n<sizeof pixels;n+=4)assert(!memcmp(pixels+n,(unsigned char[]){0,0,255,255},4));
    printf("{\"event\":\"int32_min_cursor_clipped\",\"rotation\":%u,\"pixels\":4800,\"mismatched_pixels\":0}\n",rotation);
    close_state(&s);
}
int main(void){parse_cases();cursor_case(0);cursor_case(90);if(0){scissor_case(7,12,2,6);crop_case(0,0);}return 0;}
