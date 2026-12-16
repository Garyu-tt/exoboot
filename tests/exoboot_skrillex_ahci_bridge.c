/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include "skrillex/x64_run.h"
#include "../exoboot/core/skrillex_ahci.h"

/*
 * GPLv2-compatible integration regression only.  Trusted host code creates
 * identity paging and descriptor contents; real AMD64 guest instructions then
 * write those descriptors into guest RAM, discover and enable the PCI
 * function, program BAR5 registers and issue every command.  This is not a
 * firmware launcher, Linux/libata qualification or a physical-device result.
 */

enum {
    GUEST_BYTES = 65536,
    BOUNCE_BYTES = 4096,
    AHCI_BAR = 0x100000,
    TABLE_BASE = 0x800000,
    CODE = 0x6000,
    RECEIPT = 0x7000,
    DISK_CLB = 0x1000,
    OPTICAL_CLB = 0x1800,
    DISK_FB = 0x2000,
    OPTICAL_FB = 0x2400,
    DISK_TABLE = 0x3000,
    OPTICAL_TABLE = 0x3200,
    DISK_DATA = 0x4000,
    OPTICAL_DATA = 0x5000,
    INSTALL_LBA = 64,
    INSTALL_SECTORS = 4,
    ISO_LBA = 16,
    ISO_BYTES = 2048,
    TRANSFER_BYTES = INSTALL_SECTORS * 512 + ISO_BYTES,
    PROGRAM_BYTES = 1024,
    PROGRAM_BUDGET = 512
};

struct file_media {
    FILE *file;
    uint64_t bytes;
    unsigned writable;
    unsigned reads;
    unsigned writes;
    unsigned flushes;
    unsigned fail_flush;
};

struct irq_trace {
    unsigned calls;
    unsigned level;
    unsigned rises;
    unsigned falls;
};

struct program {
    unsigned char bytes[PROGRAM_BYTES];
    size_t size;
};

struct bridge_runtime {
    SkrMachine machine;
    SkrX64Lapic lapic;
    unsigned char tables[3 * 4096];
    struct exo_ahci_dual_device device;
    struct irq_trace irq;
};

static unsigned char guest[GUEST_BYTES];
static unsigned char bounce[BOUNCE_BYTES];
static struct exo_gmem_region guest_region = {
    .base = 0,
    .size = sizeof guest,
    .ram = guest,
    .permissions = EXO_GMEM_READ | EXO_GMEM_WRITE
};
static struct exo_gmem guest_memory = {&guest_region, 1};

static int file_seek(struct file_media *media, uint64_t offset, size_t bytes)
{
    if (!media || !media->file || !bytes || offset > media->bytes ||
        bytes > media->bytes - offset || offset > (uint64_t)INT64_MAX)
        return -1;
    if (fseeko(media->file, (off_t)offset, SEEK_SET) ||
        (uint64_t)ftello(media->file) != offset)
        return -1;
    return 0;
}

static int file_read(void *context, uint64_t offset, void *bytes, size_t size)
{
    struct file_media *media = context;
    if (!bytes || file_seek(media, offset, size))
        return -1;
    ++media->reads;
    return fread(bytes, 1, size, media->file) == size ? 0 : -1;
}

static int file_write(void *context, uint64_t offset, const void *bytes,
                      size_t size)
{
    struct file_media *media = context;
    if (!media || !media->writable || !bytes || file_seek(media, offset, size))
        return -1;
    ++media->writes;
    return fwrite(bytes, 1, size, media->file) == size ? 0 : -1;
}

static int file_flush(void *context)
{
    struct file_media *media = context;
    if (!media || !media->writable || !media->file)
        return -1;
    ++media->flushes;
    if (media->fail_flush)
        return -1;
    return fflush(media->file) || fsync(fileno(media->file)) ? -1 : 0;
}

static const struct exo_block_ops writable_ops = {
    file_read, file_write, file_flush
};
static const struct exo_block_ops readonly_ops = {
    file_read, NULL, NULL
};

