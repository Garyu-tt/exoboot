/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Test the public device API with the existing callback double and split rings. */
#include <linux/virtio_gpu.h>
#define main existing_gpu_regression_main
#include "virtio_gpu_regression.c"
#undef main

#ifdef NDEBUG
#error Assertions required
#endif
_Static_assert(VIRTIO_GPU_CAPSET_VENUS==4 && VIRTIO_GPU_F_RESOURCE_BLOB==3 &&
               VIRTIO_GPU_F_CONTEXT_INIT==4 && VIRTIO_GPU_SHM_ID_HOST_VISIBLE==1,"GPU UAPI");
_Static_assert(offsetof(struct virtio_gpu_ctx_create,context_init)==28 &&
               offsetof(struct virtio_gpu_ctrl_hdr,ring_idx)==20,"header layout");

enum { BLOB=1u<<VIRTIO_GPU_F_RESOURCE_BLOB, CTX=1u<<VIRTIO_GPU_F_CONTEXT_INIT,
       PARAM=VIRTIO_GPU_RESP_ERR_INVALID_PARAMETER, UNKNOWN=VIRTIO_GPU_RESP_ERR_UNSPEC };
static unsigned contexts;

/* Advertise a fictitious 16-byte capability with ID 4 and max version 1.
 * This sentinel is opaque to the endpoint and does not implement a protocol. */
static SkrVirtioGpuResult extra(void *p,uint32_t i,SkrVirtioGpuCapset *c)
{
    if(i<2) return info(p,i,c);
    assert(i==2);
    *c=(SkrVirtioGpuCapset){VIRTIO_GPU_CAPSET_VENUS,1,16};
    return SKR_VIRTIO_GPU_OK;
}
static SkrVirtioGpuResult only_id4(void *p,uint32_t i,SkrVirtioGpuCapset *c)
{
    assert(i==0);
    return extra(p,2,c);
}
static SkrVirtioGpuResult zero_max(void *p,uint32_t i,SkrVirtioGpuCapset *c)
{
    SkrVirtioGpuResult r=extra(p,i,c);
    if(i==2) c->max_version=0;
    return r;
}
static void init_checks(void)
{
    GpuFixture *f=calloc(1,sizeof *f);
    assert(f);
    Mock m={.fixture=f};
    SkrVirtioGpuBackend b=backend(&m);
    SkrVirtioGpuLimits l=skr_virtio_gpu_default_limits();
    b.num_capsets=1; b.capset_info=only_id4;
    assert(!skr_virtio_gpu_init(&f->gpu,&f->machine,&f->transport,b,l,1) && !f->gpu.state);
    b.num_capsets=3; b.capset_info=zero_max;
    assert(!skr_virtio_gpu_init(&f->gpu,&f->machine,&f->transport,b,l,1) && !f->gpu.state);
    b.capset_info=extra;
    assert(skr_virtio_gpu_init(&f->gpu,&f->machine,&f->transport,b,l,1) && f->gpu.state);
    teardown(f);
}
static SkrVirtioGpuResult query(void *p,uint32_t id,uint32_t version,uint8_t *b,size_t n)
{
    assert(id==VIRTIO_GPU_CAPSET_VENUS && version==1 && n==16);
    ++((Mock *)p)->capset_reads;
    memset(b,0x6d,n);
    return SKR_VIRTIO_GPU_OK;
}
static SkrVirtioGpuResult create_count(void *p,uint32_t id,const char *name,uint32_t length)
{
    ++contexts;
    return ctx_create(p,id,name,length);
}

