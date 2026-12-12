/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "skrillex/x64_run.h"
#include "../exoboot/core/efi_context.h"
#include "exoboot_efi_runtime_witness.h"
#define BASE UINT64_C(0x100000)
#define RAM_BYTES (384u*1024u*1024u)
#define TABLE UINT64_C(0x40000000)
#define DEFAULT_LIMIT 100000000u
#define MAX_LIMIT 500000000u
#define SERVICE_LIMIT 65536u
#define TRACE_COUNT 64u
#define WITNESS_STEPS 12000000u
#define WITNESS_EXTENDED_STEPS 36000000u
#define WITNESS_FOUR_MIB_STEPS 60000000u
#ifndef EXO_EFI_WITNESS_BASE
#define EXO_EFI_WITNESS_BASE UINT64_C(0x2800000)
#endif
#ifndef EXO_EFI_WITNESS_PAGES
#define EXO_EFI_WITNESS_PAGES UINT64_C(16384)
#endif
#define WITNESS_MIB (1024u*1024u)
struct instruction_trace {
    uint64_t pc,next,reg[16],flags,mem_address,mem_value;
    unsigned mem_width,byte_count,mem_valid;
    unsigned char bytes[15];
};
static unsigned char tables[3*4096];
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
/* Diagnostic only. A reported compatibility stop is not a boot pass.
 * Only use the trusted distribution kernel acquired by CI. */
