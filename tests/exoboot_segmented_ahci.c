/* SPDX-License-Identifier: GPL-2.0-only */
/* Reuse the installer test's file adapter, guest RAM, PCI and AHCI setup.
 * No external file names, firmware, physical media or guest OS are used. */
#define _POSIX_C_SOURCE 200809L
#ifdef NDEBUG
#error This regression requires assertions
#endif
#define main installer_media_test_main
#include "exoboot_installer_media_lifecycle.c"
#undef main
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "../exoboot/storage/segmented.h"

enum { PARTS = 8, SECTOR = 512, READ_DMA_EXT = 0x25, WRITE_DMA_EXT = 0x35 };
#define PART_BYTES (UINT64_C(2) << 30)
#define PART_SECTORS (PART_BYTES / SECTOR)
#define DISK_SECTORS (PARTS * PART_SECTORS)

static FILE *open_part(const char *dir, unsigned index, int create)
{
    char path[96];
    int len = snprintf(path, sizeof path, "%s/part%02u.raw", dir, index);
    assert(len > 0 && (size_t)len < sizeof path);
    int flags = create ? O_RDWR | O_CREAT | O_EXCL : O_RDONLY;
    int fd = open(path, flags | O_NOFOLLOW, 0600);
    assert(fd >= 0);
    if (create) assert(!ftruncate(fd, (off_t)PART_BYTES));
    struct stat st;
    assert(!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == (off_t)PART_BYTES);
    assert((uint64_t)st.st_blocks * 512 < PART_BYTES);
    if (!create) assert(!unlink(path));
    FILE *file = fdopen(fd, create ? "r+b" : "rb");
    assert(file);
    return file;
}

static void expect_error(struct exo_ahci_dual_device *dev, unsigned command,
                         uint64_t lba, unsigned sectors, unsigned error)
{
    setup_disk_command(command, lba, sectors, DISK_DATA);
    mmio_write(dev, 0x138, 1);
    assert((mmio_read(dev, 0x110) & (EXO_PX_TFES | EXO_PX_HBFS)) == EXO_PX_TFES);
    assert(mmio_read(dev, 0x120) == (0x51u | (error << 8)));
    assert(!exo_ahci_le32(guest + DISK_CLB + 4));
    mmio_write(dev, 0x110, UINT32_MAX);
}

static void session(const char *dir, int writable)
{
    struct file_media files[PARTS];
    struct exo_block parts[PARTS], disk;
    struct exo_segments segments;
    for (unsigned i = 0; i < PARTS; ++i)
        assert(!attach_file(&files[i], &parts[i], open_part(dir, i, writable), SECTOR, writable));
    if (!writable)
        assert(exo_segments_attach(&segments, &disk, parts, PARTS, 1) == EXO_BLK_READONLY);
    assert(!exo_segments_attach(&segments, &disk, parts, PARTS, writable));
    assert(disk.sectors == DISK_SECTORS && disk.sector_size == SECTOR && disk.readonly == !writable);

    struct exo_media_bus bus = {0};
    struct exo_ahci_dual_device dev;
    struct irq_trace irq = {0};
    assert(!exo_media_attach(&bus, EXO_MEDIA_SYSTEM, &disk));
    memset(guest, 0, sizeof guest);
    memset(bounce, 0, sizeof bounce);
    init_device(&dev, &bus, &irq);
    setup_disk_command(EXO_ATA_ID, 0, 1, DISK_DATA);
    issue_disk(&dev, &irq, SECTOR);
    assert(exo_ahci_le64(guest + DISK_DATA + 200) == DISK_SECTORS);

    /* Every seam is crossed by one DMA command. Equal low 32-bit byte
     * offsets at LBA 127 and 4 GiB + 127 sectors must remain distinct. */
    const uint64_t extra[] = {0, 127, 2 * PART_SECTORS + 127, DISK_SECTORS - 2};
    unsigned char pattern[2 * SECTOR];
    for (unsigned i = 1; i < PARTS + sizeof extra / sizeof extra[0]; ++i) {
        const uint64_t lba = i < PARTS ? i * PART_SECTORS - 1 : extra[i - PARTS];
        for (size_t j = 0; j < sizeof pattern; ++j)
            pattern[j] = (unsigned char)(i * 31 + j * 17 + j / SECTOR);
        put64(pattern, lba);
        put64(pattern + SECTOR, lba + 1);
        if (writable) {
            memcpy(guest + DISK_DATA, pattern, sizeof pattern);
            setup_disk_command(WRITE_DMA_EXT, lba, 2, DISK_DATA);
            issue_disk(&dev, &irq, sizeof pattern);
        } else {
            /* Inspect each file directly to catch matching read/write alias bugs. */
            for (unsigned j = 0; j < 2; ++j) {
                unsigned char raw[SECTOR];
                int fd = fileno(files[(lba + j) / PART_SECTORS].file);
                off_t off = (off_t)(((lba + j) % PART_SECTORS) * SECTOR);
                assert(pread(fd, raw, sizeof raw, off) == (ssize_t)sizeof raw);
                assert(!memcmp(raw, pattern + j * SECTOR, SECTOR));
            }
        }
        memset(guest + DISK_DATA, 0, sizeof pattern);
        setup_disk_command(READ_DMA_EXT, lba, 2, DISK_DATA);
        issue_disk(&dev, &irq, sizeof pattern);
        assert(!memcmp(guest + DISK_DATA, pattern, sizeof pattern));
    }

    memset(guest + DISK_DATA, 0xcc, sizeof pattern);
    expect_error(&dev, READ_DMA_EXT, DISK_SECTORS, 1, EXO_ATA_IDNF);
    expect_error(&dev, READ_DMA_EXT, EXO_ATA_MAX_SECTORS - 1, 2, EXO_ATA_IDNF);
    assert(exo_block_read(&disk, UINT64_MAX, 1, pattern, sizeof pattern) == EXO_BLK_RANGE);
    if (writable) {
        expect_error(&dev, WRITE_DMA_EXT, DISK_SECTORS - 1, 2, EXO_ATA_IDNF);
        files[2].fail_flush = 1;
        expect_error(&dev, EXO_ATA_FLUSH_EXT, 0, 0, EXO_ATA_UNC);
        files[2].fail_flush = 0;
        setup_disk_command(EXO_ATA_FLUSH_EXT, 0, 0, 0);
        issue_disk(&dev, &irq, 0);
        for (unsigned i = 0; i < PARTS; ++i) assert(files[i].flushes == 2);
    } else {
        expect_error(&dev, WRITE_DMA_EXT, PART_SECTORS - 1, 2, EXO_ATA_ABRT);
        assert(exo_block_write(&disk, 0, 1, pattern, sizeof pattern) == EXO_BLK_READONLY);
    }
    exo_dual_device_stop(&dev);
    assert(!exo_media_detach(&bus, EXO_MEDIA_SYSTEM));
    for (unsigned i = 0; i < PARTS; ++i) {
        assert(files[i].flushes == (writable ? 3u : 0u));
        assert(!fclose(files[i].file));
    }
}

int main(void)
{
    char dir[] = "/tmp/exoboot-segments.XXXXXX";
    assert(mkdtemp(dir));
    session(dir, 1);
    session(dir, 0);
    assert(!rmdir(dir));
    puts("AHCI segmented RAW 16 GiB, 8 x 2 GiB, 512 B sectors, all 7 seams, FLUSH/reopen, range and RO PASS");
    return 0;
}
