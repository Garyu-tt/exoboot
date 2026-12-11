/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_INPUT_ORIGIN_H
#define EXO_INPUT_ORIGIN_H
/* Diagnostic attribution of sampled press/release, not authorization.
 * One tracker per LVGL input device. No coordinates, key values or logs.
 * A source change or uncertain sample during a press taints the gesture. */
enum io_origin { IO_UNKNOWN, IO_TOUCH, IO_PHYSICAL_PAD, IO_REMOTE_PAD, IO_REMOTE_POINTER };
struct io_gesture { enum io_origin origin,released; unsigned down,neutral; };
static inline enum io_origin io_sample(struct io_gesture *g,enum io_origin source,unsigned pressed)
{
    if(!g)return IO_UNKNOWN;
    if(source<IO_TOUCH||source>IO_REMOTE_POINTER)source=IO_UNKNOWN;
    g->released=IO_UNKNOWN;
    if(pressed){
        if(!g->down)g->origin=g->neutral?source:IO_UNKNOWN;
        else if(g->origin!=source)g->origin=IO_UNKNOWN;
        g->down=1;g->neutral=0;
    }else{
        if(g->down&&g->origin==source)g->released=source;
        g->origin=IO_UNKNOWN;g->down=0;g->neutral=source!=IO_UNKNOWN;
    }
    return g->released;
}
static inline const char *io_label(enum io_origin origin)
{
    switch(origin){
    case IO_TOUCH:return "Local touchscreen";
    case IO_PHYSICAL_PAD:return "Physical controller";
    case IO_REMOTE_PAD:return "Remote virtual controller";
    case IO_REMOTE_POINTER:return "Remote pointer";
    default:return "Unknown / mixed / no complete gesture";
    }
}
#endif