static void denied(GpuFixture *f,Mock *m,uint8_t *cmd,size_t bytes,uint32_t want)
{
    uint8_t before[sizeof(*m)];
    memcpy(before,m,sizeof before);
    unsigned n=contexts;
    SkrVirtioGpuStats s=f->gpu.stats;
    gpu_prepare(f,0,cmd,bytes,80);
    assert(gpu_complete(f,0)==sizeof(struct virtio_gpu_ctrl_hdr));
    const uint8_t *response=f->ram+GPU_RESPONSE;
    assert(gpu_get(response,4)==want);
    for(size_t j=24;j<80;++j) assert(response[j]==0xa5);
    assert(!memcmp(before,m,sizeof before) && n==contexts && !f->gpu.failed);
    assert(f->gpu.stats.commands==s.commands+1 && f->gpu.stats.rejected==s.rejected+1);
    assert(!f->gpu.stats.backend_failures && s.fence_waits==f->gpu.stats.fence_waits);
    assert(s.copied_from_guest==f->gpu.stats.copied_from_guest && s.copied_to_guest==f->gpu.stats.copied_to_guest);
}

static void transport(GpuFixture *f)
{
    gpu_mmio(f,0x14,0); assert(gpu_mmio_read(f,0x10)==1); /* VIRGL */
    gpu_mmio(f,0x14,1); assert(gpu_mmio_read(f,0x10)==1); /* VERSION_1 */
    gpu_mmio(f,0xac,VIRTIO_GPU_SHM_ID_HOST_VISIBLE);
    assert(gpu_mmio_read(f,0xb0)==UINT32_MAX && gpu_mmio_read(f,0xb4)==UINT32_MAX);
    const unsigned masks[]={BLOB,CTX,BLOB|CTX};
    for(size_t i=0;i<3;++i) {
        gpu_mmio(f,0x70,0); gpu_mmio(f,0x70,1); gpu_mmio(f,0x70,3);
        gpu_mmio(f,0x24,1); gpu_mmio(f,0x20,1);
        gpu_mmio(f,0x24,0); gpu_mmio(f,0x20,1|masks[i]);
        gpu_mmio(f,0x70,11);
        assert(gpu_mmio_read(f,0x70)==3); /* FEATURES_OK was cleared. */
    }
    gpu_negotiate(f,1);
}

