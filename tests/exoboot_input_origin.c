/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../nyx/nyx_gui/frontend/widgets/input_origin.h"
int main(void)
{
    unsigned cases=0;
    for(unsigned neutral=0;neutral<2;neutral++)
    for(unsigned first=0;first<6;first++)
    for(unsigned middle=0;middle<6;middle++)
    for(unsigned last=0;last<6;last++){
        struct io_gesture g={0};
        if(neutral)assert(io_sample(&g,IO_TOUCH,0)==IO_UNKNOWN);
        assert(io_sample(&g,(enum io_origin)first,1)==IO_UNKNOWN);
        assert(io_sample(&g,(enum io_origin)middle,1)==IO_UNKNOWN);
        unsigned expected=neutral&&first>=1&&first<=4&&first==middle&&first==last?first:0;
        assert(io_sample(&g,(enum io_origin)last,0)==(enum io_origin)expected);
        assert(io_sample(&g,(enum io_origin)last,0)==IO_UNKNOWN);
        cases++;
    }
    struct io_gesture a={0},b={0};
    io_sample(&a,IO_PHYSICAL_PAD,0);io_sample(&b,IO_REMOTE_POINTER,0);
    io_sample(&a,IO_PHYSICAL_PAD,1);io_sample(&b,IO_REMOTE_POINTER,1);
    assert(io_sample(&a,IO_PHYSICAL_PAD,0)==IO_PHYSICAL_PAD);
    assert(io_sample(&b,IO_REMOTE_POINTER,0)==IO_REMOTE_POINTER);
    assert(io_sample(&a,IO_PHYSICAL_PAD,0)==IO_UNKNOWN);cases++;
    printf("Input origin: %u cases PASS\n",cases);
}
