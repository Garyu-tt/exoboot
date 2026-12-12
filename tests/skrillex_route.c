/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../bootloader/skrillex_route.h"
/* Exercise the unchanged native routing baseline without invoking firmware. */
static void check_native_entry_controls(void)
{
    static const struct {
        const char *key, *value;
    } native[] = {
        {"payload", "bootloader/payloads/legacy.bin"},
        {"fss0", "atmosphere/package3"},
        {"emummcforce", "1"},
        {"l4t", "1"},
        {"boot_prefixes", "switchroot/"},
        {"stock", "1"},
        {"kip1", "atmosphere/kips/*"},
    };
    for (unsigned i = 0; i < sizeof native / sizeof native[0]; ++i) {
        for (unsigned mode = 0; mode < 3; ++mode) {
            struct skr_entry entry = {0};
            if (mode == 1) skr_entry_add(&entry, "skrillex", "0");
            skr_entry_add(&entry, "id", "native-control");
            skr_entry_add(&entry, native[i].key, native[i].value);
            if (mode == 2) skr_entry_add(&entry, "skrillex", "0");
            assert(skr_entry_route(&entry) == SKR_NATIVE);
        }
        for (unsigned mode_first = 0; mode_first < 2; ++mode_first) {
            struct skr_entry entry = {0};
            if (mode_first) skr_entry_add(&entry, "skrillex", "1");
            skr_entry_add(&entry, "skrillex_machine", "skrillex/machines/arch.ini");
            skr_entry_add(&entry, native[i].key, native[i].value);
            if (!mode_first) skr_entry_add(&entry, "skrillex", "1");
            assert(skr_entry_route(&entry) == SKR_INVALID);
        }
    }
    puts("Skrillex disabled-route and mixed-native controls: 35 PASS");
}

int main(void)
{
    check_native_entry_controls();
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
    const struct {
        size_t offset, length;
        const char *marker;
    } formats[] = {{0, 4, "\x7f" "ELF"}, {0, 2, "MZ"}, {16, 4, "NRO0"}};
    for (unsigned i = 0; i < sizeof formats / sizeof formats[0]; ++i) {
        unsigned char tagged[sizeof payload], before[sizeof payload];
        memcpy(tagged, original, sizeof tagged);
        memcpy(tagged + formats[i].offset, formats[i].marker, formats[i].length);
        memcpy(before, tagged, sizeof before);
        assert(!skr_handoff_patch(tagged, sizeof tagged, machine));
        assert(!memcmp(tagged, before, sizeof tagged));
    }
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
