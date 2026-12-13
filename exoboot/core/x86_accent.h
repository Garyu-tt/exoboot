/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXO_X86_ACCENT_H
#define EXO_X86_ACCENT_H

/* ISA capability, not boot status or a claim that a guest can run.
 * Unknown and ARM-only entries must not receive the x86 accent. */
enum exo_guest_isa_capability {
    EXO_ISA_UNKNOWN = 0,
    EXO_ISA_ARM_ONLY,
    EXO_ISA_X86,
    EXO_ISA_X86_64,
    EXO_ISA_X86_FAMILY
};

/* Shared RGB24 spectrum; a renderer may interpolate cyclically.
 * Keep the architecture label independent of color and availability. */
#define EXO_X86_SPECTRUM_COUNT 6u
static const unsigned int exo_x86_spectrum[EXO_X86_SPECTRUM_COUNT] = {
    0xff6584u, 0xffa640u, 0xf5e642u, 0x38dc92u, 0x38bdf8u, 0xbc71ffu
};

static inline const char *exo_x86_accent_label(enum exo_guest_isa_capability isa)
{
    switch (isa) {
    case EXO_ISA_X86: return "x86";
    case EXO_ISA_X86_64: return "x86-64";
    case EXO_ISA_X86_FAMILY: return "x86/x64";
    default: return 0;
    }
}

/* Fixed-point RGB interpolation. Phase 0..1535 covers the complete cycle;
 * phase wrapping is intentional. No float, allocation, or renderer state. */
static inline unsigned int exo_x86_accent_rgb(unsigned int phase)
{
    unsigned int slot = (phase >> 8) % EXO_X86_SPECTRUM_COUNT;
    unsigned int fraction = phase & 255u;
    unsigned int a = exo_x86_spectrum[slot];
    unsigned int b = exo_x86_spectrum[(slot + 1u) % EXO_X86_SPECTRUM_COUNT];
    unsigned int rgb = 0;
    for (unsigned int shift = 0; shift <= 16; shift += 8) {
        unsigned int x = (a >> shift) & 255u;
        unsigned int y = (b >> shift) & 255u;
        rgb |= ((x * (256u - fraction) + y * fraction + 128u) >> 8) << shift;
    }
    return rgb;
}
#endif
