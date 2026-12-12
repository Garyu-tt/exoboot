/* SPDX-License-Identifier: GPL-2.0-only */
#include "../exoboot/core/p0_witness_layout.h"
#include "skrillex/exoboot_p0_witness.h"
#if !defined(__aarch64__)
#error This ABI check requires AArch64
#endif
_Static_assert(sizeof(SkrP0WitnessWorkspace)==P0_V2_WORKSPACE_BYTES,"workspace ABI");
_Static_assert(_Alignof(SkrP0WitnessWorkspace)==P0_V2_WORKSPACE_ALIGN,"workspace alignment");
_Static_assert(sizeof(SkrP0WitnessReceipt)==P0_V2_RECEIPT_BYTES,"receipt ABI");
_Static_assert(_Alignof(SkrP0WitnessReceipt)==P0_V2_RECEIPT_ALIGN,"receipt alignment");
_Static_assert(sizeof(((SkrP0WitnessWorkspace*)0)->staging)==P0_V2_STAGING_BYTES,"staging capacity");
