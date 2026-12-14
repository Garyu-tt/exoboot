/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_LINUX_DIRECT14_H
#define EXOBOOT_LINUX_DIRECT14_H

#include <stddef.h>
#include <stdint.h>

/*
 * Exoboot's independent description of the fixed Skrillex profile-14 wire
 * contract.  The GPL-3 runtime remains an opaque SD asset: this header
 * contains only fixed addresses, public wire values and an Exoboot verifier.
 */
enum {
    LINUX_DIRECT14_PROFILE = 14,
    LINUX_DIRECT14_ABI_VERSION = 1,
    LINUX_DIRECT14_REPORT_WORDS = 87,
    LINUX_DIRECT14_REPORT_CRC_WORD = 86,
    LINUX_DIRECT14_REPORT_PADDING_WORD = 87,
    LINUX_DIRECT14_INPUT_WORD = 96,
    LINUX_DIRECT14_INPUT_WORDS = 24,
    LINUX_DIRECT14_RUNTIME_WORD = 120,
    LINUX_DIRECT14_RUNTIME_WORDS = 16,
    LINUX_DIRECT14_STOP_WORD = 136,
    LINUX_DIRECT14_SNAPSHOT_WORDS = 137,
    LINUX_DIRECT14_SNAPSHOT_BYTES = 137 * 4,
    LINUX_DIRECT14_RUNTIME_BYTES = 0x00200000,
    LINUX_DIRECT14_KERNEL_BYTES = 0x01088200,
    LINUX_DIRECT14_INITRAMFS_BYTES = 0x000000d1,
    LINUX_DIRECT14_GUEST_BYTES = 0x05000000,
    LINUX_DIRECT14_STACK_LEASE_BYTES = 0x000f0000,
    LINUX_DIRECT14_STACK_GUARD_BYTES = 0x00001000,
    LINUX_DIRECT14_STACK_USABLE_BYTES = 0x000ef000,
    LINUX_DIRECT14_RUNTIME_STOP_REQUESTED = 5,
    LINUX_DIRECT14_SWITCH_CURRENT_EL = 12,
    LINUX_DIRECT14_STATUS_PASS = 1
};

/* Use typed macros for physical addresses above INT_MAX. */
#define LINUX_DIRECT14_RUNTIME_ADDRESS UINT32_C(0xb0200000)
#define LINUX_DIRECT14_MAILBOX_OFFSET  UINT32_C(0x00001000)
#define LINUX_DIRECT14_MAILBOX_ADDRESS UINT32_C(0xb0201000)
#define LINUX_DIRECT14_STOP_ADDRESS    UINT32_C(0xb0201220)
#define LINUX_DIRECT14_KERNEL_ADDRESS  UINT32_C(0xb4000000)
#define LINUX_DIRECT14_INITRAMFS_ADDRESS UINT32_C(0xb5100000)
#define LINUX_DIRECT14_GUEST_ADDRESS   UINT32_C(0xe5000000)
#if defined(EXO_R228_PROFILE15_NATIVE)
#define LINUX_DIRECT15_NATIVE_ARENA_ADDRESS UINT32_C(0xb0400000)
#define LINUX_DIRECT15_NATIVE_ARENA_BYTES   UINT32_C(0x00800000)
#define LINUX_DIRECT15_NATIVE_ARENA_END \
    (LINUX_DIRECT15_NATIVE_ARENA_ADDRESS + \
     LINUX_DIRECT15_NATIVE_ARENA_BYTES)
#endif

#define LINUX_DIRECT14_RUNTIME_END \
    (LINUX_DIRECT14_RUNTIME_ADDRESS + (uint32_t)LINUX_DIRECT14_RUNTIME_BYTES)
#define LINUX_DIRECT14_KERNEL_END \
    (LINUX_DIRECT14_KERNEL_ADDRESS + (uint32_t)LINUX_DIRECT14_KERNEL_BYTES)
