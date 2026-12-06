/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include "../exoboot/core/trace.h"
int main(void)
{
    struct exo_trace t={0};
    unsigned char wire[EXO_TRACE_WIRE_HEADER+EXO_TRACE_CAP*EXO_TRACE_WIRE_RECORD];
    for(unsigned i=0;i<80;i++)
        if(exo_trace_append(&t,i*10,EXO_TRACE_HANDOFF,i))return 1;
    size_t len=exo_trace_export(&t,wire,sizeof wire);
    return !len || fwrite(wire,1,len,stdout)!=len;
}
