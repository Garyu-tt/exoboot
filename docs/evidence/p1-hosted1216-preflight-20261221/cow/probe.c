/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Synthetic zero base and anonymous COW only. No disk image arguments. */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include "replay_compressed_disk.h"
#include "skrillex/virtio_block.h"
#include "linux_direct_sha256.h"

#define CHECK(x) do { if (!(x)) { fprintf(stderr,"failed at line %d errno=%d\n",__LINE__,errno); exit(1); } } while (0)
#define CHUNK 65536u
#define BLOCKS 49152u
#define MIB UINT64_C(1048576)
static int base_fd=-1, cow_fd=-1;
static int refused;
static size_t submitted;
static unsigned callbacks;

int __real_open64(const char *, int, ...);
/* Keep real O_PATH-like pin/reopen handling for the generated descriptors.
   This fixture does not test path safety, locking contention or a real mount. */
int __wrap_open64(const char *path, int flags, ...) {
    if (!strcmp(path, "synthetic-base")) {
        CHECK(flags & O_PATH);
        return dup(base_fd);
    }
    if (!strcmp(path, "synthetic-cow")) {
        if (flags & O_PATH) {
            if (cow_fd == -1) { errno=ENOENT; return -1; }
            return dup(cow_fd);
        }
        CHECK((flags & O_CREAT) && (flags & O_EXCL) && cow_fd == -1);
        cow_fd=memfd_create("cow-test",MFD_CLOEXEC);
        CHECK(cow_fd >= 0);
        char name[64];
        snprintf(name,sizeof name,"/proc/self/fd/%d",cow_fd);
        return __real_open64(name,O_RDWR|O_CLOEXEC);
    }
    CHECK(!strncmp(path,"/proc/self/fd/",14) && !(flags & O_CREAT));
    return __real_open64(path,flags);
}
int __wrap___open64_2(const char *path,int flags) {
    CHECK(!(flags & O_CREAT));
    return __wrap_open64(path,flags);
}

static void put(uint8_t *p, uint64_t v, int bytes) {
    for (int i=0;i<bytes;i++) p[i]=(uint8_t)(v>>(i*8));
}
static void digest(const uint8_t *p, size_t n, uint8_t *out) {
    uint32_t d[8];
    sha256(p,n,d);
    for (int i=0;i<32;i++) out[i]=(uint8_t)(d[i/4] >> (24-8*(i%4)));
}
static void base(void) {
    uint8_t h[160]={0}, zeros[CHUNK]={0};
    const size_t size=BLOCKS*48;
    uint8_t *index=calloc(1,size);
    CHECK(index);
    put(index+12,CHUNK,4);
    digest(zeros,CHUNK,index+16);
    for (unsigned i=1;i<BLOCKS;i++) memcpy(index+48*i,index,48);
    memcpy(h,"SKRZBLK1",8); put(h+8,1,4); put(h+12,160,4); put(h+16,CHUNK,4);
    put(h+24,UINT64_C(3)*1024*MIB,8); put(h+32,BLOCKS,8); put(h+40,size,8);
    put(h+48,160+size,8); put(h+56,160+size,8);
    /* Original-image identity here is a synthetic label, not a real disk digest. */
    digest(index,size,h+96); digest(h,128,h+128);
    base_fd=memfd_create("zero-index",MFD_CLOEXEC);
    CHECK(base_fd>=0 && write(base_fd,h,sizeof h)==sizeof h);
    CHECK(write(base_fd,index,size)==(ssize_t)size);
    free(index);
}
static size_t get(void *d, uint64_t at, uint8_t *p, size_t n) {
    return replay_compressed_disk_read(d,at,p,n);
}
static size_t send_bytes(void *d, uint64_t at, const uint8_t *p, size_t n) {
    callbacks++;
    size_t r=replay_compressed_disk_write(d,at,p,n);
    if (r<n) { CHECK(r==0 && errno==ENOSPC); refused++; }
    submitted+=r;
    return r;
}
static int flush(void *d) { return replay_compressed_disk_flush(d); }