static void exercise(int add_id)
{
    Mock m={0};
    GpuFixture *f=calloc(1,sizeof *f);
    assert(f);
    m.fixture=f;
    SkrVirtioGpuBackend b=backend(&m);
    b.context_create=create_count;
    if(add_id) { b.num_capsets=3; b.capset_info=extra; b.capset=query; }
    contexts=0;
    gpu_fixture_init(f,b,skr_virtio_gpu_default_limits());
    transport(f);
    uint8_t cmd[128];
    assert(gpu_mmio_read(f,0x10c)==b.num_capsets);
    for(unsigned i=0;i<b.num_capsets;++i) {
        gpu_header(cmd,32,VIRTIO_GPU_CMD_GET_CAPSET_INFO,0);
        gpu_put(cmd+24,4,i);
        assert(gpu_send(f,cmd,32,40)==VIRTIO_GPU_RESP_OK_CAPSET_INFO);
        assert(gpu_get(f->ram+GPU_RESPONSE+24,4)==(i==2?4:i+1));
    }
    gpu_header(cmd,32,VIRTIO_GPU_CMD_GET_CAPSET,0);
    gpu_put(cmd+24,4,VIRTIO_GPU_CAPSET_VENUS);
    denied(f,&m,cmd,32,PARAM);
    gpu_put(cmd+28,4,1);
    if(add_id) {
        assert(gpu_send(f,cmd,32,40)==VIRTIO_GPU_RESP_OK_CAPSET && m.capset_reads==1);
        for(unsigned j=24;j<40;++j) assert(f->ram[GPU_RESPONSE+j]==0x6d);
    } else denied(f,&m,cmd,32,PARAM);

    gpu_header(cmd,sizeof(struct virtio_gpu_ctx_create),VIRTIO_GPU_CMD_CTX_CREATE,7);
    gpu_put(cmd+24,4,7); memcpy(cmd+32,"fixture",7);
    gpu_put(cmd+28,4,VIRTIO_GPU_CAPSET_VENUS);
    denied(f,&m,cmd,sizeof(struct virtio_gpu_ctx_create),PARAM);
    gpu_create_context(f,7);
    assert(contexts==1); /* Same ID with context_init=0 still works. */

    gpu_header(cmd,sizeof(struct virtio_gpu_resource_create_blob),VIRTIO_GPU_CMD_RESOURCE_CREATE_BLOB,7);
    gpu_put(cmd+24,4,3);
    gpu_put(cmd+28,4,VIRTIO_GPU_BLOB_MEM_HOST3D);
    gpu_put(cmd+32,4,VIRTIO_GPU_BLOB_FLAG_USE_MAPPABLE);
    gpu_put(cmd+40,8,1); gpu_put(cmd+48,8,4096);
    denied(f,&m,cmd,sizeof(struct virtio_gpu_resource_create_blob),UNKNOWN);

    /* ID 3 remains usable by the ordinary resource path. The following
     * independent opcode probes do not claim a successful blob lifecycle. */
    gpu_create_resource(f,3,0,64,16,64,1);
    assert(m.creates==1);
    gpu_header(cmd,sizeof(struct virtio_gpu_resource_map_blob),VIRTIO_GPU_CMD_RESOURCE_MAP_BLOB,0);
    gpu_put(cmd+24,4,3);
    denied(f,&m,cmd,sizeof(struct virtio_gpu_resource_map_blob),UNKNOWN);
    gpu_header(cmd,sizeof(struct virtio_gpu_resource_unmap_blob),VIRTIO_GPU_CMD_RESOURCE_UNMAP_BLOB,0);
    gpu_put(cmd+24,4,3);
    denied(f,&m,cmd,sizeof(struct virtio_gpu_resource_unmap_blob),UNKNOWN);
    gpu_header(cmd,sizeof(struct virtio_gpu_set_scanout_blob),VIRTIO_GPU_CMD_SET_SCANOUT_BLOB,0);
    gpu_put(cmd+32,4,4); gpu_put(cmd+36,4,4); gpu_put(cmd+44,4,3);
    gpu_put(cmd+48,4,4); gpu_put(cmd+52,4,4); gpu_put(cmd+56,4,1); gpu_put(cmd+64,4,16);
    denied(f,&m,cmd,sizeof(struct virtio_gpu_set_scanout_blob),UNKNOWN);

    gpu_header(cmd,36,VIRTIO_GPU_CMD_SUBMIT_3D,7);
    gpu_put(cmd+24,4,4); gpu_put(cmd+32,4,0x04030201);
    gpu_put(cmd+4,4,VIRTIO_GPU_FLAG_FENCE|VIRTIO_GPU_FLAG_INFO_RING_IDX);
    gpu_put(cmd+8,8,250); cmd[20]=1;
    denied(f,&m,cmd,36,PARAM);
    cmd[20]=0; denied(f,&m,cmd,36,PARAM);
    gpu_put(cmd+4,4,VIRTIO_GPU_FLAG_FENCE);
    cmd[20]=1; denied(f,&m,cmd,36,PARAM);
    cmd[20]=0;
    assert(gpu_send(f,cmd,36,24)==VIRTIO_GPU_RESP_OK_NODATA && m.submits==1);
    assert(gpu_get(f->ram+GPU_RESPONSE+8,8)==250 && m.finishes==3);
    assert(f->gpu.stats.rejected==(add_id?9u:10u));
    printf("\"%s\":{\"capsets\":%u,\"id4_reads\":%u,\"denied\":%u,\"legacy_submits\":%u}",
           add_id?"sentinel":"legacy",b.num_capsets,m.capset_reads,(unsigned)f->gpu.stats.rejected,m.submits);
    teardown(f);
}

int main(void)
{
    init_checks();
    printf("{");
    exercise(0);
    printf(",");
    exercise(1);
    printf(",\"id4_only_init\":false,\"id4_zero_max_init\":false,"
           "\"rejected_feature_masks\":[%u,%u,%u],\"host_visible_shm\":false,"
           "\"context_init_4\":%d,\"blob_opcodes\":%d,\"indexed_fence\":%d}\n",
           (unsigned)BLOB,(unsigned)CTX,(unsigned)(BLOB|CTX),PARAM,UNKNOWN,PARAM);
    return 0;
}
