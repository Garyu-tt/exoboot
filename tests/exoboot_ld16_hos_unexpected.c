/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>

/* Link-time traps for external edges of the real HOS keygen functions.
 * None is permitted in the held-driver or denied-allocation scenarios.
 * A separate translation unit avoids changing production declarations. */
#define UNEXPECTED(name) \
	_Noreturn void name(void) { assert(!"unexpected " #name); for (;;) {} }
UNEXPECTED(fuse_read_odm)
UNEXPECTED(fuse_read_odm_keygen_rev)
UNEXPECTED(fuse_set_sbk)
UNEXPECTED(gfx_eputs)
UNEXPECTED(gfx_printf)
UNEXPECTED(sd_file_read)
UNEXPECTED(sdmmc_storage_read)
UNEXPECTED(sdmmc_storage_write)
UNEXPECTED(se_aes_crypt_ctr)
UNEXPECTED(se_aes_crypt_ecb)
UNEXPECTED(se_aes_ctx_get_keys)
UNEXPECTED(se_aes_key_clear)
UNEXPECTED(se_aes_key_set)
UNEXPECTED(se_aes_unwrap_key)
UNEXPECTED(se_key_acc_ctrl)
UNEXPECTED(tsec_query)
UNEXPECTED(zalloc)
