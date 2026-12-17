/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXUI_WIRE_H
#define EXUI_WIRE_H
#include "theme.h"
#ifdef __cplusplus
extern "C" {
#endif
/* New extension implemented by this integration, NOT an existing command on
 * released firmware. Reserve in meapi_admin.h; negotiate before all writes. */
#define EXUI_MEAPI_INTERFACE 0x21eu
#define EXUI_WIRE_MAGIC 0x49555845u /* EXUI, little endian */
#define EXUI_WIRE_LIMIT 480u
enum { EXUI_WIRE_PROBE=1, EXUI_WIRE_SNAPSHOT=2, EXUI_WIRE_EVENTS=3, EXUI_WIRE_MUTATE=4,
    EXUI_WIRE_FEATURE_READ=5, EXUI_WIRE_FEATURE_CHANGE=6 };
typedef struct { uint32_t schema,field_count,registry_abi,capabilities; uint64_t supported_fields; } exui_wire_capabilities;
typedef struct {
    exui_theme_owner *theme;
    uint32_t capabilities;
    uint8_t authenticated, can_write;
    const exui_registry *registry;
    exui_access access;
} exui_wire_context;
typedef struct {
    uint32_t command;
    exui_result result;
    exui_wire_capabilities capabilities;
    exui_theme_snapshot snapshot;
    exui_theme_event events[2];
    uint32_t event_count;
    exui_value feature_value;
    exui_version feature_version;
} exui_wire_reply;
exui_result exui_wire_request(uint32_t command,exui_version after,const exui_theme_request *,uint8_t *,size_t,size_t *);
exui_result exui_wire_feature_request(const char *feature_id,const exui_change *optional_change,uint8_t *,size_t,size_t *);
exui_result exui_wire_handle(const exui_wire_context *,const uint8_t *,size_t,uint8_t *,size_t,size_t *);
exui_result exui_wire_decode(uint32_t expected_command,const uint8_t *,size_t,exui_wire_reply *);
#ifdef __cplusplus
}
#endif
#endif
