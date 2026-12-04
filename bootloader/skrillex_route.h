/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_ROUTE_H
#define EXOBOOT_SKRILLEX_ROUTE_H
#include <string.h>
#include "skrillex_handoff.h"

enum skr_route { SKR_NATIVE, SKR_PAYLOAD, SKR_INVALID };
struct skr_entry {
    const char *path, *machine;
    unsigned mode_seen, path_seen, machine_seen, enabled, invalid, other;
};
static inline int skr_payload_path_ok(const char *path)
{
    const char prefix[] = "bootloader/payloads/skrillex/";
    if (!path || strncmp(path, prefix, sizeof(prefix) - 1)) return 0;
    const char *name = path + sizeof(prefix) - 1;
    size_t n = strlen(name);
    if (n <= 4 || n > 64 || strcmp(name + n - 4, ".bin")) return 0;
    for (size_t i = 0; i < n - 4; ++i) {
        char c = name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return 0;
    }
    return 1;
}
static inline void skr_entry_add(struct skr_entry *entry, const char *key, const char *val)
{
    if (!strcmp(key, "skrillex")) {
        if (entry->mode_seen++ || (strcmp(val, "0") && strcmp(val, "1")))
            entry->invalid = 1;
        entry->enabled = !strcmp(val, "1");
    } else if (!strcmp(key, "skrillex_payload")) {
        if (entry->path_seen++) entry->invalid = 1;
        entry->path = val;
    } else if (!strcmp(key, "skrillex_machine")) {
        if (entry->machine_seen++) entry->invalid = 1;
        entry->machine = val;
    } else if (strcmp(key, "id") && strcmp(key, "icon") && strcmp(key, "logopath")) {
        entry->other = 1;
    }
}
static inline enum skr_route skr_entry_route(const struct skr_entry *entry)
{
    if (entry->invalid) return SKR_INVALID;
    if (!entry->enabled) return (entry->path_seen || entry->machine_seen) ? SKR_INVALID : SKR_NATIVE;
    if (entry->other || (entry->path_seen && !skr_payload_path_ok(entry->path)) ||
        (entry->machine_seen && !skr_machine_path_ok(entry->machine)) ||
        (!entry->path_seen && !entry->machine_seen)) return SKR_INVALID;
    return SKR_PAYLOAD;
}
static inline const char *skr_entry_payload(const struct skr_entry *entry)
{
    return entry->path_seen ? entry->path : "bootloader/payloads/skrillex/runtime.bin";
}
#endif
