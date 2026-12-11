/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef EXOBOOT_EFI_RUNTIME_WITNESS_H
#define EXOBOOT_EFI_RUNTIME_WITNESS_H
#include "../exoboot/core/efi_memory_call.h"

enum exo_efi_runtime_shape {
    EXO_RT_SHAPE_UNREADABLE, EXO_RT_SHAPE_ABSENT,
    EXO_RT_SHAPE_PLACEHOLDER, EXO_RT_SHAPE_UNQUALIFIED
};
struct exo_efi_runtime_reading {
    enum exo_efi_runtime_shape shape;
    uint64_t signature,get_variable;
};

/* Observation only: no dispatch, no backend, no trust assertion. */
static inline struct exo_efi_runtime_reading exo_efi_observe_runtime(
    const struct exo_efi_memory_call *memory,uint64_t system)
{
    uint64_t table=0,signature=0,get_variable=0;
    const struct exo_efi_runtime_reading unreadable={EXO_RT_SHAPE_UNREADABLE,0,0};
    if(system>UINT64_MAX-88||exo_efi_call_read64(memory,system+88,&table))
        return unreadable;
    if(!table)return (struct exo_efi_runtime_reading){EXO_RT_SHAPE_ABSENT,0,0};
    if(table>UINT64_MAX-0x48||
       exo_efi_call_read64(memory,table,&signature)||
       exo_efi_call_read64(memory,table+0x48,&get_variable))return unreadable;
    return (struct exo_efi_runtime_reading){
        !signature&&!get_variable?EXO_RT_SHAPE_PLACEHOLDER:EXO_RT_SHAPE_UNQUALIFIED,
        signature,get_variable
    };
}
#endif