#define LINUX_DIRECT14_INITRAMFS_END \
    (LINUX_DIRECT14_INITRAMFS_ADDRESS + \
     (uint32_t)LINUX_DIRECT14_INITRAMFS_BYTES)
#define LINUX_DIRECT14_GUEST_END \
    (LINUX_DIRECT14_GUEST_ADDRESS + (uint32_t)LINUX_DIRECT14_GUEST_BYTES)

#define LINUX_DIRECT14_REPORT_MAGIC UINT32_C(0x34524b53) /* "SKR4" */
#define LINUX_DIRECT14_INPUT_MAGIC  UINT32_C(0x3431444c) /* "LD14" */
#define LINUX_DIRECT14_STOP_VALUE   UINT32_C(0x504f5453) /* "STOP" */
#if defined(EXO_R228_PROFILE15_NATIVE)
#define LINUX_DIRECT14_REPORT_CRC32C UINT32_C(0x3ff09a2b)
#define LINUX_DIRECT14_EXPECTED_FLAGS UINT32_C(0x0000037f)
#define LINUX_DIRECT14_EXPECTED_RUN_MODE UINT32_C(0x00000001)
#else
#define LINUX_DIRECT14_REPORT_CRC32C UINT32_C(0x6682f6a2)
#define LINUX_DIRECT14_EXPECTED_FLAGS UINT32_C(0x000001ff)
#define LINUX_DIRECT14_EXPECTED_RUN_MODE UINT32_C(0x00000000)
#endif

#if defined(EXO_R228_PROFILE15_FIXED128) && !defined(EXO_R228_PROFILE15_NATIVE)
#error "Fixed128 requires Profile15 Native"
#endif
#if defined(EXO_R228_PROFILE15_PROFILE) && (!defined(EXO_R228_PROFILE15_NATIVE) || defined(EXO_R228_PROFILE15_FIXED128))
#error "Profile Runtime requires exclusive Profile15 Native selection"
#endif
#if defined(EXO_R228_PROFILE15_LIVE) && !defined(EXO_R228_PROFILE15_PROFILE)
#error "Live collection requires Profile15 diagnostic build"
#endif
#if defined(EXO_R228_PROFILE15_TIMED) && !defined(EXO_R228_PROFILE15_LIVE)
#error "Timed requires Live"
#endif
#if defined(EXO_R228_PROFILE15_TIMED)
#define LINUX_DIRECT14_RUNTIME_PATH "skrillex/linux-direct-elf4-native-timed.bin"
#elif defined(EXO_R228_PROFILE15_LIVE)
#define LINUX_DIRECT14_RUNTIME_PATH "skrillex/linux-direct-elf4-native-live.bin"
#elif defined(EXO_R228_PROFILE15_PROFILE)
#define LINUX_DIRECT14_RUNTIME_PATH "skrillex/linux-direct-elf4-native-profile.bin"
#elif defined(EXO_R228_PROFILE15_FIXED128)
#define LINUX_DIRECT14_RUNTIME_PATH "skrillex/linux-direct-elf4-native-fixed128.bin"
#elif defined(EXO_R228_PROFILE15_NATIVE)
#define LINUX_DIRECT14_RUNTIME_PATH \
    "skrillex/linux-direct-elf4-native-v4.bin"
#elif defined(EXO_R228_PROFILE14_CACHE_MMU)
#define LINUX_DIRECT14_RUNTIME_PATH \
    "skrillex/linux-direct-elf4-cache-v31.bin"
#elif defined(EXO_R228_PROFILE14_DIAGNOSTIC)
#define LINUX_DIRECT14_RUNTIME_PATH \
    "skrillex/linux-direct-elf4-progress-v2.bin"
#else
#define LINUX_DIRECT14_RUNTIME_PATH "skrillex/linux-direct-elf4.bin"
#endif
#define LINUX_DIRECT14_KERNEL_PATH "skrillex/linux-direct-kernel.bin"
#define LINUX_DIRECT14_INITRAMFS_PATH \
    "skrillex/linux-direct-initramfs.cpio"

