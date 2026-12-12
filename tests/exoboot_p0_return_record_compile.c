/* SPDX-License-Identifier: GPL-2.0-only */
/* Freestanding object only; never linked into firmware. */
#include "../exoboot/core/p0_return_record.h"
int probe_p0_record_read(const uint8_t *in, size_t len, struct exo_p0_return_record *out)
{
    return exo_p0_return_record_read(in,len,out);
}
int probe_p0_record_write(uint8_t *out, size_t len, struct exo_p0_return_record record)
{
    return exo_p0_return_record_write(out,len,record);
}