static int attach_file(struct file_media *media, struct exo_block *block,
                       FILE *file, uint32_t sector_size, unsigned writable)
{
    struct stat st;
    if (!media || !block || !file ||
        fstat(fileno(file), &st) || !S_ISREG(st.st_mode) ||
        (writable && st.st_nlink != 1) ||
        (sector_size != 512 && sector_size != 2048) ||
        fseeko(file, 0, SEEK_END))
        return -1;
    off_t size = ftello(file);
    if (size <= 0 || (uint64_t)size % sector_size)
        return -1;
    *media = (struct file_media){
        .file = file, .bytes = (uint64_t)size, .writable = !!writable
    };
    *block = (struct exo_block){
        writable ? &writable_ops : &readonly_ops,
        media,
        (uint64_t)size / sector_size,
        sector_size,
        !writable
    };
    return exo_block_valid(block) ? 0 : -1;
}

static void irq_set(void *context, unsigned level)
{
    struct irq_trace *trace = context;
    assert(trace && level <= 1);
    if (level != trace->level) {
        if (level)
            ++trace->rises;
        else
            ++trace->falls;
    }
    trace->level = level;
    ++trace->calls;
}

static void put64(unsigned char *bytes, uint64_t value)
{
    exo_ahci_put32(bytes, (uint32_t)value);
    exo_ahci_put32(bytes + 4, (uint32_t)(value >> 32));
}

static uint32_t get_be32(const unsigned char *bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) |
           ((uint32_t)bytes[2] << 8) | bytes[3];
}

static void emit8(struct program *program, unsigned value)
{
    assert(program && program->size < sizeof program->bytes);
    program->bytes[program->size++] = (unsigned char)value;
}

static void emit32(struct program *program, uint32_t value)
{
    for (unsigned byte = 0; byte < 4; ++byte)
        emit8(program, value >> (byte * 8));
}

static void emit64(struct program *program, uint64_t value)
{
    emit32(program, (uint32_t)value);
    emit32(program, (uint32_t)(value >> 32));
}

static void mov_dx(struct program *program, unsigned port)
{
    emit8(program, 0xba);
    emit32(program, port);
}

static void mov_eax(struct program *program, uint32_t value)
{
    emit8(program, 0xb8);
    emit32(program, value);
}

static void out_eax(struct program *program)
{
    emit8(program, 0xef);
}

static void in_eax(struct program *program)
{
    emit8(program, 0xed);
}

static void mov_rbx(struct program *program, uint64_t value)
{
    emit8(program, 0x48);
    emit8(program, 0xbb);
    emit64(program, value);
}

static void mov_rdi(struct program *program, uint64_t value)
{
    emit8(program, 0x48);
    emit8(program, 0xbf);
    emit64(program, value);
}

static void store_rdi(struct program *program, uint32_t offset)
{
    emit8(program, 0x89);
    emit8(program, 0x87);
    emit32(program, offset);
}

static void store_rbx(struct program *program, uint32_t offset,
                      uint32_t value)
{
    mov_eax(program, value);
    emit8(program, 0x89);
    emit8(program, 0x83);
    emit32(program, offset);
}

static void mmio_write(struct program *program, uint32_t offset,
                       uint32_t value)
{
    store_rbx(program, offset, value);
}

static void mmio_read(struct program *program, uint32_t offset,
                      uint32_t receipt_offset)
{
    emit8(program, 0x8b);
    emit8(program, 0x83);
    emit32(program, offset);
    store_rdi(program, receipt_offset);
}

static void halt(struct program *program)
{
    emit8(program, 0xf4);
}

static void pci_select(struct program *program, uint32_t address)
{
    mov_dx(program, 0xcf8);
    mov_eax(program, address);
    out_eax(program);
}

static void pci_read32(struct program *program, uint32_t address,
                       uint32_t receipt_offset)
{
    pci_select(program, address);
    mov_dx(program, 0xcfc);
    in_eax(program);
    store_rdi(program, receipt_offset);
}

static void pci_write32(struct program *program, uint32_t address,
                        uint32_t value)
{
    pci_select(program, address);
    mov_dx(program, 0xcfc);
    mov_eax(program, value);
    out_eax(program);
}

static void build_tables(unsigned char tables[3 * 4096])
{
    memset(tables, 0, 3 * 4096);
    put64(tables, (TABLE_BASE + 4096) | 3u);
    put64(tables + 4096, (TABLE_BASE + 8192) | 3u);
    put64(tables + 8192, UINT64_C(0x83));
}