enum linux_direct14_input_index {
    LINUX_DIRECT14_I_MAGIC = 96,
    LINUX_DIRECT14_I_ABI_VERSION = 97,
    LINUX_DIRECT14_I_WORD_COUNT = 98,
    LINUX_DIRECT14_I_PROFILE = 99,
    LINUX_DIRECT14_I_GENERATION = 100,
    LINUX_DIRECT14_I_FLAGS = 101,
    LINUX_DIRECT14_I_KERNEL_POINTER_LO = 102,
    LINUX_DIRECT14_I_KERNEL_POINTER_HI = 103,
    LINUX_DIRECT14_I_KERNEL_BYTES_LO = 104,
    LINUX_DIRECT14_I_KERNEL_BYTES_HI = 105,
    LINUX_DIRECT14_I_INITRAMFS_POINTER_LO = 106,
    LINUX_DIRECT14_I_INITRAMFS_POINTER_HI = 107,
    LINUX_DIRECT14_I_INITRAMFS_BYTES_LO = 108,
    LINUX_DIRECT14_I_INITRAMFS_BYTES_HI = 109,
    LINUX_DIRECT14_I_GUEST_POINTER_LO = 110,
    LINUX_DIRECT14_I_GUEST_POINTER_HI = 111,
    LINUX_DIRECT14_I_GUEST_BYTES_LO = 112,
    LINUX_DIRECT14_I_GUEST_BYTES_HI = 113,
    LINUX_DIRECT14_I_STOP_POINTER_LO = 114,
    LINUX_DIRECT14_I_STOP_POINTER_HI = 115,
    LINUX_DIRECT14_I_STOP_VALUE = 116,
    LINUX_DIRECT14_I_RESERVED_117 = 117,
    LINUX_DIRECT14_I_RESERVED_118 = 118,
    LINUX_DIRECT14_I_RESERVED_119 = 119
};

enum linux_direct14_runtime_index {
    LINUX_DIRECT14_RT_STATE = 120,
    LINUX_DIRECT14_RT_CURRENT_EL = 121,
    LINUX_DIRECT14_RT_EXCEPTION = 122,
    LINUX_DIRECT14_RT_ESR_LO = 123,
    LINUX_DIRECT14_RT_ESR_HI = 124,
    LINUX_DIRECT14_RT_ELR_OFFSET_LO = 125,
    LINUX_DIRECT14_RT_ELR_OFFSET_HI = 126,
    LINUX_DIRECT14_RT_FAR_LO = 127,
    LINUX_DIRECT14_RT_FAR_HI = 128,
    LINUX_DIRECT14_RT_STACK_LEASE = 129,
    LINUX_DIRECT14_RT_STACK_USABLE = 130,
    LINUX_DIRECT14_RT_STACK_HIGH_WATER = 131,
    LINUX_DIRECT14_RT_STACK_GUARD_OK = 132,
    LINUX_DIRECT14_RT_ALLOCATION_CALLS = 133,
    LINUX_DIRECT14_RT_STATUS = 134,
    LINUX_DIRECT14_RT_REPORT_CRC32C = 135
};

enum linux_direct14_snapshot_check {
    LINUX_DIRECT14_CHECK_PASS = 0,
    LINUX_DIRECT14_CHECK_BAD_ARGUMENT = 1,
    LINUX_DIRECT14_CHECK_REPORT_CRC = 2,
    LINUX_DIRECT14_CHECK_REPORT_WORD = 3,
    LINUX_DIRECT14_CHECK_REPORT_PADDING = 4,
    LINUX_DIRECT14_CHECK_INPUT_WORD = 5,
    LINUX_DIRECT14_CHECK_RUNTIME_WORD = 6,
    LINUX_DIRECT14_CHECK_STOP_WORD = 7
};

