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
    unsigned edits = 0;
    for (unsigned cpu = 1; cpu <= 64; ++cpu) {
        struct exo_machine_profile_draft e = {cpu, 512};
        assert(exo_machine_draft_adjust(&e, EXO_MACHINE_CPU_UP) == (cpu < 64));
        assert(e.vcpus == (cpu < 64 ? cpu + 1 : cpu) && e.ram_mib == 512);
        e.vcpus = cpu;
        assert(exo_machine_draft_adjust(&e, EXO_MACHINE_CPU_DOWN) == (cpu > 1));
        assert(e.vcpus == (cpu > 1 ? cpu - 1 : cpu) && e.ram_mib == 512);
        edits += 2;
    }
    for (unsigned ram = 1; ram <= 65536; ++ram) {
        struct exo_machine_profile_draft e = {1, ram};
        assert(exo_machine_draft_adjust(&e, EXO_MACHINE_RAM_UP) == (ram < 65536));
        assert(e.vcpus == 1 && e.ram_mib == (ram <= 65408 ? ram + 128 : 65536));
        e.ram_mib = ram;
        assert(exo_machine_draft_adjust(&e, EXO_MACHINE_RAM_DOWN) == (ram > 1));
        assert(e.vcpus == 1 && e.ram_mib == (ram > 128 ? ram - 128 : 1));
        edits += 2;
    }
    struct exo_machine_profile_draft bad_draft = {0, 512};
    assert(!exo_machine_draft_adjust(&bad_draft, EXO_MACHINE_CPU_UP));
    assert(bad_draft.vcpus == 0 && bad_draft.ram_mib == 512);
    assert(!exo_machine_draft_adjust(NULL, EXO_MACHINE_CPU_UP));
    assert(!exo_machine_draft_adjust(&d, (enum exo_machine_edit_action)99));
    printf("Machine profile draft: PASS; %u edit boundaries\n", edits);
    return 0;
}
