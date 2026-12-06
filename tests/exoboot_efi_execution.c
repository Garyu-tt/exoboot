/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include <unicorn/unicorn.h>
#include "../exoboot/core/efi_context.h"
#define BASE UINT64_C(0x100000)
#define LIMIT 1024u
static _Alignas(4096) unsigned char ram[4*1024*1024];
static unsigned char file[65536],stage[65536];
static struct exo_efi_context context;
struct run {unsigned steps,calls;int result;struct exo_efi_amd64_regs regs;};
static void read_cpu(uc_engine *uc,struct exo_efi_amd64_regs *r)
{
    assert(!uc_reg_read(uc,UC_X86_REG_RIP,&r->rip));
    assert(!uc_reg_read(uc,UC_X86_REG_RSP,&r->rsp));
    assert(!uc_reg_read(uc,UC_X86_REG_RAX,&r->rax));
    assert(!uc_reg_read(uc,UC_X86_REG_RCX,&r->rcx));
    assert(!uc_reg_read(uc,UC_X86_REG_RDX,&r->rdx));
    assert(!uc_reg_read(uc,UC_X86_REG_R8,&r->r8));
    assert(!uc_reg_read(uc,UC_X86_REG_R9,&r->r9));
}
static void write_cpu(uc_engine *uc,const struct exo_efi_amd64_regs *r)
{
    assert(!uc_reg_write(uc,UC_X86_REG_RIP,&r->rip));
    assert(!uc_reg_write(uc,UC_X86_REG_RSP,&r->rsp));
    assert(!uc_reg_write(uc,UC_X86_REG_RAX,&r->rax));
    assert(!uc_reg_write(uc,UC_X86_REG_RCX,&r->rcx));
    assert(!uc_reg_write(uc,UC_X86_REG_RDX,&r->rdx));
    assert(!uc_reg_write(uc,UC_X86_REG_R8,&r->r8));
    assert(!uc_reg_write(uc,UC_X86_REG_R9,&r->r9));
}
/* Unicorn is a test-only reference CPU. Stop before executing the
 * reserved trap cell and commit the marshaled return outside the hook.
 * No direct host execution of guest machine code. */
static void hook(uc_engine *uc,uint64_t address,uint32_t size,void *opaque)
{
    (void)size;struct run *r=opaque;
    if(++r->steps>LIMIT){r->result=-1;assert(!uc_emu_stop(uc));return;}
    if(address<context.trap_base||address>=context.trap_base+4096)return;
    read_cpu(uc,&r->regs);assert(r->regs.rip==address);
    r->result=exo_efi_context_step(&context,&r->regs);
    if(!r->result)r->result=-1; /* unregistered trap-page byte */
    if(r->result==1)r->calls++;
    assert(!uc_emu_stop(uc));
}
int main(int argc,char **argv)
{
    if(argc!=2)return 2;
    FILE *f=fopen(argv[1],"rb");assert(f);
    size_t n=fread(file,1,sizeof file,f);assert(n&&n<sizeof file&&feof(f)&&!fclose(f));
    unsigned char guid[16]={1};
    assert(!exo_efi_context_init(&context,ram,sizeof ram,BASE,file,n,stage,sizeof stage,guid));
    /* Make reserved cells decodable for pre-instruction hooks. */
    memset(ram+(size_t)(context.trap_base-BASE),0xcc,4096);
    uc_engine *uc=NULL;uc_hook h;
    assert(!uc_open(UC_ARCH_X86,UC_MODE_64,&uc));
    assert(!uc_mem_map_ptr(uc,BASE,sizeof ram,UC_PROT_ALL,ram));
    struct run r={0};r.regs=context.initial;
    assert(!uc_hook_add(uc,&h,UC_HOOK_CODE,(void *)hook,&r,1,0));
    write_cpu(uc,&r.regs);
    for(unsigned i=0;i<16;i++){
        uint64_t rip;assert(!uc_reg_read(uc,UC_X86_REG_RIP,&rip));
        r.result=0;
        uc_err e=uc_emu_start(uc,rip,BASE+sizeof ram,1000000,LIMIT);
        if(e!=UC_ERR_OK){fprintf(stderr,"CPU error: %s\n",uc_strerror(e));return 1;}
        if(r.result==2)break;
        if(r.result!=1){fprintf(stderr,"Unexpected stop %d\n",r.result);return 1;}
        write_cpu(uc,&r.regs);
    }
    assert(r.result==2&&!context.active&&r.regs.rax==0&&r.calls==1&&r.steps>5&&r.steps<=LIMIT);
    const char *marker="EXO_EFI_EXEC_OK";
    for(size_t i=0;i<strlen(marker);i++)assert(context.text.cells[i]==(unsigned char)marker[i]);
    assert(!uc_close(uc));
    printf("EXO_EFI_EXEC_OK: actual AMD64 PE instructions, %u service calls, %u hook visits\n",r.calls,r.steps);
    return 0;
}
