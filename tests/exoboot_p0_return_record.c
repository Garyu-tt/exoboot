/* SPDX-License-Identifier: GPL-2.0-only */
#include <stdio.h>
#include <string.h>
#include "../exoboot/core/p0_return_record.h"
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"line %d\n",__LINE__); return 1; } } while (0)

int main(void)
{
    uint8_t wire[EXO_P0_RETURN_RECORD_BYTES];
    const uint8_t golden[] = {
        0x50,0x30,0x52,0x4d,1,3,0,0,
        8,7,6,5,4,3,2,1, 0x18,0x17,0x16,0x15,0x14,0x13,0x12,0x11,
        0x28,0x27,0x26,0x25,0x24,0x23,0x22,0x21, 0x38,0x37,0x36,0x35,0x34,0x33,0x32,0x31
    };
    const struct exo_p0_identity id = {UINT64_C(0x0102030405060708),
                                      UINT64_C(0x1112131415161718),
                                      UINT64_C(0x2122232425262728)};
    struct exo_p0_return_record r = {{id, EXO_P0_PEER_COMPLETED},UINT64_C(0x3132333435363738)}, out;
    CHECK(exo_p0_return_record_write(wire,sizeof wire,r) && !memcmp(wire,golden,sizeof wire));
    CHECK(exo_p0_return_record_read(wire,sizeof wire,&out) && out.observation.identity.launch==id.launch &&
          out.observation.identity.reservation==id.reservation && out.observation.identity.generation==id.generation &&
          out.observation.phase==EXO_P0_PEER_COMPLETED && out.value==r.value);
    CHECK(!exo_p0_return_record_read(wire,sizeof wire-1,&out));
    CHECK(!exo_p0_return_record_read(wire,sizeof wire+1,&out));
    CHECK(!exo_p0_return_record_read(NULL,sizeof wire,&out));
    CHECK(!exo_p0_return_record_read(wire,sizeof wire,NULL));
    const unsigned reserved[] = {0,1,2,3,4,6,7};
    for (size_t i=0; i<sizeof reserved/sizeof reserved[0]; ++i) {
        unsigned off=reserved[i];
        wire[off]^=1;
        CHECK(!exo_p0_return_record_read(wire,sizeof wire,&out) && out.value==r.value);
        wire[off]^=1;
    }
    wire[5]=9;
    CHECK(!exo_p0_return_record_read(wire,sizeof wire,&out) && out.value==r.value);
    wire[5]=2;
    CHECK(!exo_p0_return_record_read(wire,sizeof wire,&out) && out.value==r.value);
    r.observation.phase=EXO_P0_PEER_READY;
    CHECK(!exo_p0_return_record_write(wire,sizeof wire,r) && wire[5]==2 && wire[32]==0x38);
    r.value=0;
    struct exo_p0_ack ack={0};
    CHECK(exo_p0_ack_start(&ack,id,0,8));
    CHECK(exo_p0_return_record_write(wire,sizeof wire,r));
    CHECK(exo_p0_return_record_read(wire,sizeof wire,&out));
    CHECK(exo_p0_ack_poll(&ack,&out.observation,1)==EXO_P0_READY_SEEN);
    r.observation.phase=EXO_P0_PEER_COMPLETED;
    r.observation.identity.generation++;
    CHECK(exo_p0_return_record_write(wire,sizeof wire,r));
    CHECK(exo_p0_return_record_read(wire,sizeof wire,&out));
    CHECK(exo_p0_ack_poll(&ack,&out.observation,2)==EXO_P0_REFUSED);
    puts("P0 return record: exact bytes, strict fields and stale-generation refusal passed");
    return 0;
}
