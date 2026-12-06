/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_PLATFORM_H
#define EXO_PLATFORM_H
#include <stdint.h>
#include <stddef.h>
/* Host-independent capability contract, not device emulation.
 * Names are internal to Exoboot; do not serialize as Skrillex machine INI. */
enum exo_profile { EXO_PROFILE_NATIVE=0, EXO_PROFILE_X64_PC=1, EXO_PROFILE_ARM64=2 };
enum exo_capability {
    EXO_CAP_CPU_X64=1u<<0, EXO_CAP_CPU_ARM64=1u<<1,
    EXO_CAP_MMU=1u<<2, EXO_CAP_IRQ_X86=1u<<3, EXO_CAP_IRQ_ARM=1u<<4,
    EXO_CAP_TIMER=1u<<5, EXO_CAP_UEFI_X64=1u<<6, EXO_CAP_UEFI_ARM64=1u<<7,
    EXO_CAP_ACPI=1u<<8, EXO_CAP_PSCI=1u<<9, EXO_CAP_PCI=1u<<10,
    EXO_CAP_STORAGE_AHCI=1u<<11, EXO_CAP_STORAGE_NVME=1u<<12,
    EXO_CAP_OPTICAL=1u<<13, EXO_CAP_GOP=1u<<14, EXO_CAP_USB_HID=1u<<15,
    EXO_CAP_NETWORK=1u<<16, EXO_CAP_AUDIO=1u<<17,
    EXO_CAP_ACCEL_GPU=1u<<18, EXO_CAP_STORAGE_VIRTIO=1u<<19
};
enum exo_boot_medium { EXO_MEDIUM_DISK=1, EXO_MEDIUM_ISO=2 };
enum exo_platform_result { EXO_PLATFORM_OK=0, EXO_PLATFORM_INVALID=-1,
    EXO_PLATFORM_UNAVAILABLE=-2 };
struct exo_platform_request {
    enum exo_profile profile;
    enum exo_boot_medium medium;
    unsigned skrillex_enabled;
    unsigned vcpus;
    uint64_t ram_bytes;
};
struct exo_platform_host {
    uint32_t verified_caps;
    unsigned max_vcpus;
    uint64_t ram_budget;
};
struct exo_platform_report {
    uint32_t missing_all;
    uint32_t missing_storage_any;
    unsigned insufficient_cpu,insufficient_ram;
};
#define EXO_PC_REQUIRED (EXO_CAP_CPU_X64|EXO_CAP_MMU|EXO_CAP_IRQ_X86|EXO_CAP_TIMER|EXO_CAP_UEFI_X64|EXO_CAP_ACPI|EXO_CAP_PCI|EXO_CAP_GOP|EXO_CAP_USB_HID)
#define EXO_ARM_REQUIRED (EXO_CAP_CPU_ARM64|EXO_CAP_MMU|EXO_CAP_IRQ_ARM|EXO_CAP_TIMER|EXO_CAP_UEFI_ARM64|EXO_CAP_PSCI|EXO_CAP_GOP|EXO_CAP_USB_HID)
#define EXO_PC_STORAGE (EXO_CAP_STORAGE_AHCI|EXO_CAP_STORAGE_NVME)
#define EXO_ARM_STORAGE (EXO_CAP_STORAGE_AHCI|EXO_CAP_STORAGE_NVME|EXO_CAP_STORAGE_VIRTIO)
/* Conservative proposed baseline, not an OS compatibility guarantee.
 * Native route is independent of virtual-host inventory; do not impose
 * guest requirements on existing Hekate profiles. Caps represent verified
 * usable services, not physical hardware or aspirational feature flags.
 * Budgets are after host reservations; caller owns policy/board checks. */
static inline int exo_platform_check(const struct exo_platform_request *q,
    const struct exo_platform_host *h,struct exo_platform_report *out)
{
    if(!q||!out||q->skrillex_enabled>1)return EXO_PLATFORM_INVALID;
    struct exo_platform_report next={0};
    if(q->profile==EXO_PROFILE_NATIVE){
        if(q->skrillex_enabled)return EXO_PLATFORM_INVALID;
        *out=next;return EXO_PLATFORM_OK;
    }
    if(!h||!q->skrillex_enabled||!q->vcpus||!q->ram_bytes||
        (q->medium!=EXO_MEDIUM_DISK&&q->medium!=EXO_MEDIUM_ISO))
        return EXO_PLATFORM_INVALID;
    uint32_t required,storage;
    switch(q->profile){
    case EXO_PROFILE_X64_PC:required=EXO_PC_REQUIRED;storage=EXO_PC_STORAGE;break;
    case EXO_PROFILE_ARM64:required=EXO_ARM_REQUIRED;storage=EXO_ARM_STORAGE;break;
    default:return EXO_PLATFORM_INVALID;
    }
    if(q->medium==EXO_MEDIUM_ISO)required|=EXO_CAP_OPTICAL;
    next.missing_all=required&~h->verified_caps;
    if(!(storage&h->verified_caps))next.missing_storage_any=storage;
    next.insufficient_cpu=q->vcpus>h->max_vcpus;
    next.insufficient_ram=q->ram_bytes>h->ram_budget;
    *out=next;
    return (next.missing_all||next.missing_storage_any||next.insufficient_cpu||
        next.insufficient_ram)?EXO_PLATFORM_UNAVAILABLE:EXO_PLATFORM_OK;
}
#endif