static const uint8_t linux_direct14_runtime_sha256[32] = {
#if defined(EXO_R228_PROFILE15_TIMED)
    0xec,0x7f,0x39,0x24,0x11,0xfd,0xdf,0xec,
    0xad,0xe3,0xe2,0x80,0xab,0x75,0xf6,0x65,
    0xff,0xef,0xd5,0xaa,0xd5,0xcb,0x47,0x0e,
    0x05,0xc3,0xf2,0xc9,0x40,0x6c,0xd6,0x2c
#elif defined(EXO_R228_PROFILE15_LIVE)
    0x1d,0x65,0x29,0xf6,0xab,0x67,0xfa,0x00,
    0x9c,0xf5,0x5b,0xf9,0x83,0x80,0x67,0x48,
    0xee,0xe0,0x4e,0x61,0xff,0x5a,0x29,0xa6,
    0x38,0x09,0xa9,0x1f,0x0e,0x39,0xc5,0x30
#elif defined(EXO_R228_PROFILE15_PROFILE)
    0xbf,0xb1,0x10,0x76,0x1c,0x61,0xed,0xf4,
    0xee,0xcc,0x09,0xa7,0xb4,0x70,0x04,0x0e,
    0x9e,0x87,0x04,0xd3,0xc3,0x96,0x70,0x26,
    0xeb,0x0d,0xe6,0x00,0x91,0x42,0xe4,0x93
#elif defined(EXO_R228_PROFILE15_FIXED128)
    0x2d,0x12,0xfc,0xc9,0x52,0x37,0xfa,0x03,
    0x67,0xf0,0x76,0xb5,0x02,0xcf,0x58,0x6d,
    0x37,0xbd,0x3f,0x64,0xde,0x3a,0xbd,0x12,
    0x46,0x5e,0x0f,0x2f,0x98,0x02,0xa0,0x77
#elif defined(EXO_R228_PROFILE15_NATIVE)
    0x53,0x71,0x73,0xa3,0x3d,0x6d,0x8e,0x34,
    0x9a,0x04,0x34,0x6a,0x08,0x59,0xa5,0x6e,
    0x43,0x50,0xd7,0xc0,0x04,0x36,0x2d,0xe8,
    0x04,0x3f,0xcd,0x6d,0xb8,0x76,0x49,0xc2
#elif defined(EXO_R228_PROFILE14_CACHE_MMU)
    0xfc,0x39,0x6a,0x9f,0x7a,0xda,0xe0,0x1b,
    0x34,0x0d,0xcc,0x32,0xc7,0x65,0xae,0x4b,
    0xb3,0xac,0x59,0x95,0x32,0xfc,0x4b,0xd2,
    0xa5,0x07,0xca,0x36,0x12,0x26,0xa9,0x0e
#elif defined(EXO_R228_PROFILE14_DIAGNOSTIC)
    0xf1,0x47,0x42,0xd0,0xfb,0x01,0x4d,0x0a,
    0x34,0x86,0xf9,0xed,0x3d,0x4c,0xf4,0xc3,
    0x13,0x6b,0x5c,0x98,0xa6,0xf9,0xd5,0x79,
    0xdc,0x34,0xe2,0x20,0x7a,0x52,0xec,0xb6
#else
    0x70,0xcf,0xe0,0xf3,0x89,0x6b,0xd8,0x19,
    0xea,0x04,0x16,0x5d,0x21,0x96,0xbb,0xe4,
    0xf6,0xdb,0x4b,0x92,0x65,0x59,0xa7,0x2d,
    0x92,0x0a,0xc0,0x0c,0x20,0xa1,0x51,0x1f
#endif
};

static const uint8_t linux_direct14_kernel_sha256[32] = {
    0xd5,0x40,0x85,0x0b,0xfb,0xf1,0xbe,0xba,
    0x3d,0xed,0x6b,0x29,0x65,0xb9,0xd0,0x24,
    0x9b,0x23,0xfb,0xcb,0x3e,0x90,0xe7,0xdc,
    0x08,0x45,0xac,0x7a,0xd8,0x6b,0xc8,0x61
};

