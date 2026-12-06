/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <assert.h>
#include <sys/types.h>
#include <stdio.h>
#include "skrillex/x64_run.h"
#include "../exoboot/core/efi_context.h"
#include "../exoboot/storage/efi_image.h"
#include "../exoboot/storage/fat_boot.h"
#define BASE UINT64_C(0x100000)
#define TABLE UINT64_C(0x800000)
#define LIMIT 128u
static unsigned char ram[4*1024*1024],tables[3*4096];
static unsigned char file[65536],stage[65536];
static struct exo_efi_context context;
static SkrMachine machine;
static SkrX64Lapic lapic;
static void from_cpu(const SkrX64SystemState *s,struct exo_efi_amd64_regs *r)
{
    *r=(struct exo_efi_amd64_regs){s->rip,s->registers[4],s->registers[0],
        s->registers[1],s->registers[2],s->registers[8],s->registers[9]};
}
static void to_cpu(SkrX64SystemState *s,const struct exo_efi_amd64_regs *r)
{
    s->rip=r->rip;s->registers[4]=r->rsp;s->registers[0]=r->rax;
    s->registers[1]=r->rcx;s->registers[2]=r->rdx;
    s->registers[8]=r->r8;s->registers[9]=r->r9;
}
/* Actual immutable El Torito ISO -> FAT -> fallback executable.
 * Separate scratch for the nested optical and FAT block readers. */
static int iso_read(void *ctx,uint64_t off,void *p,size_t n)
{
    return off>INT64_MAX||fseeko(ctx,(off_t)off,SEEK_SET)||fread(p,1,n,ctx)!=n;
}
static size_t load_iso(FILE *source)
{
    unsigned char optical[2048],sector[512];
    if(fseeko(source,0,SEEK_END))return 0;
    off_t size=ftello(source);
    if(size<=0||size%2048)return 0;
    const struct exo_block_ops ops={iso_read,0,0};
    struct exo_block iso={&ops,source,(uint64_t)size/2048,2048,1},boot;
    struct exo_et_catalog cat;
    struct exo_efi_image view;
    struct exo_fat fat;
    struct exo_fat_entry entry;
    size_t n=0;
    if(exo_et_inspect(&iso,optical,sizeof optical,&cat))return 0;
    unsigned index=0;
    while(index<cat.count&&cat.entries[index].platform!=EXO_ET_EFI)index++;
    if(index==cat.count||exo_efi_image_attach(&view,&boot,&iso,index,optical,sizeof optical)||
       exo_fat_open(&fat,&boot,sector,sizeof sector)||exo_fat_boot_entry(&fat,0,&entry)||
       exo_fat_read_file(&fat,&entry,file,sizeof file,&n))return 0;
    printf("ISO EFI fallback extracted: FAT%u bytes=%zu\\n",fat.bits,n);
    return n;
}
/* Trusted fixture only: prepared identity-mapped long mode, no guest
 * paging changes, no physical boot. CPU runs one instruction at a time
 * so every service entry is intercepted before instruction fetch. */
int main(int argc,char **argv)
{
    unsigned optical=argc>1&&!strcmp(argv[1],"--iso");
    int arg=1+(int)optical;
    if(argc!=arg+1&&argc!=arg+2)return 2;
    SkrX64RunMode mode=argc==arg+2?SKR_X64_RUN_NATIVE:SKR_X64_RUN_REFERENCE;
    if(argc==arg+2&&strcmp(argv[arg+1],"native"))return 2;
    FILE *f=fopen(argv[arg],"rb");if(!f)return 2;
    size_t n=optical?load_iso(f):fread(file,1,sizeof file,f);
    int valid=n&&n<sizeof file&&(optical||feof(f));
    if(fclose(f)||!valid)return 1;
    unsigned char guid[16]={1};
    assert(!exo_efi_context_init(&context,ram,sizeof ram,BASE,file,n,stage,sizeof stage,guid));
    exo_efi_mem_put(tables,(TABLE+4096)|3,8);
    exo_efi_mem_put(tables+4096,(TABLE+8192)|3,8);
    for(unsigned i=0;i<3;i++)exo_efi_mem_put(tables+8192+i*8,((uint64_t)i*0x200000)|0x83,8);
    assert(skr_machine_map_ram(&machine,BASE,ram,sizeof ram,7)==SKR_MACHINE_OK);
    assert(skr_machine_map_ram(&machine,TABLE,tables,sizeof tables,3)==SKR_MACHINE_OK);
    assert(skr_x64_lapic_map(&lapic,&machine,SKR_X64_LAPIC_BASE)==SKR_MACHINE_OK);
    const SkrX64MmuConfig paging={.cr3=TABLE,.physical_address_bits=48,.write_protect=1,.nx_enabled=1};
    const SkrX64SystemConfig sys={.idt={.cs=8,.ss=16},.lapic=&lapic};
    SkrX64SystemState cpu={.rflags=2,.defined_flags=SKR_X64_SYSTEM_DEFINED_FLAGS};
    to_cpu(&cpu,&context.initial);
    unsigned calls=0,steps=0,done=0;size_t native_blocks=0;
    for(unsigned i=0;i<LIMIT;i++){
        struct exo_efi_amd64_regs regs;from_cpu(&cpu,&regs);
        /* Never dispatch identity-mapped pointers after a guest remap. */
        assert(!cpu.cr3_loaded||cpu.cr3==TABLE);
        int rc=exo_efi_context_step(&context,&regs);
        if(rc<0)return 1;
        if(rc==2){assert(!regs.rax);done=1;break;}
        if(rc==1){calls++;to_cpu(&cpu,&regs);continue;}
        if(cpu.rip<context.image_base||cpu.rip-context.image_base>=context.image_bytes){
            fprintf(stderr,"unexpected RIP %llx\n",(unsigned long long)cpu.rip);return 1;
        }
        SkrX64RunResult result;
        SkrX64RunStatus status=skr_x64_run_system(&machine,&paging,&sys,
            BASE,sizeof ram,&cpu,1,mode,&result);
        if(status!=SKR_X64_RUN_BUDGET_EXHAUSTED||result.instructions!=1){
            fprintf(stderr,"Skrillex stop %s RIP=%llx opcode=%x retired=%zu\n",
                skr_x64_run_status_name(status),(unsigned long long)cpu.rip,
                result.stop_opcode,result.instructions);return 1;
        }
        steps++;native_blocks+=result.native_blocks;
    }
    assert(done&&!context.active&&calls==1&&steps==6);
    const char *marker="EXO_EFI_EXEC_OK";
    for(size_t i=0;i<strlen(marker);i++)assert(context.text.cells[i]==(unsigned char)marker[i]);
    if(mode==SKR_X64_RUN_NATIVE)assert(native_blocks);
    printf("EXO_SKRILLEX_EFI_OK mode=%s instructions=%u calls=%u native_blocks=%zu\n",
        mode==SKR_X64_RUN_NATIVE?"native":"reference",steps,calls,native_blocks);
    return 0;
}
