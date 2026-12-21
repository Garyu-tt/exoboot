/* SPDX-License-Identifier: MIT */
/* Compile only in place of the corresponding platform translation unit.
 * Supply the original authorized sources on the include path. */
#if !defined(NVGLDEMO_HAS_DEVICE) || NVGLDEMO_HAS_DEVICE != 1
#error The EGLDevice backend must already be selected
#endif
#include <nvgldemo_win_egldevice.c>
#include "layer_query.inc"
