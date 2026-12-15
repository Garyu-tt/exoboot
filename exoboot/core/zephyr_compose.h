/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_ZEPHYR_COMPOSE_H
#define EXO_ZEPHYR_COMPOSE_H
#include "zephyr_runtime.h"
#include "iris_compose.h"

/* Compatibility adapter: policy and drawer geometry belong to ZEPHYR;
 * IRIS sees only independent image layers. */
#define EXO_ZCOMP_MAX_DIM EXO_IRIS_MAX_DIM
#define exo_zcomp_view exo_iris_view
#define exo_zcomp_span exo_iris_span
#define exo_zcomp_overlap exo_iris_overlap
static inline int exo_zcomp_frame(const struct exo_zr *r,
    const struct exo_zcomp_view *guest,const struct exo_zcomp_view *overlay,
    unsigned char *output,size_t capacity,size_t stride)
{
    if(!r||!r->enabled||!guest||
       (r->context!=EXO_ZCTX_GUEST&&r->context!=EXO_ZCTX_NATIVE_OS))return -1;
    struct exo_zs_rect rect=exo_zs_overlay_rect(guest->width,guest->height);
    if(!rect.width||r->rect.x!=rect.x||r->rect.y!=rect.y||
       r->rect.width!=rect.width||r->rect.height!=rect.height)return -1;
    if(!r->visible)return exo_iris_frame(guest,NULL,0,output,capacity,stride);
    if(!overlay||overlay->width!=rect.width||overlay->height!=rect.height)return -1;
    struct exo_iris_layer layer={*overlay,rect.x,rect.y};
    return exo_iris_frame(guest,&layer,1,output,capacity,stride);
}
#endif