static void runtime_init(struct bridge_runtime *runtime,
                         const struct exo_media_bus *bus)
{
    assert(runtime && bus);
    memset(runtime, 0, sizeof *runtime);
    build_tables(runtime->tables);
    assert(!exo_dual_device_init(&runtime->device, &guest_memory, bus,
        bounce, sizeof bounce, 0x1b36, 0x000d, 0, 5, 0, AHCI_BAR,
        irq_set, &runtime->irq));
    assert(runtime->irq.calls == 1 && !runtime->irq.level);
    assert(skr_machine_map_ram(&runtime->machine, 0, guest, sizeof guest,
        SKR_MACHINE_READ | SKR_MACHINE_WRITE | SKR_MACHINE_EXECUTE) ==
        SKR_MACHINE_OK);
    assert(skr_machine_map_ram(&runtime->machine, TABLE_BASE, runtime->tables,
        sizeof runtime->tables, SKR_MACHINE_READ | SKR_MACHINE_WRITE) ==
        SKR_MACHINE_OK);
    assert(exo_skr_ahci_map(&runtime->machine, &runtime->device) ==
        SKR_MACHINE_OK);
    assert(skr_x64_lapic_map(&runtime->lapic, &runtime->machine,
        SKR_X64_LAPIC_BASE) == SKR_MACHINE_OK);
}

static SkrX64RunStatus run_program(struct bridge_runtime *runtime,
                                   const struct program *program,
                                   SkrX64RunMode mode,
                                   SkrX64RunResult *result)
{
    assert(runtime && program && program->size &&
           program->size <= PROGRAM_BYTES && result);
    memcpy(guest + CODE, program->bytes, program->size);
    const SkrX64MmuConfig paging = {
        .cr3 = TABLE_BASE,
        .physical_address_bits = 48,
        .write_protect = 1,
        .nx_enabled = 1
    };
    const SkrX64SystemConfig system = {
        .idt = {.cs = 8, .ss = 16},
        .lapic = &runtime->lapic,
        .port_io = exo_skr_ahci_port_io,
        .port_io_context = &runtime->device
    };
    SkrX64SystemState state = {
        .rip = CODE,
        .rflags = 2,
        .defined_flags = SKR_X64_SYSTEM_DEFINED_FLAGS
    };
    return skr_x64_run_system(&runtime->machine, &paging, &system,
        CODE, program->size, &state, PROGRAM_BUDGET, mode, result);
}

static void run_to_halt(struct bridge_runtime *runtime,
                        const struct program *program, SkrX64RunMode mode,
                        unsigned require_ports, unsigned require_mmio)
{
    SkrX64RunResult result;
    SkrX64RunStatus status = run_program(runtime, program, mode, &result);
    if (status != SKR_X64_RUN_HALTED)
        fprintf(stderr,
            "bridge guest stop=%s pc=%llx retired=%zu opcode=%x "
            "memory=%s address=%llx port=%04x/%u/%s\n",
            skr_x64_run_status_name(status),
            (unsigned long long)result.guest_pc, result.instructions,
            result.stop_opcode, skr_machine_status_name(result.memory_status),
            (unsigned long long)result.memory_address,
            result.port_io_port, result.port_io_width,
            skr_machine_status_name(result.port_io_status));
    assert(status == SKR_X64_RUN_HALTED);
    assert(result.instructions && result.guest_pc == CODE + program->size);
    if (require_ports)
        assert(result.port_io_accesses >= require_ports);
    if (require_mmio)
        assert(result.mmio_accesses >= require_mmio);
    if (mode == SKR_X64_RUN_NATIVE)
        assert(result.native_blocks);
}

