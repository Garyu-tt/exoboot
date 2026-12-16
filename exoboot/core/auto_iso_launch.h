/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_AUTO_ISO_LAUNCH_H
#define EXO_AUTO_ISO_LAUNCH_H

/* Provider observations, not filename guesses. A future machine-media
 * provider must produce these only after bounded format and architecture
 * checks. This contract performs no I/O and cannot write a disk or profile. */
enum exo_boot_media_state {
    EXO_BOOT_MEDIA_ABSENT,
    EXO_BOOT_MEDIA_EMPTY,
    EXO_BOOT_MEDIA_NONBOOTABLE,
    EXO_BOOT_MEDIA_BOOTABLE_X64,
    EXO_BOOT_MEDIA_UNSUPPORTED,
    EXO_BOOT_MEDIA_ARCH_MISMATCH,
    EXO_BOOT_MEDIA_READ_ERROR,
    EXO_BOOT_MEDIA_STATE_COUNT
};

enum exo_launch_action {
    EXO_LAUNCH_INVALID,
    EXO_LAUNCH_BOOT_EXISTING,
    EXO_LAUNCH_OPEN_ISO_PICKER,
    EXO_LAUNCH_REPORT_MEDIA_ERROR,
    EXO_LAUNCH_RETURN_TO_MACHINE,
    EXO_LAUNCH_ATTACH_ISO_AND_BOOT,
    EXO_LAUNCH_ACTION_COUNT
};

enum exo_launch_reason {
    EXO_LAUNCH_REASON_INVALID_STATE,
    EXO_LAUNCH_REASON_DISK_READY,
    EXO_LAUNCH_REASON_ISO_READY,
    EXO_LAUNCH_REASON_DISK_AND_ISO_READY,
    EXO_LAUNCH_REASON_NO_MEDIA,
    EXO_LAUNCH_REASON_EMPTY_DISK,
    EXO_LAUNCH_REASON_DISK_NONBOOTABLE,
    EXO_LAUNCH_REASON_DISK_UNSUPPORTED,
    EXO_LAUNCH_REASON_DISK_ARCH_MISMATCH,
    EXO_LAUNCH_REASON_DISK_READ_ERROR,
    EXO_LAUNCH_REASON_ISO_MISSING,
    EXO_LAUNCH_REASON_ISO_EMPTY,
    EXO_LAUNCH_REASON_ISO_NONBOOTABLE,
    EXO_LAUNCH_REASON_ISO_UNSUPPORTED,
    EXO_LAUNCH_REASON_ISO_ARCH_MISMATCH,
    EXO_LAUNCH_REASON_ISO_READ_ERROR,
    EXO_LAUNCH_REASON_PICKER_CANCELLED,
    EXO_LAUNCH_REASON_COUNT
};

enum exo_launch_source {
    EXO_LAUNCH_SOURCE_DISK = 1u,
    EXO_LAUNCH_SOURCE_ISO = 2u
};

/* Deliberately no disk-write, format, overwrite, or profile-persist effect. */
enum exo_launch_effect {
    EXO_LAUNCH_EFFECT_START = 1u,
    EXO_LAUNCH_EFFECT_ATTACH_ISO = 2u
};

struct exo_launch_decision {
    enum exo_launch_action action;
    enum exo_launch_reason reason;
    unsigned bootable_sources;
    unsigned effects;
    unsigned respect_boot_order;
    unsigned retry_picker;
    unsigned retry_launch;
};

static inline int exo_boot_media_state_valid(enum exo_boot_media_state state)
{
    return (unsigned)state < EXO_BOOT_MEDIA_STATE_COUNT;
}

static inline struct exo_launch_decision exo_launch_invalid(void)
{
    return (struct exo_launch_decision){
        EXO_LAUNCH_INVALID, EXO_LAUNCH_REASON_INVALID_STATE, 0, 0, 0, 0, 0
    };
}

