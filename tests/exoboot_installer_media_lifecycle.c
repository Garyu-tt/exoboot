/* SPDX-License-Identifier: GPL-2.0-only */
#define _FILE_OFFSET_BITS 64

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

#include "../exoboot/core/ahci_dual_device.h"

/* Backing-file lifecycle regression only; this does not execute a guest. */

enum {
    GUEST_BYTES = 65536,
    BOUNCE_BYTES = 4096,
    AHCI_BAR = 0x100000,
    DISK_CLB = 0x1000,
    OPTICAL_CLB = 0x1800,
    DISK_FB = 0x2000,
    OPTICAL_FB = 0x2400,
    DISK_TABLE = 0x3000,
    OPTICAL_TABLE = 0x3200,
    DISK_DATA = 0x4000,
    OPTICAL_DATA = 0x5000,
    INSTALL_LBA = 64,
    INSTALL_SECTORS = 4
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

static unsigned char guest[GUEST_BYTES];
static unsigned char bounce[BOUNCE_BYTES];
static struct exo_gmem_region guest_region = {
    .base = 0, .size = sizeof guest, .ram = guest,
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
    if (!media || !block || !file ||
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

static void pci_write(struct exo_ahci_dual_device *device, unsigned port,
                      unsigned width, uint32_t value)
{
    assert(!exo_dual_device_io(device, port, width, 1, &value));
}

static void mmio_write(struct exo_ahci_dual_device *device, unsigned offset,
                       uint32_t value)
{
    unsigned char bytes[4];
    exo_ahci_put32(bytes, value);
    assert(exo_dual_device_write(device, offset, bytes, sizeof bytes));
}

static uint32_t mmio_read(struct exo_ahci_dual_device *device, unsigned offset)
{
    unsigned char bytes[4];
    assert(exo_dual_device_read(device, offset, bytes, sizeof bytes));
    return exo_ahci_le32(bytes);
}

static void configure_device(struct exo_ahci_dual_device *device)
{
    pci_write(device, 0xcf8, 4, 0x80002804);
    pci_write(device, 0xcfc, 2, 6);
    mmio_write(device, 0x100, DISK_CLB);
    mmio_write(device, 0x108, DISK_FB);
    mmio_write(device, 0x118, EXO_PX_ST | EXO_PX_FRE);
    mmio_write(device, 0x114, EXO_PX_EVENTS);
    mmio_write(device, 0x180, OPTICAL_CLB);
    mmio_write(device, 0x188, OPTICAL_FB);
    mmio_write(device, 0x198, EXO_PX_ST | EXO_PX_FRE);
    mmio_write(device, 0x194, EXO_PX_EVENTS);
    mmio_write(device, 4, EXO_HBA_IE);
}

static void setup_disk_command(unsigned command, uint64_t lba,
                               unsigned sectors, uint64_t data)
{
    unsigned char *header = guest + DISK_CLB;
    unsigned char *table = guest + DISK_TABLE;
    memset(header, 0, 32);
    memset(table, 0, 256);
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
}

static void issue_disk(struct exo_ahci_dual_device *device,
                       struct irq_trace *trace, unsigned expected_bytes)
{
    unsigned rises = trace->rises;
    mmio_write(device, 0x138, 1);
    assert(trace->level && trace->rises == rises + 1);
    assert(!(mmio_read(device, 0x110) & (EXO_PX_HBFS | EXO_PX_TFES)));
    assert(exo_ahci_le32(guest + DISK_CLB + 4) == expected_bytes);
    mmio_write(device, 0x110, UINT32_MAX);
    assert(!trace->level);
}

static void setup_optical_read(uint32_t lba)
{
    unsigned char *header = guest + OPTICAL_CLB;
    unsigned char *table = guest + OPTICAL_TABLE;
    memset(header, 0, 32);
    memset(table, 0, 256);
    exo_ahci_put32(header, 0x25u | (1u << 16));
    put64(header + 8, OPTICAL_TABLE);
    table[0] = 0x27;
    table[1] = 0x80;
    table[2] = 0xa0;
    table[3] = 1;
    table[64] = 0x28;
    table[66] = (unsigned char)(lba >> 24);
    table[67] = (unsigned char)(lba >> 16);
    table[68] = (unsigned char)(lba >> 8);
    table[69] = (unsigned char)lba;
    table[72] = 1;
    put64(table + 128, OPTICAL_DATA);
    exo_ahci_put32(table + 140, UINT32_C(0x80000000) | 2047u);
}

static void init_device(struct exo_ahci_dual_device *device,
                        struct exo_media_bus *bus, struct irq_trace *trace)
{
    assert(!exo_dual_device_init(device, &guest_memory, bus, bounce, sizeof bounce,
        0x1b36, 0x000d, 0, 5, 0, AHCI_BAR, irq_set, trace));
    configure_device(device);
}

static void attached_media_session(
    const char *disk_path, const char *iso_path,
    unsigned char expected[INSTALL_SECTORS * 512])
{
    FILE *disk_file = fopen(disk_path, "r+b");
    FILE *iso_file = fopen(iso_path, "rb");
    assert(disk_file && iso_file);
    struct file_media disk_media, iso_media;
    struct exo_block disk, iso;
    assert(!attach_file(&disk_media, &disk, disk_file, 512, 1));
    assert(!attach_file(&iso_media, &iso, iso_file, 2048, 0));
    struct exo_media_bus bus = {0};
    assert(!exo_media_attach(&bus, EXO_MEDIA_SYSTEM, &disk));
    assert(!exo_media_attach(&bus, EXO_MEDIA_OPTICAL, &iso));

    memset(guest, 0, sizeof guest);
    memset(bounce, 0, sizeof bounce);
    struct irq_trace trace = {0};
    struct exo_ahci_dual_device device;
    init_device(&device, &bus, &trace);
    assert(trace.calls == 1 && !trace.level);

    for (unsigned i = 0; i < INSTALL_SECTORS * 512; ++i)
        expected[i] = (unsigned char)(i * 37u + i / 512u + 11u);
    memcpy(guest + DISK_DATA, expected, INSTALL_SECTORS * 512);
    setup_disk_command(0x35, INSTALL_LBA, INSTALL_SECTORS, DISK_DATA);
    issue_disk(&device, &trace, INSTALL_SECTORS * 512);
    assert(disk_media.writes == 1);

    setup_disk_command(0xea, 0, 0, 0);
    issue_disk(&device, &trace, 0);
    assert(disk_media.flushes == 1);

    memset(guest + DISK_DATA, 0, INSTALL_SECTORS * 512);
    setup_disk_command(0x25, INSTALL_LBA, INSTALL_SECTORS, DISK_DATA);
    issue_disk(&device, &trace, INSTALL_SECTORS * 512);
    assert(!memcmp(guest + DISK_DATA, expected, INSTALL_SECTORS * 512));

    setup_optical_read(16);
    mmio_write(&device, 0x1b8, 1);
    assert(trace.level);
    assert(!(mmio_read(&device, 0x190) & (EXO_PX_HBFS | EXO_PX_TFES)));
    assert(exo_ahci_le32(guest + OPTICAL_CLB + 4) == 2048);
    assert(!memcmp(guest + OPTICAL_DATA + 1, "CD001", 5));
    assert(iso_media.reads == 1);

    unsigned falls = trace.falls;
    exo_dual_device_stop(&device);
    assert(!device.active && !trace.level && trace.falls == falls + 1);
    assert(!exo_media_detach(&bus, EXO_MEDIA_OPTICAL));
    assert(!exo_media_detach(&bus, EXO_MEDIA_SYSTEM));
    assert(!bus.slots[EXO_MEDIA_OPTICAL] && !bus.slots[EXO_MEDIA_SYSTEM]);
    assert(disk_media.flushes == 2);
    assert(!fclose(iso_file));
    assert(!fclose(disk_file));
}

static void reopen_disk_without_iso(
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
    struct exo_media_geometry geometry;
    assert(exo_media_geometry(&bus, EXO_MEDIA_OPTICAL, &geometry) ==
           EXO_BLK_UNSUPPORTED);

    memset(guest, 0, sizeof guest);
    memset(bounce, 0, sizeof bounce);
    struct irq_trace trace = {0};
    struct exo_ahci_dual_device device;
    init_device(&device, &bus, &trace);
    setup_disk_command(0x25, INSTALL_LBA, INSTALL_SECTORS, DISK_DATA);
    issue_disk(&device, &trace, INSTALL_SECTORS * 512);
    assert(!memcmp(guest + DISK_DATA, expected, INSTALL_SECTORS * 512));

    exo_dual_device_stop(&device);
    assert(!trace.level);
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
    assert(!bus.slots[EXO_MEDIA_SYSTEM] && disk_media.flushes == 2);
    assert(!fclose(disk_file));
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    unsigned char expected[INSTALL_SECTORS * 512];
    attached_media_session(argv[1], argv[2], expected);
    reopen_disk_without_iso(argv[1], expected);
    failed_flush_retains_ownership(argv[1], expected);
    puts("Writable installer media lifecycle and reopen-without-ISO persistence: PASS");
    return 0;
}