static void guest_configure(struct bridge_runtime *runtime,
                            SkrX64RunMode mode)
{
    struct program program = {0};
    memset(guest + RECEIPT, 0, 64);
    mov_rdi(&program, RECEIPT);
    pci_read32(&program, 0x80002800, 0);
    pci_read32(&program, 0x80002808, 4);
    pci_write32(&program, 0x80002824, UINT32_MAX);
    pci_read32(&program, 0x80002824, 8);
    pci_write32(&program, 0x80002824, AHCI_BAR);
    pci_select(&program, 0x80002804);
    mov_dx(&program, 0xcfc);
    mov_eax(&program, 6);
    out_eax(&program);
    in_eax(&program);
    store_rdi(&program, 12);
    mov_rbx(&program, AHCI_BAR);
    mmio_write(&program, 0x100, DISK_CLB);
    mmio_write(&program, 0x108, DISK_FB);
    mmio_write(&program, 0x118, EXO_PX_ST | EXO_PX_FRE);
    mmio_write(&program, 0x180, OPTICAL_CLB);
    mmio_write(&program, 0x188, OPTICAL_FB);
    mmio_write(&program, 0x198, EXO_PX_ST | EXO_PX_FRE);
    halt(&program);
    run_to_halt(runtime, &program, mode, 12, 6);
    assert(exo_ahci_le32(guest + RECEIPT) == UINT32_C(0x000d1b36));
    assert(exo_ahci_le32(guest + RECEIPT + 4) == UINT32_C(0x01060100));
    assert(exo_ahci_le32(guest + RECEIPT + 8) == UINT32_C(0xfffff000));
    assert((exo_ahci_le32(guest + RECEIPT + 12) & 0xffffu) == 6);
    assert(runtime->device.pci.command == 6 &&
           runtime->device.pci.bar5 == AHCI_BAR &&
           !runtime->device.pci.probing);
}

static void emit_ram_block(struct program *program, uint64_t address,
                           const unsigned char *bytes, size_t size)
{
    assert(program && bytes && size && !(size % 4));
    mov_rbx(program, address);
    for (size_t offset = 0; offset < size; offset += 4)
        store_rbx(program, (uint32_t)offset, exo_ahci_le32(bytes + offset));
}

static void install_guest_descriptors(struct bridge_runtime *runtime,
                                      uint64_t header_address,
                                      const unsigned char header[32],
                                      uint64_t table_address,
                                      const unsigned char table[256],
                                      SkrX64RunMode mode)
{
    struct program program = {0};
    emit_ram_block(&program, header_address, header, 32);
    emit_ram_block(&program, table_address, table, 256);
    halt(&program);
    run_to_halt(runtime, &program, mode, 0, 0);
}

static void setup_disk_command(struct bridge_runtime *runtime,
                               SkrX64RunMode mode, unsigned command,
                               uint64_t lba, unsigned sectors, uint64_t data)
{
    unsigned char header[32] = {0};
    unsigned char table[256] = {0};
    unsigned write = command == 0x35;
    unsigned prds = sectors ? 1u : 0u;
    exo_ahci_put32(header, 5u | (write ? 0x40u : 0u) | (prds << 16));
    put64(header + 8, DISK_TABLE);
    table[0] = 0x27;
    table[1] = 0x80;
    table[2] = (unsigned char)command;
    table[4] = (unsigned char)lba;
    table[5] = (unsigned char)(lba >> 8);
    table[6] = (unsigned char)(lba >> 16);
    table[7] = 0x40;
    table[8] = (unsigned char)(lba >> 24);
    table[9] = (unsigned char)(lba >> 32);
    table[10] = (unsigned char)(lba >> 40);
    table[12] = (unsigned char)sectors;
    table[13] = (unsigned char)(sectors >> 8);
    if (sectors) {
        put64(table + 128, data);
        exo_ahci_put32(table + 140,
            UINT32_C(0x80000000) | (sectors * 512u - 1u));
    }
    install_guest_descriptors(runtime, DISK_CLB, header, DISK_TABLE, table,
                              mode);
}

static void setup_optical_command(struct bridge_runtime *runtime,
                                  SkrX64RunMode mode,
                                  const unsigned char cdb[12], size_t bytes)
{
    unsigned char header[32] = {0};
    unsigned char table[256] = {0};
    exo_ahci_put32(header, 0x25u | (bytes ? 1u << 16 : 0));
    put64(header + 8, OPTICAL_TABLE);
    table[0] = 0x27;
    table[1] = 0x80;
    table[2] = 0xa0;
    table[3] = 1;
    memcpy(table + 64, cdb, 12);
    if (bytes) {
        put64(table + 128, OPTICAL_DATA);
        exo_ahci_put32(table + 140,
            UINT32_C(0x80000000) | ((uint32_t)bytes - 1u));
    }
    install_guest_descriptors(runtime, OPTICAL_CLB, header, OPTICAL_TABLE,
                              table, mode);
}

