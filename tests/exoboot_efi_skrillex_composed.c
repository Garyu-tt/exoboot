/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <assert.h>
#include <sys/types.h>
#include <stdio.h>
#include "skrillex/x64_run.h"
#include "../exoboot/core/efi_context_fs.h"
#include "../exoboot/core/efi_context_media.h"
#include "../exoboot/core/efi_context_interactive.h"
#include "../exoboot/storage/efi_image.h"
#include "../exoboot/storage/fat_boot.h"
#define BASE UINT64_C(0x100000)
#define TABLE UINT64_C(0x800000)
#define LIMIT 512u
static unsigned char ram[4*1024*1024],tables[3*4096];
static unsigned char file[65536],stage[65536];
static struct exo_efi_context context;
static struct exo_efi_file_ro fs;
static struct exo_context_media media;
static struct exo_block iso,boot;
static struct exo_efi_image view;
static struct exo_fat fat;
static unsigned char optical_buf[2048],sector[512],bounce[4096],file_bounce[4096];
static struct exo_context_interactive interactive;
static unsigned char row[256];
static unsigned disk_reads;
static int disk_read(void *ctx,uint64_t off,void *p,size_t n)
{
    (void)ctx;
    if(off!=512||n!=512)return -1;
    disk_reads++;memset(p,0x6b,n);return 0;
}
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
    if(fseeko(source,0,SEEK_END))return 0;
    off_t size=ftello(source);
    if(size<=0||size%2048)return 0;
    static const struct exo_block_ops ops={iso_read,0,0};
    iso=(struct exo_block){&ops,source,(uint64_t)size/2048,2048,1};
    struct exo_et_catalog cat;
    struct exo_fat_entry entry;
    size_t n=0;
    if(exo_et_inspect(&iso,optical_buf,sizeof optical_buf,&cat))return 0;
    unsigned index=0;
    while(index<cat.count&&cat.entries[index].platform!=EXO_ET_EFI)index++;
    if(index==cat.count||exo_efi_image_attach(&view,&boot,&iso,index,optical_buf,sizeof optical_buf)||
       exo_fat_open(&fat,&boot,sector,sizeof sector)||exo_fat_boot_entry(&fat,0,&entry)||
       exo_fat_read_file(&fat,&entry,file,sizeof file,&n))return 0;
    printf("ISO EFI fallback extracted: FAT%u bytes=%zu\n",fat.bits,n);
    return n;
}
/* Trusted fixture only: prepared identity-mapped long mode, no guest
 * paging changes, no physical boot. CPU runs one instruction at a time
 * so every service entry is intercepted before instruction fetch. */
int main(int argc,char **argv)
{
    if(argc!=2&&argc!=3)return 2;
    SkrX64RunMode mode=argc==3?SKR_X64_RUN_NATIVE:SKR_X64_RUN_REFERENCE;
    if(argc==3&&strcmp(argv[2],"native"))return 2;
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    size_t n=load_iso(f);
    if(!n||n>=sizeof file){fclose(f);return 1;}
    unsigned char guid[16]={1};
    assert(!exo_efi_context_init(&context,ram,sizeof ram,BASE,file,n,stage,sizeof stage,guid));
    const struct exo_block_ops disk_ops={disk_read,0,0};
    struct exo_block disk={&disk_ops,NULL,8,512,1};
    assert(!exo_context_media_bind(&context,&media,&disk,&iso,bounce,sizeof bounce));
    assert(!exo_context_fs_bind(&context,&fs,&fat,file_bounce,sizeof file_bounce));
    assert(exo_context_fs_bind(&context,&fs,&fat,file_bounce,sizeof file_bounce)==-1);
    assert(!exo_context_interactive_bind(&context,&interactive,64,32,64,row,sizeof row));
    assert(!exo_efi_keyboard_push(&interactive.keyboard,0,'A'));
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
    assert(done&&!context.active&&calls==13&&steps>100&&!fs.root_open&&!fs.file_open&&fs.position==4);
    assert(!interactive.keyboard.count&&disk_reads==1);
    unsigned char *fb=ram+(size_t)(interactive.gop.frame-BASE);
    for(unsigned y=0;y<32;y++)for(unsigned x=0;x<64;x++){
        uint32_t expected=x>=1&&x<4&&y>=1&&y<3?0x00563412:0;
        assert(exo_pe_u32(fb+(y*64+x)*4)==expected);
    }
    assert(!fclose(f));
    if(mode==SKR_X64_RUN_NATIVE)assert(native_blocks);
    printf("EXO_SKRILLEX_COMPOSED_OK mode=%s instructions=%u calls=%u native_blocks=%zu\n",
        mode==SKR_X64_RUN_NATIVE?"native":"reference",steps,calls,native_blocks);
    return 0;
}
