/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../bootloader/skrillex_route.h"
#include "skrillex/exoboot_handoff.h"

int main(void)
{
    _Static_assert((int)SKR_HANDOFF_SIZE == (int)SKR_EXOBOOT_SLOT_SIZE, "ABI size");
    const char *machines[] = {
        "skrillex/machines/arch.ini",
        "skrillex/machines/windows-01.ini",
        "skrillex/machines/FreeBSD_2.ini"
    };
    for (size_t i=0;i<sizeof machines/sizeof machines[0];++i) {
        unsigned char image[256+SKR_HANDOFF_SIZE];
        memset(image,0x7b,256);
        memset(image+256,0,SKR_HANDOFF_SIZE);
        memcpy(image+256,skr_handoff_magic,sizeof skr_handoff_magic);
        struct skr_entry entry={0};
        skr_entry_add(&entry,"skrillex","1");
        skr_entry_add(&entry,"skrillex_machine",machines[i]);
        assert(skr_entry_route(&entry)==SKR_PAYLOAD);
        assert(skr_handoff_patch(image,sizeof image,entry.machine));
        char path[SKR_EXOBOOT_PATH_CAP];
        assert(skr_exoboot_machine_path(image+256,SKR_EXOBOOT_SLOT_SIZE,path));
        assert(!strcmp(path,machines[i]));
        for(size_t j=0;j<256;++j) assert(image[j]==0x7b);
        unsigned char saved=image[256+8];
        image[256+8]=2;
        assert(!skr_exoboot_machine_path(image+256,SKR_EXOBOOT_SLOT_SIZE,path));
        assert(!strcmp(path,machines[i]));
        image[256+8]=saved;
        assert(!skr_handoff_patch(image,sizeof image,machines[(i+1)%3]));
        assert(skr_exoboot_machine_path(image+256,SKR_EXOBOOT_SLOT_SIZE,path));
        assert(!strcmp(path,machines[i]));
    }
    unsigned cases=0,accepted=0;
    /* Compare the independent byte decoders on every single-byte value,
     * including the maximal filename, minimal filename and a normal path. */
    char longest[SKR_HANDOFF_PATH_CAP]="skrillex/machines/";
    size_t prefix=strlen(longest);
    memset(longest+prefix,'z',60);
    memcpy(longest+prefix+60,".ini",5);
    const char *boundaries[]={"skrillex/machines/x.ini",machines[0],longest};
    for(size_t k=0;k<sizeof boundaries/sizeof boundaries[0];++k){
        unsigned char image[1+SKR_HANDOFF_SIZE]={0};
        unsigned char *slot=image+1;
        memcpy(slot,skr_handoff_magic,sizeof skr_handoff_magic);
        assert(skr_handoff_patch(image,sizeof image,boundaries[k]));
        for(size_t i=0;i<SKR_HANDOFF_SIZE;++i){
            unsigned char saved=slot[i];
            for(unsigned v=0;v<256;++v){
                slot[i]=(unsigned char)v;
                char path[SKR_EXOBOOT_PATH_CAP],before[SKR_EXOBOOT_PATH_CAP];
                memset(path,0x5a,sizeof path);memcpy(before,path,sizeof path);
                const char *local=skr_handoff_read(slot,SKR_HANDOFF_SIZE);
                int peer=skr_exoboot_machine_path(slot,SKR_EXOBOOT_SLOT_SIZE,path);
                assert(!!local==!!peer);
                if(peer){assert(!strcmp(local,path));++accepted;}
                else assert(!memcmp(path,before,sizeof path));
                ++cases;
            }
            slot[i]=saved;
        }
    }
    printf("Independent V1 decoders: %u byte cases, %u accepted, no disagreement\n",cases,accepted);
    puts("Exoboot producer -> Skrillex receiver: PASS");
    return 0;
}