static void issue_guest_command_status(struct bridge_runtime *runtime,
                                       unsigned optical, SkrX64RunMode mode,
                                       unsigned expected_error)
{
    uint32_t base = optical ? 0x180u : 0x100u;
    struct program program = {0};
    memset(guest + RECEIPT, 0, 32);
    mov_rbx(&program, AHCI_BAR);
    mov_rdi(&program, RECEIPT);
    mmio_write(&program, base + 0x10, UINT32_MAX);
    mmio_write(&program, base + 0x38, 1);
    mmio_read(&program, base + 0x38, 0);
    mmio_read(&program, base + 0x10, 4);
    mmio_read(&program, base + 0x20, 8);
    halt(&program);
    run_to_halt(runtime, &program, mode, 0, 5);
    assert(exo_ahci_le32(guest + RECEIPT) == 0);
    uint32_t events = exo_ahci_le32(guest + RECEIPT + 4);
    assert(events & EXO_PX_DHRS);
    assert((events & (EXO_PX_HBFS | EXO_PX_TFES)) ==
           (expected_error ? EXO_PX_TFES : 0));
    assert(exo_ahci_le32(guest + RECEIPT + 8) ==
           (expected_error ? (expected_error << 8) | 0x51u : 0x50u));
}

static void issue_guest_command(struct bridge_runtime *runtime,
                                unsigned optical, SkrX64RunMode mode)
{
    issue_guest_command_status(runtime, optical, mode, 0);
}

static void guest_check_empty_drive(struct bridge_runtime *runtime,
                                    SkrX64RunMode mode)
{
    /* The ATAPI drive remains present even when no medium is attached. */
    const unsigned char ready[12] = {0};
    setup_optical_command(runtime, mode, ready, 0);
    issue_guest_command_status(runtime, 1, mode, (2u << 4) | EXO_ATA_ABRT);
    assert(!exo_ahci_le32(guest + OPTICAL_CLB + 4));
    const unsigned char sense[12] = {3, 0, 0, 0, 18};
    setup_optical_command(runtime, mode, sense, 18);
    issue_guest_command(runtime, 1, mode);
    assert(exo_ahci_le32(guest + OPTICAL_CLB + 4) == 18);
    assert(guest[OPTICAL_DATA + 2] == 2 && guest[OPTICAL_DATA + 12] == 0x3a &&
           guest[OPTICAL_DATA + 13] == 0);
}

static void guest_rejection_guards(struct bridge_runtime *runtime,
                                   SkrX64RunMode mode)
{
    struct program program = {0};
    SkrX64RunResult result;
    uint32_t selected = runtime->device.cfg.address;

    mov_dx(&program, 0x80);
    in_eax(&program);
    halt(&program);
    assert(run_program(runtime, &program, mode, &result) ==
           SKR_X64_RUN_PORT_IO_FAULT);
    assert(result.port_io_status == SKR_MACHINE_UNMAPPED &&
           runtime->device.cfg.address == selected);

    program = (struct program){0};
    mov_dx(&program, 0xcf8);
    mov_eax(&program, 0x80002824);
    emit8(&program, 0xee); /* out dx,al: owned port, malformed width */
    halt(&program);
    assert(run_program(runtime, &program, mode, &result) ==
           SKR_X64_RUN_PORT_IO_FAULT);
    assert(result.port_io_status == SKR_MACHINE_DEVICE_FAULT &&
           runtime->device.cfg.address == selected);

    program = (struct program){0};
    pci_write32(&program, 0x80002824, 0x200000);
    halt(&program);
    assert(run_program(runtime, &program, mode, &result) ==
           SKR_X64_RUN_PORT_IO_FAULT);
    assert(result.port_io_status == SKR_MACHINE_DEVICE_FAULT &&
           runtime->device.pci.bar5 == AHCI_BAR &&
           !runtime->device.pci.probing);

    program = (struct program){0};
    mov_rbx(&program, AHCI_BAR);
    mov_eax(&program, 0xa5);
    emit8(&program, 0x88); /* mov byte [rbx+0x110],al */
    emit8(&program, 0x83);
    emit32(&program, 0x110);
    halt(&program);
    uint32_t pis = runtime->device.hba.disk.pis;
    assert(run_program(runtime, &program, mode, &result) ==
           SKR_X64_RUN_MEMORY_FAULT);
    assert(result.memory_status == SKR_MACHINE_DEVICE_FAULT &&
           runtime->device.hba.disk.pis == pis);
}