static unsigned witness_bytes(unsigned steps)
{
    if(steps==WITNESS_STEPS)return 2u*WITNESS_MIB;
    if(steps==WITNESS_EXTENDED_STEPS)return 3u*WITNESS_MIB;
    if(steps==WITNESS_FOUR_MIB_STEPS)return 4u*WITNESS_MIB;
#ifdef EXO_EFI_ENABLE_ARCH_EXTENDED_WITNESS
    if(steps==72000000u)return 6u*WITNESS_MIB;
    if(steps==120000000u)return 8u*WITNESS_MIB;
    if(steps==200000000u)return 12u*WITNESS_MIB;
    if(steps==300000000u)return 16u*WITNESS_MIB;
    if(steps==500000000u)return 24u*WITNESS_MIB;
#endif
    return 0;
}
static int check_witness(const unsigned char *ram,const unsigned char *prefix,unsigned bytes)
{
    if(context.memory.exited)return 2;
    for(size_t i=0;i<context.memory.count;i++){
        const struct exo_efi_range *r=&context.memory.ranges[i];
        if(r->base==EXO_EFI_WITNESS_BASE&&r->pages==EXO_EFI_WITNESS_PAGES&&r->type==EXO_EFI_LOADER_CODE){
            if(r->base<BASE||r->base-BASE>RAM_BYTES||bytes>RAM_BYTES-(r->base-BASE)||
               (bytes+4095u)/4096u>r->pages)return 2;
            const unsigned char *out=ram+(size_t)(r->base-BASE);
            for(size_t n=0;n<bytes;n++){
                if(out[n]!=prefix[n]){
                    printf("LINUX_EFI_WITNESS match=0 first_difference=%zu\n",n);
                    return 2;
                }
            }
            printf("LINUX_EFI_WITNESS match=1 bytes=%u\n",bytes);
            return 0;
        }
    }
    return 2;
}
static void report_runtime_shape(void)
{
    static const char *const shape[]={"unreadable","absent","placeholder","unqualified"};
    struct exo_efi_runtime_reading sample=exo_efi_observe_runtime(
        &context.services.memory,context.system);
    if(sample.shape==EXO_RT_SHAPE_PLACEHOLDER||sample.shape==EXO_RT_SHAPE_UNQUALIFIED)
        printf("LINUX_EFI_RUNTIME state=%s signature=%llx getvariable=%llx\n",
            shape[sample.shape],(unsigned long long)sample.signature,
            (unsigned long long)sample.get_variable);
    else
        printf("LINUX_EFI_RUNTIME state=%s\n",shape[sample.shape]);
}
static int probe(unsigned char *file,size_t n,unsigned limit,const unsigned char *prefix)
{
    if(n<0x206||memcmp(file+0x202,"HdrS",4)||memcmp(file,"MZ",2))return 2;
    uint32_t pe=exo_pe_u32(file+60);
    if(pe>n||n-pe<136||memcmp(file+pe,"PE\0\0",4))return 2;
    const unsigned char *o=file+pe+24;
    if(exo_pe_u16(file+pe+4)!=EXO_PE_X64||exo_pe_u16(o)!=0x20b||exo_pe_u16(o+68)!=10)return 2;
    printf("LINUX_EFI_INPUT bytes=%zu image=%u entry=%x base=%llx alignment=%u/%u sections=%u\n",
        n,exo_pe_u32(o+56),exo_pe_u32(o+16),(unsigned long long)exo_pe_u64(o+24),
        exo_pe_u32(o+32),exo_pe_u32(o+36),exo_pe_u16(file+pe+6));
    struct exo_efi_pe_info info;
    if(exo_efi_pe_inspect(file,n,EXO_PE_X64,&info)){
        puts("LINUX_EFI_STOP stage=pe_inspect retired=0");return prefix?2:0;
    }
    unsigned dirs=exo_pe_u32(o+108);
    printf("LINUX_EFI_PE flags=%x reloc_rva=%x reloc_size=%u\n",
        exo_pe_u16(file+pe+22),dirs>5?exo_pe_u32(o+152):0,dirs>5?exo_pe_u32(o+156):0);
    unsigned char *ram=calloc(1,RAM_BYTES),*stage=malloc(info.image_size);
    if(!ram||!stage){free(ram);free(stage);return 2;}
    unsigned char guid[16]={1};
    if(exo_efi_context_init_policy(&context,ram,RAM_BYTES,BASE,file,n,stage,info.image_size,guid,1)){
        puts("LINUX_EFI_STOP stage=context_map retired=0");free(stage);free(ram);return prefix?2:0;
    }
    free(stage);
    printf("LINUX_EFI_MAPPED base=%llx entry=%llx\n",(unsigned long long)context.image_base,
        (unsigned long long)context.initial.rip);
    report_runtime_shape();
    exo_efi_mem_put(tables,(TABLE+4096)|3,8);
    exo_efi_mem_put(tables+4096,(TABLE+8192)|3,8);
    for(unsigned i=0;i<193;i++)exo_efi_mem_put(tables+8192+i*8,((uint64_t)i*0x200000)|0x83,8);
    if(skr_machine_map_ram(&machine,BASE,ram,RAM_BYTES,7)!=SKR_MACHINE_OK||
       skr_machine_map_ram(&machine,TABLE,tables,sizeof tables,3)!=SKR_MACHINE_OK||
       skr_x64_lapic_map(&lapic,&machine,SKR_X64_LAPIC_BASE)!=SKR_MACHINE_OK){free(ram);return 2;}
    const SkrX64MmuConfig paging={.cr3=TABLE,.physical_address_bits=48,.write_protect=1,.nx_enabled=1};
    const SkrX64SystemConfig sys={.idt={.cs=8,.ss=16},.lapic=&lapic};
    SkrX64SystemState cpu={.rflags=2,.defined_flags=SKR_X64_SYSTEM_DEFINED_FLAGS};
    to_cpu(&cpu,&context.initial);
    unsigned steps=0,calls=0;
    struct instruction_trace recent[TRACE_COUNT]={0};
    unsigned stop_reported=0;
    while(steps<limit&&calls<SERVICE_LIMIT){
        struct exo_efi_amd64_regs regs;from_cpu(&cpu,&regs);
        if((cpu.cr3_loaded&&cpu.cr3!=TABLE)||context.memory.exited){
            printf("LINUX_EFI_STOP stage=%s retired=%u calls=%u\n",
                context.memory.exited?"exit_boot_services":"address_space",steps,calls);
            stop_reported=1;break;
        }
        uint64_t target=regs.rip;
        unsigned boot_call=target>=context.trap_base&&target-context.trap_base<EXO_EFI_TRAP_BYTES;
        unsigned slot=boot_call?(unsigned)((target-context.trap_base)/16):UINT32_MAX;
        uint64_t alloc_input=0;
        if(boot_call&&slot==EXO_EFI_BS_ALLOCATE_PAGES){
            int valid=exo_efi_call_read64(&context.services.memory,regs.r9,&alloc_input)==0;
            printf("LINUX_EFI_ALLOC type=%llu memtype=%llu pages=%llu input=%llx valid=%d\n",
                (unsigned long long)regs.rcx,(unsigned long long)regs.rdx,
                (unsigned long long)regs.r8,(unsigned long long)alloc_input,valid);
        }
        uint64_t map_size_ptr=regs.rcx,map_desc_ptr=regs.r9,map_capacity=0;
        unsigned map_query=boot_call&&slot==EXO_EFI_BS_GET_MEMORY_MAP;
        int map_size_valid=map_query&&!exo_efi_call_read64(&context.services.memory,map_size_ptr,&map_capacity);
        uint64_t old_key=context.memory.key,output_ptr=regs.r9;
        /* Record only the bounded guest GUID, without supplying any protocol. */
        unsigned locate_query=boot_call&&slot==EXO_EFI_BS_LOCATE_PROTOCOL;
        unsigned char locate_guid[16];
        int locate_valid=locate_query&&!exo_gmem_read(&context.guest,regs.rcx,locate_guid,sizeof locate_guid);
        int rc=exo_efi_context_step(&context,&regs);
        if(locate_valid&&rc==1){
            printf("LINUX_EFI_LOCATE_GUID retired=%u bytes=",steps);
            for(unsigned i=0;i<sizeof locate_guid;i++)printf("%02x",(unsigned)locate_guid[i]);
            printf(" status=%llx\n",(unsigned long long)regs.rax);
        }
        if(map_query&&rc==1){
            uint64_t size=0,desc=0;
            int size_valid=!exo_efi_call_read64(&context.services.memory,map_size_ptr,&size);
            int desc_valid=!exo_efi_call_read64(&context.services.memory,map_desc_ptr,&desc);
            printf("LINUX_EFI_MAP capacity=%llu capacity_valid=%d size=%llu size_valid=%d desc=%llu desc_valid=%d status=%llx key=%llu\n",
                (unsigned long long)map_capacity,map_size_valid,(unsigned long long)size,size_valid,
                (unsigned long long)desc,desc_valid,(unsigned long long)regs.rax,(unsigned long long)context.memory.key);
        }
        if(boot_call&&slot==EXO_EFI_BS_ALLOCATE_PAGES&&rc==1&&!regs.rax){
            uint64_t out=0;
            if(exo_efi_call_read64(&context.services.memory,output_ptr,&out)){free(ram);return 2;}
            printf("LINUX_EFI_ALLOC_OK base=%llx key_before=%llu key_after=%llu\n",
                (unsigned long long)out,(unsigned long long)old_key,(unsigned long long)context.memory.key);
        }
        if(rc<0||rc==2){
            printf("LINUX_EFI_STOP stage=%s rip=%llx status=%llx retired=%u calls=%u\n",
                rc<0?"trap":"image_return",(unsigned long long)regs.rip,
                (unsigned long long)regs.rax,steps,calls);stop_reported=1;break;
        }
        if(rc==1){
            calls++;to_cpu(&cpu,&regs);
            printf("LINUX_EFI_SERVICE slot=%u target=%llx return=%llx status=%llx retired=%u\n",slot,
                (unsigned long long)target,(unsigned long long)regs.rip,(unsigned long long)regs.rax,steps);
        }else{
            if(cpu.rip<context.image_base||cpu.rip-context.image_base>=context.image_bytes){
                printf("LINUX_EFI_STOP stage=outside_image rip=%llx retired=%u calls=%u\n",
                    (unsigned long long)cpu.rip,steps,calls);stop_reported=1;break;
            }
            struct instruction_trace *trace=&recent[steps%TRACE_COUNT];
            *trace=(struct instruction_trace){.pc=cpu.rip,.flags=cpu.rflags};
            memcpy(trace->reg,cpu.registers,sizeof trace->reg);
            size_t remaining=(size_t)(context.image_bytes-(cpu.rip-context.image_base));
            trace->byte_count=(unsigned)(remaining<sizeof trace->bytes?remaining:sizeof trace->bytes);
            memcpy(trace->bytes,ram+(size_t)(cpu.rip-BASE),trace->byte_count);
            SkrX64RunResult result;
            SkrX64RunStatus status=skr_x64_run_system(&machine,&paging,&sys,BASE,RAM_BYTES,&cpu,1,SKR_X64_RUN_REFERENCE,&result);
            if(status!=SKR_X64_RUN_BUDGET_EXHAUSTED||result.instructions!=1){
                printf("LINUX_EFI_STOP stage=cpu status=%s rip=%llx opcode=%x retired=%u calls=%u\n",
                    skr_x64_run_status_name(status),(unsigned long long)cpu.rip,result.stop_opcode,steps,calls);stop_reported=1;break;
            }
            trace->next=cpu.rip;
            trace->mem_address=result.memory_address;
            trace->mem_width=result.memory_width;
            if(trace->mem_width&&trace->mem_width<=8&&trace->mem_address>=BASE&&
               trace->mem_address-BASE<=RAM_BYTES-trace->mem_width){
                const unsigned char *operand=ram+(size_t)(trace->mem_address-BASE);
                for(unsigned byte=0;byte<trace->mem_width;byte++)
                    trace->mem_value|=(uint64_t)operand[byte]<<(byte*8);
                trace->mem_valid=1;
            }
            if(trace->byte_count>=2&&trace->bytes[0]==0x0f&&trace->bytes[1]==0xa2){
                printf("LINUX_EFI_CPUID rip=%llx leaf=%08x subleaf=%08x eax=%08x ebx=%08x ecx=%08x edx=%08x\n",
                    (unsigned long long)trace->pc,(unsigned)(uint32_t)trace->reg[0],
                    (unsigned)(uint32_t)trace->reg[1],(unsigned)(uint32_t)cpu.registers[0],
                    (unsigned)(uint32_t)cpu.registers[3],(unsigned)(uint32_t)cpu.registers[1],
                    (unsigned)(uint32_t)cpu.registers[2]);
            }
            steps++;
            if(steps%1000000==0)printf("LINUX_EFI_PROGRESS retired=%u rip=%llx calls=%u rax=%llx rcx=%llx rdi=%llx\n",
                steps,(unsigned long long)cpu.rip,calls,(unsigned long long)cpu.registers[0],
                (unsigned long long)cpu.registers[1],(unsigned long long)cpu.registers[7]);
        }
    }
    if(!stop_reported)printf("LINUX_EFI_STOP stage=%s retired=%u calls=%u\n",
        steps==limit?"budget":"service_budget",steps,calls);
    unsigned count=steps<TRACE_COUNT?steps:TRACE_COUNT;
    for(unsigned i=0;i<count;i++){
        const struct instruction_trace *trace=&recent[(steps-count+i)%TRACE_COUNT];
        printf("LINUX_EFI_TRACE rip=%llx rva=%llx\n",(unsigned long long)trace->pc,
            (unsigned long long)(trace->pc-context.image_base));
        printf("LINUX_EFI_INSN rip=%llx next=%llx flags=%llx bytes=",
            (unsigned long long)trace->pc,(unsigned long long)trace->next,(unsigned long long)trace->flags);
        for(unsigned j=0;j<trace->byte_count;j++)printf("%02x",trace->bytes[j]);
        printf(" mem=%llx width=%u observed_after=%llx valid=%u",
            (unsigned long long)trace->mem_address,trace->mem_width,
            (unsigned long long)trace->mem_value,trace->mem_valid);
        for(unsigned j=0;j<16;j++)printf(" r%u=%llx",j,(unsigned long long)trace->reg[j]);
        puts("");
    }
    printf("LINUX_EFI_FINAL rip=%llx rsp=%llx rax=%llx rcx=%llx rdx=%llx rflags=%llx\n",
        (unsigned long long)cpu.rip,(unsigned long long)cpu.registers[4],
        (unsigned long long)cpu.registers[0],(unsigned long long)cpu.registers[1],
        (unsigned long long)cpu.registers[2],(unsigned long long)cpu.rflags);
    if(cpu.rip>=context.image_base&&cpu.rip-context.image_base<context.image_bytes){
        size_t off=(size_t)(cpu.rip-BASE),remain=(size_t)(context.image_bytes-(cpu.rip-context.image_base));
        printf("LINUX_EFI_STOP_BYTES ");
        for(size_t j=0;j<15&&j<remain;j++)printf("%02x",ram[off+j]);
        puts("");
    }
    int rc=0;
    if(prefix){
        if(stop_reported||steps!=limit||calls!=12)
            rc=2;
        else
            rc=check_witness(ram,prefix,witness_bytes(limit));
        if(rc)fputs("decompression witness not established\n",stderr);
    }
    free(ram);return rc;
}
static int parse_limit(const char *s,unsigned *limit)
{
    unsigned value=0;
    if(!*s)return -1;
    for(;*s;s++){
        if(*s<'0'||*s>'9')return -1;
        unsigned digit=(unsigned)(*s-'0');
        if(value>(MAX_LIMIT-digit)/10)return -1;
        value=value*10+digit;
    }
    if(!value)return -1;
    *limit=value;
    return 0;
}
int main(int argc,char **argv)
{
    unsigned limit=DEFAULT_LIMIT;
    if(argc<2||argc>4||(argc>=3&&parse_limit(argv[2],&limit))||
       (argc==4&&!witness_bytes(limit))){
        fprintf(stderr,"usage: %s KERNEL.efi [MAX_STEPS (1..%u) [PREFIX (only at %u, %u or %u)]]\n",
            argv[0],MAX_LIMIT,WITNESS_STEPS,WITNESS_EXTENDED_STEPS,WITNESS_FOUR_MIB_STEPS);
#ifdef EXO_EFI_ENABLE_ARCH_EXTENDED_WITNESS
        fputs("This Arch diagnostic build also accepts 6 MiB at 72000000, 8 MiB at 120000000, 12 MiB at 200000000, 16 MiB at 300000000 or 24 MiB at 500000000 steps.\n",stderr);
#endif
        return 2;
    }
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    if(fseek(f,0,SEEK_END)){fclose(f);return 2;}
    long size=ftell(f);
    if(size<=0||size>64*1024*1024||fseek(f,0,SEEK_SET)){fclose(f);return 2;}
    unsigned char *p=malloc((size_t)size);
    if(!p){fclose(f);return 2;}
    size_t n=fread(p,1,(size_t)size,f);
    int closed=fclose(f);
    unsigned char *prefix=NULL;
    if(!closed&&n==(size_t)size&&argc==4){
        FILE *ref=fopen(argv[3],"rb");
        unsigned bytes=witness_bytes(limit);
        prefix=malloc(bytes);
        if(!ref||!prefix||fread(prefix,1,bytes,ref)!=bytes||
           fgetc(ref)!=EOF||ferror(ref)||memcmp(prefix,"\x7f""ELF",4))closed=1;
        if(ref&&fclose(ref))closed=1;
        if(closed)fprintf(stderr,"expected exactly %u MiB of reference ELF prefix\n",bytes/WITNESS_MIB);
    }
    int rc=closed||n!=(size_t)size?2:probe(p,n,limit,prefix);
    free(prefix);free(p);return rc;
}
