/* SPDX-License-Identifier: GPL-2.0-only */
/* Host RAM, Nyx's 32-bit node ABI. Run the resulting ELF with qemu-arm.
 * arm-none-eabi-gcc -march=armv4t -marm -O2 -std=gnu11 -ffreestanding \
 *   -ffunction-sections -fdata-sections -Ibdk -nostdlib -Wl,--gc-sections,-e,_start \
 *   tests/exoboot_wlan_armv4t_start.S tests/exoboot_ld16_heap.c -o /tmp/ld16-heap
 */
#include <utils/types.h>
#include <memory_map.h>
#define EXO_LD16_RETAIN 1
static u8 arena[IPL_HEAP_SZ] __attribute__((aligned(64)));
#undef IPL_HEAP_START
#define IPL_HEAP_START ((uptr)arena)
void gfx_printf(const char *format, ...);
#include "../bdk/mem/heap.c"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)
int exo_test(void)
{
    _Static_assert(sizeof(hnode_t)==32, "Nyx heap node");
    const u32 h=sizeof(hnode_t), limit=IPL_HEAP_SZ-SZ_1M;
    heap_init(arena+h);
    CHECK(!heap_ld16_alloc(1)&&!_heap.first);
    heap_init(arena);
    CHECK(!heap_ld16_alloc(0)&&!heap_ld16_alloc(~0u));
    CHECK(!heap_ld16_alloc(limit-h+1)&&!_heap.first&&!_heap.last);

    /* Exact fit includes the header and the last partial alignment unit. */
    arena[limit]=0x5a;
    void *full=heap_ld16_alloc(limit-h-1);
    CHECK(full==arena+h&&_heap.first->size==limit-h);
    CHECK(!heap_ld16_alloc(1)&&!_heap.first->next&&arena[limit]==0x5a);
    free(full);
    CHECK(heap_ld16_alloc(limit-h)==full&&arena[limit]==0x5a);
    free(full);
    CHECK(heap_ld16_alloc(15129343)==full&&_heap.first->size==15129344);
    CHECK(_heap.first->next&&_heap.first->next->prev==_heap.first);
    free(full);
    CHECK(!_heap.first->next&&_heap.first->size==limit-h);

    /* A free head must remain untouched if a later node is malformed. */
    heap_init(arena);
    void *first=malloc(8*h), *second=malloc(2*h);
    hnode_t *a=_heap.first, *b=a->next;
    free(first);
    b->prev=NULL;
    CHECK(!heap_ld16_alloc(1)&&!a->used&&a->next==b);
    b->prev=a;
    b->used=7;
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    b->used=HEAP_USED_MAGIC;
    b->size=~(h-1u);
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    b->size=2*h+1;
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    b->size=2*h;
    b->next=a;
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    b->next=NULL;
    a->next=(hnode_t *)(arena+10*h);
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    a->next=NULL;
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    a->next=b;
    _heap.first=b;
    CHECK(!heap_ld16_alloc(1)&&!a->used);
    _heap.first=a;
    free(second);
    CHECK(_heap.last==b&&!a->next&&a->size==11*h);
    CHECK(heap_ld16_alloc(12*h)==arena+13*h);
    CHECK(a->next==(hnode_t *)(arena+12*h)&&a->next->prev==a);
    CHECK(arena[limit]==0x5a);
    return 0;
}
