/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_SCROLL_MATH_H
#define EXO_SCROLL_MATH_H
#include <stdint.h>

/* All coordinates are page-relative. Retain the original grab point on
 * the thumb; a press outside it centers the thumb at the pointer. */
static inline int exo_scroll_grab(int pointer, int thumb_top, int thumb_size)
{
    if (thumb_size <= 0) return 0;
    if (pointer >= thumb_top && pointer - thumb_top < thumb_size)
        return pointer - thumb_top;
    return thumb_size / 2;
}
static inline int exo_scroll_offset(int pointer, int grab, int track_top,
                                    int track_size, int thumb_size, int range)
{
    if (range <= 0 || thumb_size <= 0 || track_size <= thumb_size) return 0;
    int travel = track_size - thumb_size;
    int64_t pos = (int64_t)pointer - grab - track_top;
    if (pos <= 0) return 0;
    if (pos >= travel) return range;
    return (int)((pos * range + travel / 2) / travel);
}
/* Reveal an item with minimum movement, clamped to content bounds.
 * Coordinates are content-relative and bottom is exclusive. */
static inline int exo_scroll_reveal(int offset, int viewport, int content,
                                    int top, int bottom)
{
    if (viewport <= 0 || content <= viewport) return 0;
    int range = content - viewport;
    if (offset < 0) offset = 0;
    if (offset > range) offset = range;
    if (top < 0 || bottom <= top || bottom > content) return offset;
    if (bottom - top > viewport || top < offset) offset = top;
    else if (bottom > offset + viewport) offset = bottom - viewport;
    return offset > range ? range : offset;
}
#endif
