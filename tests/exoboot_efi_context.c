/* SPDX-License-Identifier: GPL-2.0-only */
#include <assert.h>
#include <stdio.h>
#include "../exoboot/core/efi_context.h"
#include "exoboot_efi_runtime_witness.h"
#define BASE UINT64_C(0x100000)
static unsigned char ram[2*1024*1024],file[1024],staging[8192];
static struct exo_efi_context c;
static void fixture(void)
{
    file[0]='M';file[1]='Z';exo_efi_mem_put(file+60,64,4);
    memcpy(file+64,"PE\0\0",4);
    unsigned char *coff=file+68,*o=coff+20,*s=o+240;
    exo_efi_mem_put(coff,EXO_PE_X64,2);exo_efi_mem_put(coff+2,1,2);
    exo_efi_mem_put(coff+16,240,2);exo_efi_mem_put(coff+18,2,2);
    exo_efi_mem_put(o,0x20b,2);exo_efi_mem_put(o+16,4096,4);
    exo_efi_mem_put(o+24,BASE+0x100000,8);exo_efi_mem_put(o+32,4096,4);
    exo_efi_mem_put(o+36,512,4);exo_efi_mem_put(o+56,8192,4);
    exo_efi_mem_put(o+60,512,4);exo_efi_mem_put(o+68,10,2);
    exo_efi_mem_put(s+8,512,4);exo_efi_mem_put(s+12,4096,4);
    exo_efi_mem_put(s+16,512,4);exo_efi_mem_put(s+20,512,4);
    exo_efi_mem_put(s+36,0x60000020,4);file[512]=0xc3;
}
/* Compare the observer's four outcomes on disposable guest RAM only. */
static void runtime_observer_controls(void)
{
    struct exo_efi_memory_call *memory=&c.services.memory;
    uint64_t table=0;
    assert(!exo_efi_call_read64(memory,c.system+88,&table)&&table);
    assert(exo_efi_observe_runtime(memory,c.system).shape==EXO_RT_SHAPE_PLACEHOLDER);
    assert(!exo_efi_call_put(memory,c.system+88,0,8));
    assert(exo_efi_observe_runtime(memory,c.system).shape==EXO_RT_SHAPE_ABSENT);
    assert(!exo_efi_call_put(memory,c.system+88,UINT64_MAX-1,8));
    assert(exo_efi_observe_runtime(memory,c.system).shape==EXO_RT_SHAPE_UNREADABLE);
    assert(!exo_efi_call_put(memory,c.system+88,BASE+sizeof ram-8,8));
    assert(exo_efi_observe_runtime(memory,c.system).shape==EXO_RT_SHAPE_UNREADABLE);
    assert(exo_efi_observe_runtime(memory,UINT64_MAX-1).shape==EXO_RT_SHAPE_UNREADABLE);
    assert(!exo_efi_call_put(memory,c.system+88,table,8));
    assert(!exo_efi_call_put(memory,table,1,8)&&!exo_efi_call_put(memory,table+0x48,2,8));
    struct exo_efi_runtime_reading value=exo_efi_observe_runtime(memory,c.system);
    assert(value.shape==EXO_RT_SHAPE_UNQUALIFIED&&value.signature==1&&value.get_variable==2);
    assert(!exo_efi_call_put(memory,table,0,8)&&!exo_efi_call_put(memory,table+0x48,0,8));
}
int main(void)
{
    fixture();unsigned char guid[16]={1};
    assert(!exo_efi_context_init(&c,ram,sizeof ram,BASE,file,sizeof file,staging,sizeof staging,guid));
    assert(c.active&&c.initial.rip==BASE+0x101000&&c.initial.rcx==1&&c.initial.rdx==c.system);
    assert(c.initial.rsp%16==8&&ram[0x101000]==0xc3&&c.services.protocol_count==3);
    assert(exo_pe_u64(ram+0x100)==EXO_EFI_SYSTEM_SIGNATURE&&exo_pe_u64(ram+0x160)==c.boot);
    runtime_observer_controls();
    assert(!exo_efi_context_step(&c,&c.initial)); /* ordinary instruction, not executed */
    memcpy(ram+0xa00,exo_efi_loaded_image_guid,16);
    struct exo_efi_amd64_regs cpu=c.initial;
    uint64_t sp=c.initial.rsp-48;
    assert(!exo_efi_call_put(&c.services.memory,sp,c.initial.rip,8));
    cpu.rip=c.trap_base+16*EXO_EFI_BS_HANDLE_PROTOCOL;cpu.rsp=sp;
    cpu.rcx=1;cpu.rdx=BASE+0xa00;cpu.r8=BASE+0xa20;
    assert(exo_efi_context_step(&c,&cpu)==1&&!cpu.rax);
    assert(exo_pe_u64(ram+0xa20)==BASE+0x540);
    /* Exercise the published wide trap, including stack arguments. */
    uint64_t open=exo_pe_u64(ram+0x200+24+8*EXO_EFI_BS_OPEN_PROTOCOL);
    assert(open==BASE+0x1c00);
    cpu.rip=open;cpu.rsp=sp;cpu.rcx=1;cpu.rdx=BASE+0xa00;
    cpu.r8=BASE+0xa28;cpu.r9=1;
    assert(!exo_efi_call_put(&c.services.memory,sp+40,0,8));
    assert(!exo_efi_call_put(&c.services.memory,sp+48,2,8));
    assert(exo_efi_context_step(&c,&cpu)==1&&!cpu.rax&&exo_pe_u64(ram+0xa28)==BASE+0x540);
    cpu.rip=open;cpu.rsp=sp;cpu.r9=999;
    assert(exo_efi_context_step(&c,&cpu)==1&&cpu.rax==EXO_EFI_INVALID);
    cpu.rip=open;cpu.rsp=sp;cpu.r9=1;
    assert(!exo_efi_call_put(&c.services.memory,sp+48,0x10,8));
    assert(exo_efi_context_step(&c,&cpu)==1&&cpu.rax==EXO_EFI_UNSUPPORTED);
    ram[0xa40]='O';ram[0xa42]='K';
    cpu.rip=exo_pe_u64(ram+0x608);cpu.rsp=sp;cpu.rcx=BASE+0x600;cpu.rdx=BASE+0xa40;
    assert(exo_efi_context_step(&c,&cpu)==1&&!cpu.rax&&c.text.cells[0]=='O'&&c.text.cells[1]=='K');
    cpu.rip=c.return_trap;assert(exo_efi_context_step(&c,&cpu)==2&&!c.active);
    assert(exo_efi_context_step(&c,&cpu)==-1);
    assert(!exo_efi_context_init(&c,ram,sizeof ram,BASE,file,sizeof file,staging,sizeof staging,guid));
    cpu=c.initial;sp=c.initial.rsp-48;
    assert(!exo_efi_call_put(&c.services.memory,sp,c.initial.rip,8));
    cpu.rip=c.trap_base+16*EXO_EFI_BS_EXIT;cpu.rsp=sp;
    /* A foreign handle must not terminate the active image. */
    cpu.rcx=2;cpu.rdx=EXO_EFI_ERROR(9);cpu.r8=0;cpu.r9=0;
    assert(exo_efi_context_step(&c,&cpu)==1&&c.active&&cpu.rax==EXO_EFI_INVALID);
    cpu.rip=c.trap_base+16*EXO_EFI_BS_EXIT;cpu.rsp=sp;
    cpu.rcx=1;cpu.r8=4;
    assert(exo_efi_context_step(&c,&cpu)==1&&c.active&&cpu.rax==EXO_EFI_UNSUPPORTED);
    cpu.rip=c.trap_base+16*EXO_EFI_BS_EXIT;cpu.rsp=sp;
    cpu.r8=0;
    assert(exo_efi_context_step(&c,&cpu)==2&&!c.active&&cpu.rip==c.return_trap&&cpu.rax==EXO_EFI_ERROR(9));
    assert(exo_efi_context_step(&c,&cpu)==-1);
    puts("EFI context image mapping, tables, console, CPU state and terminal Exit PASS");return 0;
}
