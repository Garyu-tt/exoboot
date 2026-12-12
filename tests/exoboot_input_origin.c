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
    for(unsigned source=IO_TOUCH;source<=IO_REMOTE_POINTER;source++)
    for(unsigned before=0;before<2;before++)
    for(unsigned during=0;during<2;during++)
    for(unsigned after=0;after<2;after++)
    for(unsigned native=0;native<2;native++){
        struct io_context c={0};uint32_t serial=1;
        io_context_sample(&c,serial,(enum io_origin)source,0);
        serial+=before;
        io_context_sample(&c,serial,(enum io_origin)source,1);
        serial+=during;
        io_context_sample(&c,serial,(enum io_origin)source,0);
        serial+=after;
        enum io_origin expected=!before&&!during&&!after&&native?(enum io_origin)source:IO_UNKNOWN;
        assert(io_context_take(&c,serial,native)==expected);
        assert(io_context_take(&c,serial,native)==IO_UNKNOWN);cases++;
    }
    printf("Input origin: %u cases PASS\n",cases);
}