static void attached_media_session(
    const char *disk_path, const char *iso_path, SkrX64RunMode mode,
    const unsigned char expected[INSTALL_SECTORS * 512])
{
    FILE *disk_file = fopen(disk_path, "r+b");
    FILE *iso_file = fopen(iso_path, "rb");
    assert(disk_file && iso_file);
    struct file_media disk_media, iso_media;
    struct exo_block disk, iso;
    assert(!attach_file(&disk_media, &disk, disk_file, 512, 1));
    assert(!attach_file(&iso_media, &iso, iso_file, 2048, 0));
    struct stat raw_stat, iso_stat;
    assert(!fstat(fileno(disk_file), &raw_stat));
    assert(!fstat(fileno(iso_file), &iso_stat));
    assert(raw_stat.st_dev != iso_stat.st_dev || raw_stat.st_ino != iso_stat.st_ino);
    assert(disk_media.bytes >= INSTALL_LBA * 512 + TRANSFER_BYTES);
    struct exo_media_bus bus = {0};
    assert(!exo_media_attach(&bus, EXO_MEDIA_SYSTEM, &disk));
    assert(!exo_media_attach(&bus, EXO_MEDIA_OPTICAL, &iso));

    memset(guest, 0, sizeof guest);
    memset(bounce, 0, sizeof bounce);
    struct bridge_runtime runtime;
    runtime_init(&runtime, &bus);
    guest_configure(&runtime, mode);
    guest_rejection_guards(&runtime, mode);

    setup_disk_command(&runtime, mode, 0xec, 0, 1, DISK_DATA);
    issue_guest_command(&runtime, 0, mode);
    assert(exo_ahci_le32(guest + DISK_CLB + 4) == 512);
    assert(guest[DISK_DATA + 510] == 0xa5);

    unsigned char inquiry[12] = {0x12, 0, 0, 0, 36, 0};
    memset(guest + OPTICAL_DATA, 0, 2048);
    setup_optical_command(&runtime, mode, inquiry, 36);
    issue_guest_command(&runtime, 1, mode);
    assert(exo_ahci_le32(guest + OPTICAL_CLB + 4) == 36);
    assert(guest[OPTICAL_DATA] == 5 &&
           !memcmp(guest + OPTICAL_DATA + 8, "EXOBOOT ", 8));

    unsigned char capacity[12] = {0x25};
    memset(guest + OPTICAL_DATA, 0, 2048);
    setup_optical_command(&runtime, mode, capacity, 8);
    issue_guest_command(&runtime, 1, mode);
    assert(exo_ahci_le32(guest + OPTICAL_CLB + 4) == 8);
    assert(get_be32(guest + OPTICAL_DATA) == iso.sectors - 1 &&
           get_be32(guest + OPTICAL_DATA + 4) == 2048);

    unsigned char read10[12] = {0x28};
    read10[5] = ISO_LBA;
    read10[8] = 1;
    memset(guest + OPTICAL_DATA, 0, 2048);
    setup_optical_command(&runtime, mode, read10, 2048);
    issue_guest_command(&runtime, 1, mode);
    assert(exo_ahci_le32(guest + OPTICAL_CLB + 4) == 2048);
    assert(!memcmp(guest + OPTICAL_DATA + 1, "CD001", 5));
    assert(iso_media.reads == 1 && !iso_media.writes && !iso_media.flushes);

    memcpy(guest + DISK_DATA, expected, INSTALL_SECTORS * 512);
    setup_disk_command(&runtime, mode, 0x35, INSTALL_LBA, INSTALL_SECTORS,
                       DISK_DATA);
    issue_guest_command(&runtime, 0, mode);
    assert(exo_ahci_le32(guest + DISK_CLB + 4) ==
           INSTALL_SECTORS * 512 && disk_media.writes == 1);

    /* Reuse the guest buffer populated by ATAPI DMA, without host copying. */
    setup_disk_command(&runtime, mode, 0x35, INSTALL_LBA + INSTALL_SECTORS,
                       ISO_BYTES / 512, OPTICAL_DATA);
    issue_guest_command(&runtime, 0, mode);
    assert(exo_ahci_le32(guest + DISK_CLB + 4) == ISO_BYTES &&
           disk_media.writes == 2);
    setup_disk_command(&runtime, mode, 0xea, 0, 0, 0);
    issue_guest_command(&runtime, 0, mode);
    assert(!exo_ahci_le32(guest + DISK_CLB + 4) && disk_media.flushes == 1);

    memset(guest + DISK_DATA, 0, TRANSFER_BYTES);
    setup_disk_command(&runtime, mode, 0x25, INSTALL_LBA, TRANSFER_BYTES / 512,
                       DISK_DATA);
    issue_guest_command(&runtime, 0, mode);
    assert(!memcmp(guest + DISK_DATA, expected, INSTALL_SECTORS * 512));
    assert(!memcmp(guest + DISK_DATA + INSTALL_SECTORS * 512,
                   guest + OPTICAL_DATA, ISO_BYTES));

    exo_dual_device_stop(&runtime.device);
    assert(!runtime.device.active && !runtime.irq.level);
    runtime.machine = (SkrMachine){0}; /* no CPU call may survive stop */
    assert(!exo_media_detach(&bus, EXO_MEDIA_OPTICAL));
    assert(!exo_media_detach(&bus, EXO_MEDIA_SYSTEM));
    assert(disk_media.flushes == 2);
    assert(!fclose(iso_file));
    assert(!fclose(disk_file));
}

