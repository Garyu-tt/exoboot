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
    e=(struct skr_entry){0};
    skr_entry_add(&e,"skrillex_machine","skrillex/machines/arch.ini");
    assert(skr_entry_route(&e)==SKR_INVALID);
    skr_entry_add(&e,"skrillex","1");
    assert(skr_entry_route(&e)==SKR_PAYLOAD);
    assert(!strcmp(skr_entry_payload(&e),"bootloader/payloads/skrillex/runtime.bin"));
    const char *machine = e.machine;
    unsigned char payload[32+SKR_HANDOFF_SIZE], original[sizeof payload];
    memset(payload,0xa5,32);
    memset(payload+32,0,SKR_HANDOFF_SIZE);
    memcpy(payload+32,skr_handoff_magic,sizeof skr_handoff_magic);
    memcpy(original,payload,sizeof payload);
    assert(!skr_handoff_patch(payload,sizeof payload,"skrillex/machines/../arch.ini"));
    assert(!memcmp(payload,original,sizeof payload));
    assert(!skr_handoff_patch(payload,SKR_HANDOFF_SIZE,machine));
    assert(!memcmp(payload,original,sizeof payload));
    assert(!skr_handoff_read(payload+32,SKR_HANDOFF_SIZE));
    assert(skr_handoff_patch(payload,sizeof payload,machine));
    assert(!memcmp(payload,original,32));
    assert(!strcmp(skr_handoff_read(payload+32,SKR_HANDOFF_SIZE),machine));
    memcpy(original,payload,sizeof payload);
    assert(!skr_handoff_patch(payload,sizeof payload,"skrillex/machines/windows.ini"));
    assert(!memcmp(payload,original,sizeof payload));
    payload[32+13]=1;
    assert(!skr_handoff_read(payload+32,SKR_HANDOFF_SIZE));
    memcpy(payload,original,sizeof payload);
    payload[sizeof payload-1]=1;
    assert(!skr_handoff_read(payload+32,SKR_HANDOFF_SIZE));
    e=(struct skr_entry){0};
    skr_entry_add(&e,"skrillex","1");
    skr_entry_add(&e,"skrillex_machine","skrillex/machines/a.ini");
    skr_entry_add(&e,"skrillex_machine","skrillex/machines/b.ini");
    assert(skr_entry_route(&e)==SKR_INVALID);
    puts("Skrillex entry routing and V1 handoff: PASS");
    return 0;
}
