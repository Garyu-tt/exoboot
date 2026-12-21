/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Real Skrillex transport and adapter. The external renderer is a test recorder. */
#define _POSIX_C_SOURCE 200809L
#include "tests/virtio_gpu_fixture.h"
#include <stdio.h>
#include <errno.h>
#include <sys/uio.h>
#include <virglrenderer.h>
#include "format.inc"
#ifdef NDEBUG
#error Assertions required
#endif

enum { SIZE = 64*64*4, RID = 5, SPLIT = 8191 };
static uint8_t expected[SIZE], staged[SIZE], committed[SIZE];
static struct iovec attached;
static unsigned format, pending, valid, fail, transfers, updates, moves, hides;

/* Preserve the real calls up to the API boundary. Do not use the test
 * declarations for any real renderer or GL object. */
#undef virgl_renderer_resource_create
#undef virgl_renderer_resource_attach_iov
#undef virgl_renderer_resource_get_info
#undef virgl_renderer_transfer_write_iov
#undef virgl_renderer_resource_detach_iov
#undef virgl_renderer_resource_unref
static int virgl_renderer_resource_create(struct virgl_renderer_resource_create_args *a,
                                          void *none, int count) {
    assert(!none && !count && a->handle==RID && a->target==2 && a->depth==1 &&
           a->width==64 && a->height==64 && a->flags==1 && a->format==format &&
           a->array_size==1 && a->bind==((1u<<1)|(1u<<3)|(1u<<18)));
    valid=pending=0;
    return 0;
}
static int virgl_renderer_resource_attach_iov(int id, struct iovec *iov, int count) {
    assert(id==RID && count==1 && !attached.iov_base && iov->iov_base);
    attached=*iov;
    return 0;
}
static void virgl_renderer_resource_detach_iov(int id, void *a, void *b) {
    assert(id==RID && !a && !b);
    attached=(struct iovec){0};
    valid=pending=0;
}
static void virgl_renderer_resource_unref(unsigned id) { assert(id==RID && !valid); }
static int virgl_renderer_resource_get_info(int id, struct virgl_renderer_resource_info *info) {
    assert(id==RID);
    *info=(struct virgl_renderer_resource_info){.handle=RID,.tex_id=3,.depth=1,
        .width=64,.height=64,.virgl_format=format,.flags=1};
    return 0;
}
static int virgl_renderer_transfer_write_iov(unsigned id, unsigned ctx, int level,
        unsigned stride, unsigned layer, struct virgl_box *box,
        uint64_t offset, void *iov, int count) {
    assert(id==RID && !ctx && !level && stride==256 && layer==SIZE && !iov && !count);
    ++transfers;
    valid=pending=0;
    if (offset || box->x || box->y || box->z || box->w!=64 || box->h!=64 ||
            box->d!=1 || attached.iov_len<SIZE) return 0; /* ineligible snapshot */
    assert(!memcmp(expected,attached.iov_base,SIZE));
    memcpy(staged,attached.iov_base,SIZE);
    pending=1;
    return 0;
}
#include "tools/virgl/virtio_gpu_virgl.c"
static SkrVirglAdapter adapter;
int unexpected(int op, ...) { (void)op; abort(); }
void virgl_renderer_get_cap_set(uint32_t id, uint32_t *v, uint32_t *s) {
    assert(id==1 || id==2); *v=1; *s=16;
}
void virgl_renderer_reset(void) {
    attached=(struct iovec){0}; pending=valid=0;
}
int virgl_renderer_create_fence(int id, uint32_t ctx) {
    assert(!ctx && id>0 && (unsigned)id==adapter.waiting);
    if (fail) { pending=0; return EINVAL; }
    return 0;
}
void virgl_renderer_poll(void) {
    if (pending) {
        memcpy(committed,staged,SIZE);
        pending=0; valid=1;
    }
    skr_virgl_adapter_fence_completed(&adapter,adapter.waiting);
}