static void reopen_disk_without_iso(
    const char *disk_path, SkrX64RunMode mode,
    const unsigned char expected[INSTALL_SECTORS * 512])
{
    FILE *disk_file = fopen(disk_path, "r+b");
    assert(disk_file);
    struct file_media disk_media;
    struct exo_block disk;
    assert(!attach_file(&disk_media, &disk, disk_file, 512, 1));
    struct exo_media_bus bus = {0};
    assert(!exo_media_attach(&bus, EXO_MEDIA_SYSTEM, &disk));
    struct exo_media_geometry geometry;
    assert(exo_media_geometry(&bus, EXO_MEDIA_OPTICAL, &geometry) ==
           EXO_BLK_UNSUPPORTED);

    memset(guest, 0, sizeof guest);
    memset(bounce, 0, sizeof bounce);
    struct bridge_runtime runtime;
    runtime_init(&runtime, &bus);
    guest_configure(&runtime, mode);
    guest_check_empty_drive(&runtime, mode);
    setup_disk_command(&runtime, mode, 0x25, INSTALL_LBA, TRANSFER_BYTES / 512,
                       DISK_DATA);
    issue_guest_command(&runtime, 0, mode);
    assert(exo_ahci_le32(guest + DISK_CLB + 4) == TRANSFER_BYTES);
    assert(disk_media.reads == 1 && !disk_media.writes);
    assert(!memcmp(guest + DISK_DATA, expected, INSTALL_SECTORS * 512));
    assert(!memcmp(guest + DISK_DATA + INSTALL_SECTORS * 512 + 1, "CD001", 5));

    exo_dual_device_stop(&runtime.device);
    runtime.machine = (SkrMachine){0};
    assert(!exo_media_detach(&bus, EXO_MEDIA_SYSTEM));
    assert(disk_media.flushes == 1);
    assert(!fclose(disk_file));
}

static void failed_flush_retains_ownership(
    const char *disk_path,
    const unsigned char expected[INSTALL_SECTORS * 512])
{
    FILE *disk_file = fopen(disk_path, "r+b");
    assert(disk_file);
    struct file_media disk_media;
    struct exo_block disk;
    assert(!attach_file(&disk_media, &disk, disk_file, 512, 1));
    struct exo_media_bus bus = {0};
    assert(!exo_media_attach(&bus, EXO_MEDIA_SYSTEM, &disk));
    disk_media.fail_flush = 1;
    assert(exo_media_detach(&bus, EXO_MEDIA_SYSTEM) == EXO_BLK_IO);
    assert(bus.slots[EXO_MEDIA_SYSTEM] == &disk && disk_media.flushes == 1);
    unsigned char sector[512];
    assert(!exo_media_io(&bus, EXO_MEDIA_SYSTEM, EXO_MEDIA_READ,
        INSTALL_LBA, 1, sector, sizeof sector));
    assert(!memcmp(sector, expected, sizeof sector));
    disk_media.fail_flush = 0;
    assert(!exo_media_detach(&bus, EXO_MEDIA_SYSTEM));
    assert(!fclose(disk_file));
}