static inline struct exo_launch_decision exo_launch_error(
    enum exo_launch_reason reason, unsigned retry_picker,
    unsigned retry_launch)
{
    return (struct exo_launch_decision){
        EXO_LAUNCH_REPORT_MEDIA_ERROR, reason, 0, 0, 0,
        !!retry_picker, !!retry_launch
    };
}

static inline enum exo_launch_reason exo_launch_disk_reason(
    enum exo_boot_media_state state)
{
    switch (state) {
    case EXO_BOOT_MEDIA_ABSENT: return EXO_LAUNCH_REASON_NO_MEDIA;
    case EXO_BOOT_MEDIA_EMPTY: return EXO_LAUNCH_REASON_EMPTY_DISK;
    case EXO_BOOT_MEDIA_NONBOOTABLE: return EXO_LAUNCH_REASON_DISK_NONBOOTABLE;
    case EXO_BOOT_MEDIA_UNSUPPORTED: return EXO_LAUNCH_REASON_DISK_UNSUPPORTED;
    case EXO_BOOT_MEDIA_ARCH_MISMATCH: return EXO_LAUNCH_REASON_DISK_ARCH_MISMATCH;
    case EXO_BOOT_MEDIA_READ_ERROR: return EXO_LAUNCH_REASON_DISK_READ_ERROR;
    case EXO_BOOT_MEDIA_BOOTABLE_X64: return EXO_LAUNCH_REASON_DISK_READY;
    default: return EXO_LAUNCH_REASON_INVALID_STATE;
    }
}

static inline enum exo_launch_reason exo_launch_iso_reason(
    enum exo_boot_media_state state)
{
    switch (state) {
    case EXO_BOOT_MEDIA_ABSENT: return EXO_LAUNCH_REASON_ISO_MISSING;
    case EXO_BOOT_MEDIA_EMPTY: return EXO_LAUNCH_REASON_ISO_EMPTY;
    case EXO_BOOT_MEDIA_NONBOOTABLE: return EXO_LAUNCH_REASON_ISO_NONBOOTABLE;
    case EXO_BOOT_MEDIA_UNSUPPORTED: return EXO_LAUNCH_REASON_ISO_UNSUPPORTED;
    case EXO_BOOT_MEDIA_ARCH_MISMATCH: return EXO_LAUNCH_REASON_ISO_ARCH_MISMATCH;
    case EXO_BOOT_MEDIA_READ_ERROR: return EXO_LAUNCH_REASON_ISO_READ_ERROR;
    case EXO_BOOT_MEDIA_BOOTABLE_X64: return EXO_LAUNCH_REASON_ISO_READY;
    default: return EXO_LAUNCH_REASON_INVALID_STATE;
    }
}

/* Explicit Launch on a selected machine. Read errors win over boot fallback:
 * an unreadable target disk must not be hidden by a bootable installer, and
 * an unreadable attached ISO must be reported rather than silently ignored. */
static inline struct exo_launch_decision exo_auto_iso_decide_launch(
    enum exo_boot_media_state disk, enum exo_boot_media_state iso)
{
    if (!exo_boot_media_state_valid(disk) || !exo_boot_media_state_valid(iso))
        return exo_launch_invalid();
    if (disk == EXO_BOOT_MEDIA_READ_ERROR)
        return exo_launch_error(EXO_LAUNCH_REASON_DISK_READ_ERROR, 0, 1);
    if (iso == EXO_BOOT_MEDIA_READ_ERROR)
        return exo_launch_error(EXO_LAUNCH_REASON_ISO_READ_ERROR, 1, 1);

