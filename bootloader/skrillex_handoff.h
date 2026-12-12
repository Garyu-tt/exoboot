/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_SKRILLEX_HANDOFF_H
#define EXOBOOT_SKRILLEX_HANDOFF_H
#include <stddef.h>
#include <string.h>

/* V1 byte ABI, no compiler struct layout or native endianness dependency.
 * The launcher linker must reserve this exact initialized trailer at EOF.
 * No fixed physical address or storage mutation is introduced. */
enum { SKR_HANDOFF_PATH_CAP = 128, SKR_HANDOFF_SIZE = 144 };
static const unsigned char skr_handoff_magic[12] = {
    'S','K','R','H','A','N','D','1', 1,0,0,0
};
static inline int skr_machine_path_ok(const char *path)
{
    const char prefix[] = "skrillex/machines/";
    if (!path || strncmp(path, prefix, sizeof prefix - 1)) return 0;
    const char *name = path + sizeof prefix - 1;
    size_t n = strlen(name);
    if (n <= 4 || n > 64 || strcmp(name + n - 4, ".ini")) return 0;
    for (size_t i=0; i<n-4; ++i) {
        char c=name[i];
        if (!((c>='a' && c<='z') || (c>='A' && c<='Z') ||
              (c>='0' && c<='9') || c=='_' || c=='-')) return 0;
    }
    return 1;
}
static inline int skr_handoff_patch(void *payload, size_t size, const char *machine)
{
    if (!payload || size <= SKR_HANDOFF_SIZE || !skr_machine_path_ok(machine)) return 0;
    /* Match the host packer: require raw launcher bytes, never a recognized
     * file container. This does not authenticate or identify raw ARM code. */
    const unsigned char *image = payload;
    size_t body_size = size - SKR_HANDOFF_SIZE;
    if ((body_size >= 4 && !memcmp(image, "\x7f" "ELF", 4)) ||
        (body_size >= 2 && !memcmp(image, "MZ", 2)) ||
        (body_size >= 20 && !memcmp(image + 16, "NRO0", 4)))
        return 0;
    size_t n = strlen(machine);
    if (n >= SKR_HANDOFF_PATH_CAP) return 0;
    unsigned char *end = (unsigned char *)payload + size - SKR_HANDOFF_SIZE;
    if (memcmp(end, skr_handoff_magic, sizeof skr_handoff_magic)) return 0;
    /* Length and path are initially zero; reject stale or unsupported slots. */
    for (size_t i=12; i<SKR_HANDOFF_SIZE; ++i)
        if (end[i]) return 0;
    end[12] = (unsigned char)n;
    memcpy(end+16, machine, n);
    return 1;
}
static inline const char *skr_handoff_read(const unsigned char *slot, size_t size)
{
    if (!slot || size != SKR_HANDOFF_SIZE ||
        memcmp(slot,skr_handoff_magic,sizeof skr_handoff_magic) ||
        slot[13] || slot[14] || slot[15]) return NULL;
    size_t n = slot[12];
    if (!n || n >= SKR_HANDOFF_PATH_CAP || slot[16+n] ||
        memchr(slot+16,0,n)) return NULL;
    for (size_t i=16+n; i<SKR_HANDOFF_SIZE; ++i)
        if (slot[i]) return NULL;
    const char *path=(const char *)(slot+16);
    return skr_machine_path_ok(path) ? path : NULL;
}
#endif