static void overlapping_aperture_is_rejected(void)
{
    struct exo_media_bus bus = {0};
    struct exo_ahci_dual_device device;
    struct irq_trace irq = {0};
    assert(exo_dual_device_init(&device, &guest_memory, &bus, bounce,
        sizeof bounce, 0x1b36, 0x000d, 0, 5, 0, 0x1000,
        irq_set, &irq) == -1);
    assert(!irq.calls);
}

static void dma_mapping_guards(void)
{
    struct exo_media_bus bus = {0};
    struct exo_ahci_dual_device device;
    struct irq_trace irq = {0};
    assert(!exo_dual_device_init(&device, &guest_memory, &bus, bounce,
        sizeof bounce, 0x1b36, 0x000d, 0, 5, 0, AHCI_BAR, irq_set, &irq));
    SkrMachine machine = {0};
    assert(exo_skr_ahci_map(&machine, &device) == SKR_MACHINE_UNMAPPED);
    assert(!machine.region_count);

    assert(skr_machine_map_ram(&machine, 0, guest, sizeof guest,
        SKR_MACHINE_READ) == SKR_MACHINE_OK);
    assert(exo_skr_ahci_map(&machine, &device) == SKR_MACHINE_PERMISSION);
    assert(machine.region_count == 1);

    static unsigned char different[GUEST_BYTES];
    machine = (SkrMachine){0};
    assert(skr_machine_map_ram(&machine, 0, different, sizeof different,
        SKR_MACHINE_READ | SKR_MACHINE_WRITE) == SKR_MACHINE_OK);
    assert(exo_skr_ahci_map(&machine, &device) == SKR_MACHINE_INVALID_ARGUMENT);
    assert(machine.region_count == 1);

    machine = (SkrMachine){0};
    assert(skr_machine_map_ram(&machine, 0, guest, sizeof guest,
        SKR_MACHINE_READ | SKR_MACHINE_WRITE) == SKR_MACHINE_OK);
    assert(skr_machine_map_ram(&machine, AHCI_BAR, different, sizeof different,
        SKR_MACHINE_READ) == SKR_MACHINE_OK);
    assert(exo_skr_ahci_map(&machine, &device) == SKR_MACHINE_OVERLAP);
    assert(machine.region_count == 2);
    exo_dual_device_stop(&device);
    assert(exo_skr_ahci_map(&machine, &device) == SKR_MACHINE_INVALID_ARGUMENT);
    assert(machine.region_count == 2);
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4)
        return 2;
    SkrX64RunMode mode = argc == 4 ? SKR_X64_RUN_NATIVE :
                                     SKR_X64_RUN_REFERENCE;
    if (argc == 4 && strcmp(argv[3], "native"))
        return 2;
    overlapping_aperture_is_rejected();
    dma_mapping_guards();
    unsigned char expected[INSTALL_SECTORS * 512];
    for (unsigned i = 0; i < sizeof expected; ++i)
        expected[i] = (unsigned char)(i * 37u + i / 512u + 11u);
    if (!strcmp(argv[1], "--readback")) {
        /* Only guest DMA output crosses the process boundary. No ISO input. */
        reopen_disk_without_iso(argv[2], mode, expected);
        return fwrite(guest + DISK_DATA, 1, TRANSFER_BYTES, stdout) ==
               TRANSFER_BYTES && !fflush(stdout) ? 0 : 1;
    }
    attached_media_session(argv[1], argv[2], mode, expected);
    reopen_disk_without_iso(argv[1], mode, expected);
    failed_flush_retains_ownership(argv[1], expected);
    printf("Guest AMD64 PCI/AHCI disk+ATAPI polling bridge: PASS mode=%s\n",
        mode == SKR_X64_RUN_NATIVE ? "native" : "reference");
    return 0;
}