static const uint8_t linux_direct14_initramfs_sha256[32] = {
    0x1d,0x4f,0x46,0x89,0x33,0x01,0xbd,0x15,
    0xc2,0x14,0x52,0x4d,0xab,0x0e,0x44,0xc3,
    0x3d,0x79,0xcf,0x54,0x9b,0xc0,0xbb,0x14,
    0x71,0x1a,0xb2,0x22,0x4b,0x54,0x8d,0x40
};

static const uint8_t linux_direct14_report_sha256[32] = {
#if defined(EXO_R228_PROFILE15_NATIVE)
    0x46,0x41,0x71,0xe6,0x8d,0x84,0x48,0xb8,
    0xce,0x83,0xa9,0x77,0xa4,0x05,0x41,0xb5,
    0x72,0xda,0xe3,0x34,0xb0,0xa4,0x3f,0x05,
    0x61,0x0e,0x67,0xcf,0xa0,0x58,0x15,0xb2
#else
    0xb7,0x9d,0x00,0xcf,0x54,0xe0,0xc3,0x31,
    0x99,0xfa,0xe9,0x58,0x5d,0xe0,0xc7,0x11,
    0xaf,0x7f,0x41,0xdd,0xc0,0x8d,0xaf,0xcc,
    0x93,0x1a,0x8f,0xe6,0x1b,0x23,0xe6,0x4f
#endif
};

/* Exact core report independently reproduced from the pinned assets. */
static const uint32_t
linux_direct14_expected_report[LINUX_DIRECT14_REPORT_WORDS] = {
    UINT32_C(0x34524b53),UINT32_C(0x00000001),UINT32_C(0x00000057),
    UINT32_C(0x00000010),UINT32_C(0x0000000e),UINT32_C(0x00000001),
    UINT32_C(0x00000001),LINUX_DIRECT14_EXPECTED_FLAGS,
    UINT32_C(0x000927c0),
    UINT32_C(0x000846c8),UINT32_C(0x00000000),UINT32_C(0x0000292d),
    UINT32_C(0x00000006),LINUX_DIRECT14_EXPECTED_RUN_MODE,
    UINT32_C(0x00000000),
    UINT32_C(0x00000001),UINT32_C(0x00000001),UINT32_C(0x0000000e),
    UINT32_C(0x00000001),UINT32_C(0x00000000),UINT32_C(0x01000000),
    UINT32_C(0x00000000),UINT32_C(0x00000000),UINT32_C(0x00000000),
    UINT32_C(0x00000000),UINT32_C(0x00000000),UINT32_C(0x00000000),
    UINT32_C(0x00000000),UINT32_C(0x00000000),UINT32_C(0x00000000),
    UINT32_C(0x04b807f5),UINT32_C(0x00000000),UINT32_C(0x04ba0d50),
    UINT32_C(0x00000000),UINT32_C(0x00000046),UINT32_C(0x01c38349),
    UINT32_C(0x464c457f),UINT32_C(0x464c457f),UINT32_C(0x01000000),
    UINT32_C(0x00000000),UINT32_C(0xd540850b),UINT32_C(0xfbf1beba),
    UINT32_C(0x3ded6b29),UINT32_C(0x65b9d024),UINT32_C(0x9b23fbcb),
    UINT32_C(0x3e90e7dc),UINT32_C(0x0845ac7a),UINT32_C(0xd86bc861),
    UINT32_C(0x1d4f4689),UINT32_C(0x3301bd15),UINT32_C(0xc214524d),
    UINT32_C(0xab0e44c3),UINT32_C(0x3d79cf54),UINT32_C(0x9bc0bb14),
    UINT32_C(0x711ab222),UINT32_C(0x4b548d40),UINT32_C(0x01088200),
    UINT32_C(0x00004000),UINT32_C(0x01084200),UINT32_C(0x00004200),
    UINT32_C(0x01000000),UINT32_C(0x02084200),UINT32_C(0x03be2000),
    UINT32_C(0x04be2000),UINT32_C(0x04c00000),UINT32_C(0x000000d1),
    UINT32_C(0x04c000d1),UINT32_C(0x00000000),UINT32_C(0x05000000),
    UINT32_C(0x05000000),UINT32_C(0x00000000),UINT32_C(0x0009f000),
    UINT32_C(0x0009f000),UINT32_C(0x00100000),UINT32_C(0x00100000),
    UINT32_C(0x05000000),UINT32_C(0x00070000),UINT32_C(0x00071000),
    UINT32_C(0x00072000),UINT32_C(0x00073000),UINT32_C(0x0008f000),
    UINT32_C(0x00090000),UINT32_C(0x00091000),UINT32_C(0x00000000),
    UINT32_C(0x00000000),UINT32_C(0x00000000),
    LINUX_DIRECT14_REPORT_CRC32C
};

