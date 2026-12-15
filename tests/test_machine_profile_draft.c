/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../nyx/nyx_gui/frontend/registry/machine_profile_draft.h"
#define M "[exoboot-machine-draft-v1]\n"
#define A "arch=x86_64\n"
#define V "vcpus=1\n"
#define R "ram_mib=512\n"
int main(void)
{
    struct exo_machine_profile_draft d = {99, 99};
    const char *ok = M A V R;
    assert(exo_machine_profile_parse(ok, strlen(ok), &d) == EXO_MACHINE_DRAFT);
    assert(d.vcpus == 1 && d.ram_mib == 512);
    const char *crlf = "[exoboot-machine-draft-v1]\r\narch=x86_64\r\nvcpus=64\r\nram_mib=65536";
    assert(exo_machine_profile_parse(crlf, strlen(crlf), &d) == EXO_MACHINE_DRAFT);
    assert(d.vcpus == 64 && d.ram_mib == 65536);
    const char *bad[] = {
        M A V, M A R, M V R, M A V R V, M A A V R,
        M A "vcpus=0\n" R, M A "vcpus=65\n" R,
        M A V "ram_mib=65537\n", M A V "ram_mib=99999999999\n",
        M A "vcpus=01\n" R, M A "vcpus=-1\n" R,
        M A V R "gpu=auto\n", M "arch=arm64\n" V R,
        M A V R "[extra]\n", M A V "ram_mib=512\r",
        "[exoboot-machine-draft-v1]", M A V "ram_mib=0\n"
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        assert(exo_machine_profile_parse(bad[i], strlen(bad[i]), &d) == EXO_MACHINE_INVALID);
        assert(d.vcpus == 64 && d.ram_mib == 65536);
    }
    const char *legacy = "[machine]\nram=512\n";
    assert(exo_machine_profile_parse(legacy, strlen(legacy), &d) == EXO_MACHINE_OPAQUE);
    const char embedded[] = M A V "ram_mib=512\0\n";
    assert(exo_machine_profile_parse(embedded, sizeof embedded - 1, &d) == EXO_MACHINE_INVALID);
    char oversized[1025];
    memset(oversized, '\n', sizeof oversized);
    memcpy(oversized, ok, strlen(ok));
    assert(exo_machine_profile_parse(oversized, sizeof oversized, &d) == EXO_MACHINE_INVALID);
    puts("Machine profile draft: PASS");
    return 0;
}