static void request(ReplayCompressedDisk *d,int wb,int split,uint8_t pattern,int expected) {
    SkrVirtioBlock block;
    SkrVirtioBlockIo io={d,get,send_bytes,flush};
    CHECK(skr_virtio_block_init_io(&block,io,UINT64_C(3)*1024*MIB));
    uint8_t header[16]={1}, data[1024], status=0xff;
    put(header+8,127,8); /* The second sector starts in a new 64 KiB chunk. */
    memset(data,pattern,sizeof data);
    SkrVirtioSplitSegment s[4]={
        {.readable=header,.length=16},
        {.readable=data,.length=split?512:1024},
        {.readable=data+512,.length=512},
        {.writable=&status,.length=1,.device_writable=1}
    };
    if (!split) s[2]=s[3];
    uint32_t used=99;
    submitted=callbacks=refused=0;
    CHECK((wb?skr_virtio_block_request_writeback:skr_virtio_block_request)
          (&block,s,split?4:3,&used)==SKR_VIRTIO_SPLIT_COMPLETE);
    CHECK(status==1 && used==1 && refused==1);
    CHECK(callbacks==(split?2u:1u) && submitted==(split?512u:0u));
    uint8_t check[1024];
    CHECK(get(d,CHUNK-512,check,sizeof check)==sizeof check);
    for (int i=0;i<1024;i++) CHECK(check[i]==(i<512?expected:0));
}

static ReplayCompressedDisk *attach(uint64_t cap) {
    int fd=-1;
    uint64_t logical=0;
    ReplayCompressedDisk *d=replay_compressed_disk_open("synthetic-base","synthetic-cow",cap,&logical,&fd);
    CHECK(d && logical==UINT64_C(3)*1024*MIB && fd>=0);
    return d;
}
static void exercise(unsigned mib) {
    const uint64_t cap=mib*MIB, slots=16u*mib-7;
    int fd=-1;
    uint64_t logical=0;
    ReplayCompressedDisk *d=attach(cap);
    ReplayCompressedDiskInfo info={0};
    replay_compressed_disk_info(d,&info);
    CHECK(info.slot_count==slots && info.overlay_limit==cap && info.overlay_bytes==cap-53248);
    CHECK(info.dirty_chunks==0 && info.generation==1);
    uint8_t sector[512];
    memset(sector,0x21,sizeof sector);
    /* Fill every slot with one sector per fresh chunk, leaving chunk 1 untouched. */
    for (uint64_t i=0;i<slots;i++) {
        uint64_t at=i?(i+1)*CHUNK:CHUNK-512;
        CHECK(replay_compressed_disk_write(d,at,sector,sizeof sector)==sizeof sector);
    }
    CHECK(flush(d));
    replay_compressed_disk_info(d,&info);
    CHECK(info.dirty_chunks==slots && info.generation==2);
    request(d,0,0,0x41,0x21);
    request(d,0,1,0x42,0x42);
    request(d,1,0,0x43,0x42);
    request(d,1,1,0x44,0x44);
    CHECK(replay_compressed_disk_write(d,CHUNK,sector,512)==0 && errno==ENOSPC);
    CHECK(replay_compressed_disk_write(d,0,sector,512)==512);
    CHECK(flush(d) && replay_compressed_disk_close(d));
    CHECK(!replay_compressed_disk_open("synthetic-base","synthetic-cow",cap+MIB,&logical,&fd));
    d=attach(cap);
    replay_compressed_disk_info(d,&info);
    CHECK(info.dirty_chunks==slots && info.generation==2);
    uint8_t check[1024];
    CHECK(get(d,CHUNK-512,check,sizeof check)==sizeof check);
    for (int i=0;i<1024;i++) CHECK(check[i]==(i<512?0x44:0));
    CHECK(flush(d) && replay_compressed_disk_close(d));
    CHECK(close(cow_fd)==0); cow_fd=-1;
    printf("%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",4,0,512,2\n",
           mib,slots,info.overlay_bytes,slots*512);
}
int main(void) {
    base();
    puts("cap_mib,slots,file_bytes,sparse_write_bytes,ioerr_requests,one_segment_changed,split_changed,generation");
    const unsigned caps[]={1,64,80,96,112,128};
    for (size_t i=0;i<sizeof caps/sizeof caps[0];i++) exercise(caps[i]);
    CHECK(close(base_fd)==0);
    return 0;
}