static const uint32_t
linux_direct14_expected_input[LINUX_DIRECT14_INPUT_WORDS] = {
    LINUX_DIRECT14_INPUT_MAGIC,(uint32_t)LINUX_DIRECT14_ABI_VERSION,
    (uint32_t)LINUX_DIRECT14_INPUT_WORDS,(uint32_t)LINUX_DIRECT14_PROFILE,
    UINT32_C(0x00000001),UINT32_C(0x00000000),
    LINUX_DIRECT14_KERNEL_ADDRESS,UINT32_C(0x00000000),
    (uint32_t)LINUX_DIRECT14_KERNEL_BYTES,UINT32_C(0x00000000),
    LINUX_DIRECT14_INITRAMFS_ADDRESS,UINT32_C(0x00000000),
    (uint32_t)LINUX_DIRECT14_INITRAMFS_BYTES,UINT32_C(0x00000000),
    LINUX_DIRECT14_GUEST_ADDRESS,UINT32_C(0x00000000),
    (uint32_t)LINUX_DIRECT14_GUEST_BYTES,UINT32_C(0x00000000),
    LINUX_DIRECT14_STOP_ADDRESS,UINT32_C(0x00000000),
    LINUX_DIRECT14_STOP_VALUE,
    UINT32_C(0x00000000),UINT32_C(0x00000000),UINT32_C(0x00000000)
};

_Static_assert(sizeof linux_direct14_expected_report == 87u * 4u,
    "profile14 core report size changed");
_Static_assert(sizeof linux_direct14_expected_input == 24u * 4u,
    "profile14 input size changed");
_Static_assert(LINUX_DIRECT14_INPUT_WORD + LINUX_DIRECT14_INPUT_WORDS ==
    LINUX_DIRECT14_RUNTIME_WORD,
    "profile14 input/runtime boundary changed");
_Static_assert(LINUX_DIRECT14_RUNTIME_WORD + LINUX_DIRECT14_RUNTIME_WORDS ==
    LINUX_DIRECT14_STOP_WORD,
    "profile14 runtime/stop boundary changed");
_Static_assert(LINUX_DIRECT14_STOP_WORD + 1 ==
    LINUX_DIRECT14_SNAPSHOT_WORDS,
    "profile14 snapshot boundary changed");
_Static_assert((LINUX_DIRECT14_RUNTIME_ADDRESS & UINT32_C(0xfff)) == 0,
    "profile14 runtime is not page aligned");
_Static_assert((LINUX_DIRECT14_KERNEL_ADDRESS & UINT32_C(0xfff)) == 0,
    "profile14 kernel is not page aligned");
_Static_assert((LINUX_DIRECT14_INITRAMFS_ADDRESS & UINT32_C(0xfff)) == 0,
    "profile14 initramfs is not page aligned");
_Static_assert((LINUX_DIRECT14_GUEST_ADDRESS & UINT32_C(0xfff)) == 0,
    "profile14 guest is not page aligned");
_Static_assert(LINUX_DIRECT14_RUNTIME_END <= LINUX_DIRECT14_KERNEL_ADDRESS,
    "profile14 runtime overlaps kernel");
