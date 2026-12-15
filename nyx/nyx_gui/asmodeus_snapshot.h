/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef NYX_ASMODEUS_SNAPSHOT_H
#define NYX_ASMODEUS_SNAPSHOT_H
#include "../../bootloader/asmodeus/startup_memory.h"
#include "../../bootloader/asmodeus/board_memory.h"
struct as_startup_memory nyx_asmodeus_memory_snapshot(void);
struct as_board_memory nyx_asmodeus_board_snapshot(void);
#endif
