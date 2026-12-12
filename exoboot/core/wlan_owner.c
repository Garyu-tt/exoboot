/* SPDX-License-Identifier: GPL-2.0-only */
#include "wlan_owner.h"
#include "wlan_supplicant_runtime.h"
#include "wlan_supplicant_time.h"
#include "wlan_supplicant_memory.h"
/* Linker-owned BSS region, not a global heap allocation or DMA buffer.
 * No pointers to it are published through this interface. */
static _Alignas(16) uint8_t arena[WO_ARENA_SIZE];
static uint64_t current;
static enum wo_phase phase;
static unsigned busy;
enum wo_phase wo_status(void){return phase;}
size_t wo_peak(void){return wsm_peak();}
int wo_begin(struct er_provider *source,uint32_t raw,int continuous,
    uint64_t utc,unsigned usec,uint64_t *ticket)
{
    if(phase!=WO_IDLE||busy||!ticket||utc<946684800u||
       utc>2147483647u||usec>=1000000u)return 0;
    uint64_t next=0;
    busy=1;
    if(!wsr_begin(arena,sizeof arena,source,raw,continuous,&next)){
        busy=0;return 0;
    }
    if(!wso_wall_set(utc,usec)){
        wsr_end(next,1);phase=WO_FAULT;busy=0;return 0;
    }
    current=next;phase=WO_ACTIVE;*ticket=next;busy=0;return 1;
}
int wo_ready(uint64_t ticket)
{return phase==WO_ACTIVE&&ticket==current&&wsr_ready(ticket);}
int wo_poll(uint64_t ticket,uint32_t raw,int continuous,unsigned budget)
{
    if(phase!=WO_ACTIVE||busy||ticket!=current||!budget||budget>64)return -1;
    busy=1;
    int n=wsr_poll(ticket,raw,continuous,budget);
    if(n<0)phase=WO_FAULT;
    busy=0;return n;
}
int wo_end(uint64_t ticket,int retired)
{
    if(phase==WO_IDLE||busy||!current||ticket!=current||retired!=1)return 0;
    busy=1;
    int ok=wsr_end(ticket,retired);
    if(!wso_active())current=0;
    phase=ok?WO_IDLE:WO_FAULT;busy=0;return ok;
}