#ifdef MESA
void check_storage(const uint8_t *bgra, unsigned fmt, int forced);
#endif
static SkrVirtioGpuResult observe(void *cookie,const SkrVirtioGpuCursor *c,const SkrVirglTexture *t) {
    (void)cookie;
    if (!t) { ++hides; return SKR_VIRTIO_GPU_OK; }
    assert(valid && !pending && c->hot_x==7 && c->hot_y==11 && t->resource_id==RID &&
           c->resource_id==RID && c->x==(c->update ? 640u : 641u) && c->y==360 &&
           t->flags==1 && t->format==format && t->width==64 && t->height==64);
    assert(!memcmp(expected,committed,SIZE));
    const uint8_t *newer=attached.iov_base;
    assert(newer[3]==255 && committed[3]==0 && !memcmp(newer,committed,3));
    assert(!memcmp(newer+4,committed+4,SIZE-4)); /* only that byte changed */
    if (c->update) {
        ++updates;
        int opaque=-1,srgb=-1;
        assert(source_format(format,&opaque,&srgb) && !srgb && opaque==(format==2));
        assert(cursor_uniform(opaque)==(format==2));
#ifdef MESA
        if (updates==1 || updates==3) check_storage(committed,format,cursor_uniform(opaque));
#endif
    } else ++moves;
    return SKR_VIRTIO_GPU_OK;
}
static void idle(void *p) { (void)p; }
static SkrVirtioGpuResult restored(void *p) { (void)p; return SKR_VIRTIO_GPU_OK; }
static SkrVirtioGpuResult release_cb(void *p,uint32_t id) { assert(id==RID); return restored(p); }
static SkrVirtioGpuResult unused(void *a,uint32_t b,const SkrVirglTexture *c,SkrVirtioGpuRect d) {
    (void)a; (void)b; (void)c; (void)d; abort();
}
static SkrVirtioGpuResult unused2(void *a,uint32_t b,const SkrVirglTexture *c,SkrVirtioGpuRect d,SkrVirtioGpuRect e) {
    (void)e; return unused(a,b,c,d);
}
static GpuFixture f;
static void create(unsigned length) {
    uint8_t p[64];
    gpu_header(p,40,0x101,0); gpu_put(p+24,4,RID); gpu_put(p+28,4,format);
    gpu_put(p+32,4,64); gpu_put(p+36,4,64);
    assert(gpu_send(&f,p,40,24)==0x1100 && !valid);
    gpu_header(p,64,0x106,0); gpu_put(p+24,4,RID); gpu_put(p+28,4,2);
    gpu_put(p+32,8,GPU_RAM+GPU_BACKING); gpu_put(p+40,4,SPLIT);
    gpu_put(p+48,8,GPU_RAM+GPU_BACKING+0x8000); gpu_put(p+56,4,length-SPLIT);
    assert(gpu_send(&f,p,64,24)==0x1100 && attached.iov_len==length);
}
static void send_pixels(unsigned pass, unsigned width) {
    for (unsigned i=0;i<4096;i++) {
        uint8_t *p=expected+4*i;
        unsigned x=i%64,y=i/64;
        p[3]=(uint8_t[]){0,255,128,255}[i%4];
        p[0]=i%4<2 ? 0 : (uint8_t)(x+pass);
        p[1]=i%4<2 ? 0 : (uint8_t)(y+7);
        p[2]=i%4<2 ? 0 : (uint8_t)(127-y);
    }
    memcpy(f.ram+GPU_BACKING,expected,SPLIT);
    memcpy(f.ram+GPU_BACKING+0x8000,expected+SPLIT,SIZE-SPLIT);
    uint8_t p[56];
    gpu_header(p,56,0x105,0); gpu_put(p+4,4,1); gpu_put(p+8,8,42);
    gpu_put(p+32,4,width); gpu_put(p+36,4,64); gpu_put(p+48,4,RID);
    uint32_t result=gpu_send(&f,p,56,24);
    assert(result==(fail ? 0x1200u : 0x1100u) && gpu_get(f.ram+GPU_RESPONSE+8,8)==42);
    assert(valid==(!fail && width==64 && attached.iov_len>=SIZE));
    f.ram[GPU_BACKING+3]^=0xff; /* RAM changes after the transfer fence */
}
static void pointer(unsigned move, unsigned id) {
    uint8_t p[56];
    gpu_header(p,56,move ? 0x301 : 0x300,0); gpu_put(p+28,4,640+move); gpu_put(p+32,4,360);
    gpu_put(p+40,4,id); gpu_put(p+44,4,move?0:7); gpu_put(p+48,4,move?0:11);
    gpu_prepare(&f,1,p,56,0);
    assert(!gpu_complete(&f,1) && !f.gpu.failed);
}
int main(void) {
    SkrVirtioGpuBackend backend;
    SkrVirglPresenter sink={.num_scanouts=1,.displays={{0,0,1280,720}},.cursor=observe,
        .set_scanout=unused,.present=unused2,.release=release_cb,.reset=idle};
    assert(skr_virgl_adapter_init(&adapter,5000,&backend));
    assert(skr_virgl_adapter_set_presenter(&adapter,&backend,&sink,restored,NULL));
    gpu_fixture_init(&f,backend,skr_virtio_gpu_default_limits());
    for (format=1;format<=2;format++) {
        create(SIZE);
        send_pixels(0,64); pointer(0,RID); pointer(1,0);
        send_pixels(1,64); pointer(0,RID); pointer(0,0);
        send_pixels(0,63);
        assert(gpu_resource_command(&f,0x102,0,RID)==0x1100 && !valid);
    }
    format=2;
    create(SIZE-1); send_pixels(0,64);
    assert(gpu_resource_command(&f,0x102,0,RID)==0x1100);
    create(SIZE); fail=1; send_pixels(0,64);
    assert(f.gpu.failed && !pending && !valid);
    skr_virtio_gpu_cleanup(&f.gpu);
    assert(transfers==8 && updates==4 && moves==2 && hides==2);
    puts("PASS wire-to-API full=4 moves=2 hides=2 partial=2 short=1 failed-fence=1 "
         "X8-forces-opaque=1 A8-forces-opaque=0 external-virgl=0");
}