    unsigned sources = 0;
    if (disk == EXO_BOOT_MEDIA_BOOTABLE_X64)
        sources |= EXO_LAUNCH_SOURCE_DISK;
    if (iso == EXO_BOOT_MEDIA_BOOTABLE_X64)
        sources |= EXO_LAUNCH_SOURCE_ISO;
    if (sources) {
        enum exo_launch_reason reason = sources ==
            (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO) ?
            EXO_LAUNCH_REASON_DISK_AND_ISO_READY :
            (sources & EXO_LAUNCH_SOURCE_ISO) ?
            EXO_LAUNCH_REASON_ISO_READY : EXO_LAUNCH_REASON_DISK_READY;
        return (struct exo_launch_decision){
            EXO_LAUNCH_BOOT_EXISTING, reason, sources,
            EXO_LAUNCH_EFFECT_START,
            sources == (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO),
            0, 0
        };
    }

    if (iso != EXO_BOOT_MEDIA_ABSENT)
        return exo_launch_error(exo_launch_iso_reason(iso), 1, 0);
    return (struct exo_launch_decision){
        EXO_LAUNCH_OPEN_ISO_PICKER, exo_launch_disk_reason(disk),
        0, 0, 0, 0, 0
    };
}

/* FilePicker completion. Cancellation returns without attachment, launch,
 * disk mutation, or profile persistence. A valid choice is attached only in
 * RAM and then continues the already explicit Launch request. */
static inline struct exo_launch_decision exo_auto_iso_decide_choice(
    enum exo_boot_media_state disk, enum exo_boot_media_state selected_iso,
    unsigned cancelled)
{
    if (cancelled > 1 || !exo_boot_media_state_valid(disk) ||
        !exo_boot_media_state_valid(selected_iso))
        return exo_launch_invalid();
    if (cancelled)
        return (struct exo_launch_decision){
            EXO_LAUNCH_RETURN_TO_MACHINE,
            EXO_LAUNCH_REASON_PICKER_CANCELLED, 0, 0, 0, 0, 0
        };
    if (disk == EXO_BOOT_MEDIA_READ_ERROR)
        return exo_launch_error(EXO_LAUNCH_REASON_DISK_READ_ERROR, 0, 1);
    if (selected_iso != EXO_BOOT_MEDIA_BOOTABLE_X64)
        return exo_launch_error(exo_launch_iso_reason(selected_iso), 1,
                                selected_iso == EXO_BOOT_MEDIA_READ_ERROR);

    unsigned sources = EXO_LAUNCH_SOURCE_ISO;
    if (disk == EXO_BOOT_MEDIA_BOOTABLE_X64)
        sources |= EXO_LAUNCH_SOURCE_DISK;
    return (struct exo_launch_decision){
        EXO_LAUNCH_ATTACH_ISO_AND_BOOT,
        sources == (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO) ?
            EXO_LAUNCH_REASON_DISK_AND_ISO_READY :
            EXO_LAUNCH_REASON_ISO_READY,
        sources,
        EXO_LAUNCH_EFFECT_ATTACH_ISO | EXO_LAUNCH_EFFECT_START,
        sources == (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO),
        0, 0
    };
}

static inline enum exo_launch_reason exo_launch_ready_reason(unsigned sources)
{
    if (sources == (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO))
        return EXO_LAUNCH_REASON_DISK_AND_ISO_READY;
    if (sources == EXO_LAUNCH_SOURCE_DISK)
        return EXO_LAUNCH_REASON_DISK_READY;
    if (sources == EXO_LAUNCH_SOURCE_ISO)
        return EXO_LAUNCH_REASON_ISO_READY;
    return EXO_LAUNCH_REASON_INVALID_STATE;
}

static inline int exo_launch_picker_reason(enum exo_launch_reason reason)
{
    return reason == EXO_LAUNCH_REASON_NO_MEDIA ||
        reason == EXO_LAUNCH_REASON_EMPTY_DISK ||
        reason == EXO_LAUNCH_REASON_DISK_NONBOOTABLE ||
        reason == EXO_LAUNCH_REASON_DISK_UNSUPPORTED ||
        reason == EXO_LAUNCH_REASON_DISK_ARCH_MISMATCH;
}