#if defined(EXO_R228_PROFILE15_NATIVE)
_Static_assert(LINUX_DIRECT14_RUNTIME_END ==
        LINUX_DIRECT15_NATIVE_ARENA_ADDRESS,
    "profile15 native arena must follow the runtime lease");
_Static_assert(LINUX_DIRECT15_NATIVE_ARENA_END <=
        LINUX_DIRECT14_KERNEL_ADDRESS,
    "profile15 native arena overlaps the kernel");
#endif
_Static_assert(LINUX_DIRECT14_KERNEL_END <= LINUX_DIRECT14_INITRAMFS_ADDRESS,
    "profile14 kernel overlaps initramfs");
_Static_assert(LINUX_DIRECT14_INITRAMFS_END <= LINUX_DIRECT14_GUEST_ADDRESS,
    "profile14 initramfs overlaps guest");
_Static_assert(LINUX_DIRECT14_GUEST_END == UINT32_C(0xea000000),
    "profile14 guest aperture changed");
_Static_assert(LINUX_DIRECT14_MAILBOX_ADDRESS ==
    LINUX_DIRECT14_RUNTIME_ADDRESS + LINUX_DIRECT14_MAILBOX_OFFSET,
    "profile14 mailbox address changed");
_Static_assert(LINUX_DIRECT14_STOP_ADDRESS == LINUX_DIRECT14_MAILBOX_ADDRESS +
    LINUX_DIRECT14_STOP_WORD * 4u,
    "profile14 stop pointer changed");
_Static_assert((LINUX_DIRECT14_STOP_ADDRESS & UINT32_C(0x1f)) == 0,
    "profile14 stop word is not BPMP-cache-line aligned");
_Static_assert(LINUX_DIRECT14_MAILBOX_OFFSET + LINUX_DIRECT14_SNAPSHOT_BYTES <=
    LINUX_DIRECT14_RUNTIME_BYTES,
    "profile14 mailbox exceeds runtime lease");

static inline uint32_t linux_direct14_crc32c_octet(uint32_t remainder,
    uint8_t octet)
{
    /* Reflected Castagnoli polynomial. */
    remainder ^= octet;
    for (unsigned remaining = 8; remaining; --remaining) {
        const unsigned low = remainder & 1u;
        remainder >>= 1;
        if (low)
            remainder ^= UINT32_C(0x82f63b78);
    }
    return remainder;
}

static inline uint32_t linux_direct14_crc32c(const uint32_t *words,
    size_t word_count)
{
    if (!words && word_count)
        return 0;
    uint32_t remainder = ~UINT32_C(0);
    for (size_t i = 0; i < word_count; ++i) {
        /* The mailbox serializes every numeric word least-significant octet
         * first, independent of the compiler's host byte order. */
        const uint32_t word = words[i];
        remainder = linux_direct14_crc32c_octet(remainder, (uint8_t)word);
        remainder = linux_direct14_crc32c_octet(remainder,
            (uint8_t)(word >> 8));
        remainder = linux_direct14_crc32c_octet(remainder,
            (uint8_t)(word >> 16));
        remainder = linux_direct14_crc32c_octet(remainder,
            (uint8_t)(word >> 24));
    }
    return ~remainder;
}

static inline int linux_direct14_write_inputs(uint32_t *snapshot,
    size_t words)
{
    /* Only the host-owned input span is written.  The caller must separately
     * clear report, padding, telemetry and STOP before releasing the A57. */
    if (!snapshot || words < LINUX_DIRECT14_SNAPSHOT_WORDS)
        return 0;
    for (size_t i = 0; i < LINUX_DIRECT14_INPUT_WORDS; ++i)
        snapshot[LINUX_DIRECT14_INPUT_WORD + i] =
            linux_direct14_expected_input[i];
    return 1;
}

/* Content check only.  A hardware PASS must additionally require exact asset
 * readback hashes, a clean checked start and stop, STOP observed before the
 * absolute deadline, clean final cache invalidation, no quarantine/timeout,
 * and byte-identical STATUS around READ.  A caller must never elevate this
 * mailbox predicate alone to a firmware or host lifecycle verdict. */
