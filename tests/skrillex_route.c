/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bootloader/skrillex_route.h"
int main(void)
{
    struct skr_entry e = {0};
    skr_entry_add(&e,"payload","bootloader/payloads/legacy.bin");
    assert(skr_entry_route(&e)==SKR_NATIVE);
    skr_entry_add(&e,"skrillex","0");
    assert(skr_entry_route(&e)==SKR_NATIVE);
    e=(struct skr_entry){0};
    skr_entry_add(&e,"skrillex","1");
    assert(skr_entry_route(&e)==SKR_INVALID);
    skr_entry_add(&e,"skrillex_payload","bootloader/payloads/skrillex/arch.bin");
    assert(skr_entry_route(&e)==SKR_PAYLOAD);
    skr_entry_add(&e,"id","arch");
    assert(skr_entry_route(&e)==SKR_PAYLOAD);
    skr_entry_add(&e,"l4t","1");
    assert(skr_entry_route(&e)==SKR_INVALID);
    const char *bad[]={"", "../arch.bin","bootloader/payloads/skrillex/../arch.bin",
        "bootloader/payloads/skrillex/arch.bin/extra","bootloader/payloads/skrillex/arch.elf"};
    for (unsigned i=0;i<sizeof bad/sizeof bad[0];++i) {
        e=(struct skr_entry){0};
        skr_entry_add(&e,"skrillex_payload",bad[i]);
        skr_entry_add(&e,"skrillex","1");
        assert(skr_entry_route(&e)==SKR_INVALID);
    }
    e=(struct skr_entry){0};
    skr_entry_add(&e,"skrillex","2");
    assert(skr_entry_route(&e)==SKR_INVALID);
    e=(struct skr_entry){0};
    skr_entry_add(&e,"skrillex","0");
    skr_entry_add(&e,"skrillex","1");
    assert(skr_entry_route(&e)==SKR_INVALID);
    e=(struct skr_entry){0};
    skr_entry_add(&e,"skrillex_payload","bootloader/payloads/skrillex/arch.bin");
    assert(skr_entry_route(&e)==SKR_INVALID);
    puts("Skrillex entry routing: PASS");
    return 0;
}