static inline int exo_launch_error_retry_valid(
    const struct exo_launch_decision *decision)
{
    if (decision->reason == EXO_LAUNCH_REASON_DISK_READ_ERROR)
        return !decision->retry_picker && decision->retry_launch;
    if (decision->reason == EXO_LAUNCH_REASON_ISO_READ_ERROR)
        return decision->retry_picker && decision->retry_launch;
    return (decision->reason == EXO_LAUNCH_REASON_ISO_MISSING ||
            decision->reason == EXO_LAUNCH_REASON_ISO_EMPTY ||
            decision->reason == EXO_LAUNCH_REASON_ISO_NONBOOTABLE ||
            decision->reason == EXO_LAUNCH_REASON_ISO_UNSUPPORTED ||
            decision->reason == EXO_LAUNCH_REASON_ISO_ARCH_MISMATCH) &&
        decision->retry_picker && !decision->retry_launch;
}

/* Consumers should reject hand-built or corrupted decisions before effects. */
static inline int exo_launch_decision_valid(
    const struct exo_launch_decision *decision)
{
    if (!decision || (unsigned)decision->action >= EXO_LAUNCH_ACTION_COUNT ||
        (unsigned)decision->reason >= EXO_LAUNCH_REASON_COUNT ||
        decision->bootable_sources &
            ~(EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO) ||
        decision->effects &
            ~(EXO_LAUNCH_EFFECT_START | EXO_LAUNCH_EFFECT_ATTACH_ISO) ||
        decision->respect_boot_order > 1 || decision->retry_picker > 1 ||
        decision->retry_launch > 1)
        return 0;
    switch (decision->action) {
    case EXO_LAUNCH_INVALID:
        return decision->reason == EXO_LAUNCH_REASON_INVALID_STATE &&
            !decision->bootable_sources && !decision->effects &&
            !decision->respect_boot_order && !decision->retry_picker &&
            !decision->retry_launch;
    case EXO_LAUNCH_BOOT_EXISTING:
        return decision->bootable_sources &&
            decision->reason ==
                exo_launch_ready_reason(decision->bootable_sources) &&
            decision->effects == EXO_LAUNCH_EFFECT_START &&
            decision->respect_boot_order ==
                (decision->bootable_sources ==
                 (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO)) &&
            !decision->retry_picker && !decision->retry_launch;
    case EXO_LAUNCH_OPEN_ISO_PICKER:
        return exo_launch_picker_reason(decision->reason) &&
            !decision->bootable_sources && !decision->effects &&
            !decision->respect_boot_order && !decision->retry_picker &&
            !decision->retry_launch;
    case EXO_LAUNCH_REPORT_MEDIA_ERROR:
        return !decision->bootable_sources && !decision->effects &&
            !decision->respect_boot_order &&
            exo_launch_error_retry_valid(decision);
    case EXO_LAUNCH_RETURN_TO_MACHINE:
        return decision->reason == EXO_LAUNCH_REASON_PICKER_CANCELLED &&
            !decision->bootable_sources && !decision->effects &&
            !decision->respect_boot_order && !decision->retry_picker &&
            !decision->retry_launch;
    case EXO_LAUNCH_ATTACH_ISO_AND_BOOT:
        return (decision->bootable_sources & EXO_LAUNCH_SOURCE_ISO) &&
            decision->reason ==
                exo_launch_ready_reason(decision->bootable_sources) &&
            decision->effects ==
                (EXO_LAUNCH_EFFECT_ATTACH_ISO | EXO_LAUNCH_EFFECT_START) &&
            decision->respect_boot_order ==
                (decision->bootable_sources ==
                 (EXO_LAUNCH_SOURCE_DISK | EXO_LAUNCH_SOURCE_ISO)) &&
            !decision->retry_picker && !decision->retry_launch;
    default:
        return 0;
    }
}

#endif