static inline enum linux_direct14_snapshot_check
linux_direct14_check_snapshot_content(const uint32_t *snapshot, size_t words)
{
    if (!snapshot || words != LINUX_DIRECT14_SNAPSHOT_WORDS)
        return LINUX_DIRECT14_CHECK_BAD_ARGUMENT;
    if (linux_direct14_crc32c(snapshot, LINUX_DIRECT14_REPORT_CRC_WORD) !=
            snapshot[LINUX_DIRECT14_REPORT_CRC_WORD])
        return LINUX_DIRECT14_CHECK_REPORT_CRC;
    for (size_t i = 0; i < LINUX_DIRECT14_REPORT_WORDS; ++i)
        if (snapshot[i] != linux_direct14_expected_report[i])
            return LINUX_DIRECT14_CHECK_REPORT_WORD;
    for (size_t i = LINUX_DIRECT14_REPORT_PADDING_WORD;
         i < LINUX_DIRECT14_INPUT_WORD; ++i)
        if (snapshot[i])
            return LINUX_DIRECT14_CHECK_REPORT_PADDING;
    for (size_t i = 0; i < LINUX_DIRECT14_INPUT_WORDS; ++i)
        if (snapshot[LINUX_DIRECT14_INPUT_WORD + i] !=
                linux_direct14_expected_input[i])
            return LINUX_DIRECT14_CHECK_INPUT_WORD;

    if (snapshot[LINUX_DIRECT14_RT_STATE] !=
            LINUX_DIRECT14_RUNTIME_STOP_REQUESTED ||
        snapshot[LINUX_DIRECT14_RT_CURRENT_EL] !=
            LINUX_DIRECT14_SWITCH_CURRENT_EL ||
        snapshot[LINUX_DIRECT14_RT_EXCEPTION] ||
        snapshot[LINUX_DIRECT14_RT_ESR_LO] ||
        snapshot[LINUX_DIRECT14_RT_ESR_HI] ||
        snapshot[LINUX_DIRECT14_RT_ELR_OFFSET_LO] ||
        snapshot[LINUX_DIRECT14_RT_ELR_OFFSET_HI] ||
        snapshot[LINUX_DIRECT14_RT_FAR_LO] ||
        snapshot[LINUX_DIRECT14_RT_FAR_HI] ||
        snapshot[LINUX_DIRECT14_RT_STACK_LEASE] !=
            LINUX_DIRECT14_STACK_LEASE_BYTES ||
        snapshot[LINUX_DIRECT14_RT_STACK_USABLE] !=
            LINUX_DIRECT14_STACK_USABLE_BYTES ||
        !snapshot[LINUX_DIRECT14_RT_STACK_HIGH_WATER] ||
        snapshot[LINUX_DIRECT14_RT_STACK_HIGH_WATER] >
            LINUX_DIRECT14_STACK_USABLE_BYTES ||
        snapshot[LINUX_DIRECT14_RT_STACK_GUARD_OK] != UINT32_C(1) ||
        snapshot[LINUX_DIRECT14_RT_ALLOCATION_CALLS] ||
        snapshot[LINUX_DIRECT14_RT_STATUS] != LINUX_DIRECT14_STATUS_PASS ||
        snapshot[LINUX_DIRECT14_RT_REPORT_CRC32C] !=
            LINUX_DIRECT14_REPORT_CRC32C)
        return LINUX_DIRECT14_CHECK_RUNTIME_WORD;
    if (snapshot[LINUX_DIRECT14_STOP_WORD] != LINUX_DIRECT14_STOP_VALUE)
        return LINUX_DIRECT14_CHECK_STOP_WORD;
    return LINUX_DIRECT14_CHECK_PASS;
}

static inline int linux_direct14_verify_snapshot_content(
    const uint32_t *snapshot, size_t words)
{
    return linux_direct14_check_snapshot_content(snapshot, words) ==
        LINUX_DIRECT14_CHECK_PASS;
}

#endif
