/* SPDX-License-Identifier: GPL-2.0-only */
#define _POSIX_C_SOURCE 200809L
#define _FILE_OFFSET_BITS 64
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../exoboot/remote/usb_command.h"
#include "../exoboot/remote/linux_direct16_storage.h"
#include "../exoboot/storage/segmented.h"

/* Pipe framing is private to the host test. The storage service owns the
 * request and response format, including sequencing, CRCs and block limits. */
enum { FRAME = 64, BOUNCE = 65536, PARTS = 8, SECTOR = 512, COPY = 2048 };
#define PART_BYTES (UINT64_C(2) << 30)
#define TARGET_LBA (2 * PART_BYTES / SECTOR - 1)
struct optical_image {
    FILE *file;
    size_t reads, bytes;
};
struct fixture {
    int fd;
    const struct exo_block *segmented;
    int have_descriptor;
    uint8_t expected[4096]; /* Independent check of all written and untouched bytes. */
    size_t read_bytes, raw_writes, flushes, reopened_reads, replies;
};

static int iso_read(void *ctx, uint64_t off, void *dst, size_t bytes)
{
    struct optical_image *f = ctx;
    if (off > INT64_MAX || fseeko(f->file, (off_t)off, SEEK_SET) ||
        fread(dst, 1, bytes, f->file) != bytes)
        return -1;
    ++f->reads;
    f->bytes = bytes;
    return 0;
}

static int raw_read(void *ctx, uint64_t off, void *dst, size_t bytes)
{
    struct fixture *f = ctx;
    if (f->segmented) {
        if (!f->flushes || off != TARGET_LBA * SECTOR || bytes != COPY ||
            exo_block_read(f->segmented, off / SECTOR, bytes / SECTOR, dst, bytes) ||
            memcmp(dst, f->expected + SECTOR, COPY)) return -1;
    } else if (off > sizeof f->expected || bytes > sizeof f->expected - off ||
        pread(f->fd, dst, bytes, (off_t)off) != (ssize_t)bytes)
        return -1;
    if (f->flushes) ++f->reopened_reads;
    f->read_bytes = bytes;
    return 0;
}

static int raw_write(void *ctx, uint64_t off, const void *src, size_t bytes)
{
    struct fixture *f = ctx;
    if (f->flushes) return -1;
    if (f->segmented) {
        /* Bound the sparse test to the one requested cross-part transfer. */
        if (!f->have_descriptor || f->raw_writes || off != TARGET_LBA * SECTOR ||
            bytes != COPY || memcmp(src, f->expected + SECTOR, COPY) ||
            exo_block_write(f->segmented, off / SECTOR, bytes / SECTOR, src, bytes))
            return -1;
    } else {
        if (off > sizeof f->expected || bytes > sizeof f->expected - off ||
            pwrite(f->fd, src, bytes, (off_t)off) != (ssize_t)bytes)
            return -1;
        memcpy(f->expected + off, src, bytes);
    }
    ++f->raw_writes;
    return 0;
}

static int raw_flush(void *ctx)
{
    struct fixture *f = ctx;
    if (f->segmented ? exo_block_flush(f->segmented) : fsync(f->fd)) return -1;
    ++f->flushes;
    return 0;
}

/* First session ends at the writable medium's FLUSH. The second starts
 * with a fresh service and the reopened file, without write ops. */
static int session(struct fixture *f, uint64_t generation, const struct exo_block *iso)
{
    static const struct exo_block_ops writable = {raw_read, raw_write, raw_flush};
    static const struct exo_block_ops readonly = {raw_read, NULL, NULL};
    const struct exo_block raw = {
        iso ? &writable : &readonly, f,
        f->segmented ? f->segmented->sectors : sizeof f->expected / SECTOR, SECTOR, !iso
    };
    static uint8_t scratch[BOUNCE], bounce[2][BOUNCE];
    struct exo_ld16_storage s = {0};
    memset(scratch, 0, sizeof scratch);
    memset(bounce, 0, sizeof bounce);
    if (!exo_ld16_storage_init(&s, generation, &raw, iso, scratch, bounce[0], bounce[1]))
        return 0;
    for (;;) {
        uint8_t request[FRAME], response[FRAME];
        size_t got = fread(request, 1, sizeof request, stdin);
        if (!got && feof(stdin) && !ferror(stdin)) return !iso;
        if (got != sizeof request) return 0;
        uint32_t index = exo_cmd_get(request + 7 * 4);
        uint8_t *data = index < 2 ? bounce[index] : scratch;
        if (fread(data, 1, BOUNCE, stdin) != BOUNCE || index > 1) return 0;
        f->read_bytes = 0;
        if (!exo_ld16_storage_serve(&s, request, sizeof request, response, sizeof response))
            return 0;
        const uint32_t op = exo_cmd_get(request + 5 * 4);
        const uint32_t status = exo_cmd_get(response + 13 * 4);
        /* Only bytes actually transferred by a successful READ can leave. */
        if (op != EXO_LD16_STORAGE_READ || status) f->read_bytes = 0;
        else if (iso && exo_cmd_get(request + 6 * 4) == 1) {
            f->read_bytes = ((struct optical_image *)iso->context)->bytes;
            if (f->segmented) {
                if (f->read_bytes != COPY || memcmp(data + 1, "CD001", 5)) return 0;
                memcpy(f->expected + SECTOR, data, COPY);
                f->have_descriptor = 1;
            }
        }
        if (f->read_bytes > BOUNCE) return 0;
        memset(data + f->read_bytes, 0, BOUNCE - f->read_bytes);
        if (fwrite(response, 1, sizeof response, stdout) != sizeof response ||
            fwrite(data, 1, BOUNCE, stdout) != BOUNCE || fflush(stdout))
            return 0;
        ++f->replies;
        if (op == EXO_LD16_STORAGE_FLUSH && !status) return iso && f->flushes == 1;
        if (iso && f->flushes) return 0;
    }
}

static int same_file(const struct stat *original, const struct stat *current)
{
    return S_ISREG(current->st_mode) && current->st_dev == original->st_dev &&
           current->st_ino == original->st_ino;
}

static int verify_file(const struct fixture *f, const struct stat *original)
{
    struct stat st;
    uint8_t actual[sizeof f->expected];
    return !fstat(f->fd, &st) && same_file(original, &st) &&
           st.st_size == (off_t)sizeof actual &&
           pread(f->fd, actual, sizeof actual, 0) == (ssize_t)sizeof actual &&
           !memcmp(actual, f->expected, sizeof actual);
}

struct part {
    int fd, owned;
    unsigned syncs;
    char path[96];
    struct stat original;
};

static int part_read(void *ctx, uint64_t off, void *dst, size_t bytes)
{
    struct part *p = ctx;
    return pread(p->fd, dst, bytes, (off_t)off) != (ssize_t)bytes;
}

static int part_write(void *ctx, uint64_t off, const void *src, size_t bytes)
{
    struct part *p = ctx;
    return pwrite(p->fd, src, bytes, (off_t)off) != (ssize_t)bytes;
}

static int part_flush(void *ctx)
{
    struct part *p = ctx;
    if (fsync(p->fd)) return -1;
    ++p->syncs;
    return 0;
}

/* Same sparse geometry as exoboot_segmented_ahci.c. Keep identities across
 * sessions and clean up on pipe failures as well as on a successful run. */
static int open_part(struct part *p, const char *dir, unsigned index, int create)
{
    int n = snprintf(p->path, sizeof p->path, "%s/part%02u.raw", dir, index);
    if (n <= 0 || (size_t)n >= sizeof p->path) return 0;
    int flags = create ? O_RDWR | O_CREAT | O_EXCL : O_RDONLY;
    p->fd = open(p->path, flags | O_NOFOLLOW | O_NONBLOCK, 0600);
    if (p->fd < 0) return 0;
    if (create) {
        if (fstat(p->fd, &p->original)) return 0;
        p->owned = 1;
        if (ftruncate(p->fd, (off_t)PART_BYTES)) return 0;
    }
    struct stat st;
    return !fstat(p->fd, &st) && same_file(&p->original, &st) &&
           st.st_size == (off_t)PART_BYTES && st.st_blocks <= 128;
}

/* Inspect physical files independently of exo_segments_io. The window
 * starts one guard sector before the transfer, 1024 bytes before 4 GiB. */
static int seam_window(struct part *p, const struct fixture *f, int create)
{
    uint8_t actual[sizeof f->expected];
    const size_t left = 2 * SECTOR, right = sizeof actual - left;
    if (create)
        return !part_write(p + 1, PART_BYTES - left, f->expected, left) &&
               !part_write(p + 2, 0, f->expected + left, right);
    return !part_read(p + 1, PART_BYTES - left, actual, left) &&
           !part_read(p + 2, 0, actual + left, right) &&
           !memcmp(actual, f->expected, sizeof actual);
}

static int segmented_sessions(struct fixture *f, uint64_t generation,
                              const struct exo_block *iso)
{
    static const struct exo_block_ops rw = {part_read, part_write, part_flush};
    static const struct exo_block_ops ro = {part_read, NULL, NULL};
    char dir[] = "/tmp/exoboot-ld16-parts.XXXXXX";
    struct part files[PARTS] = {0};
    struct stat st;
    if (!mkdtemp(dir)) return 0;
    for (unsigned i = 0; i < PARTS; ++i) files[i].fd = -1;
    int ok = 1;
    unsigned synced = 0;
    for (unsigned pass = 0; pass < 2 && ok; ++pass) {
        struct exo_block parts[PARTS], disk;
        struct exo_segments segments;
        for (unsigned i = 0; i < PARTS && ok; ++i) {
            ok = open_part(files + i, dir, i, !pass);
            parts[i] = (struct exo_block){
                pass ? &ro : &rw, files + i, PART_BYTES / SECTOR, SECTOR, pass
            };
        }
        if (ok) ok = !exo_segments_attach(&segments, &disk, parts, PARTS, !pass) &&
                     disk.sectors == PARTS * PART_BYTES / SECTOR &&
                     disk.readonly == pass && seam_window(files, f, !pass);
        if (ok) {
            f->segmented = &disk;
            ok = session(f, generation + pass, pass ? NULL : iso);
            f->segmented = NULL;
        }
        if (ok) ok = seam_window(files, f, 0);
        synced = 0;
        for (unsigned i = 0; i < PARTS; ++i) {
            if (files[i].syncs == 1) ++synced;
            if (files[i].fd >= 0 && close(files[i].fd)) ok = 0;
            files[i].fd = -1;
        }
        if (synced != PARTS) ok = 0;
        if (!pass) {
            struct optical_image *image = iso->context;
            if (fclose(image->file)) ok = 0;
            image->file = NULL;
        }
    }
    for (unsigned i = 0; i < PARTS; ++i)
        if (files[i].owned && (lstat(files[i].path, &st) ||
            !same_file(&files[i].original, &st) || unlink(files[i].path))) ok = 0;
    if (rmdir(dir)) ok = 0;
    fprintf(stderr, "segmented parts=%u synced=%u lba=%llu bytes=%u verified=%d\n",
            (unsigned)PARTS, synced, (unsigned long long)TARGET_LBA, (unsigned)COPY,
            ok && f->raw_writes && f->reopened_reads);
    return ok;
}

int main(int argc, char **argv)
{
    static const struct exo_block_ops optical = {iso_read, NULL, NULL};
    const uint64_t generation = UINT64_C(0x100000011);
    struct fixture f = {0};
    struct optical_image image = {0};
    struct stat st, original;
    char path[PATH_MAX];
    int segmented = argc == 3 && !strcmp(argv[2], "--segmented");
    const char *dir = segmented ? "/tmp" : getenv("TMPDIR");
    if (!dir || !*dir) dir = "/tmp";
    int n = snprintf(path, sizeof path, "%s/exoboot-ld16-XXXXXX", dir);
    if (n < 0 || (size_t)n >= sizeof path || signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        return 2;
    int ok = 0;
    if ((argc != 2 && !segmented) || !(image.file = fopen(argv[1], "rb"))) return 2;
    memset(f.expected, 0x5a, sizeof f.expected);
    f.fd = segmented ? -1 : mkstemp(path);
    int owned = f.fd >= 0 && !fstat(f.fd, &original);
    if (!fstat(fileno(image.file), &st) && S_ISREG(st.st_mode) &&
        st.st_size > 0 && st.st_size % 2048 == 0) {
        const struct exo_block iso = {&optical, &image, (uint64_t)st.st_size / 2048, 2048, 1};
        if (segmented)
            ok = segmented_sessions(&f, generation, &iso);
        else if (owned && pwrite(f.fd, f.expected, sizeof f.expected, 0) == (ssize_t)sizeof f.expected)
            ok = session(&f, generation, &iso);
    }
    if (image.file && fclose(image.file)) ok = 0;
    image.file = NULL;
    if (f.fd >= 0 && close(f.fd)) ok = 0;
    if (ok && !segmented) {
        f.fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        ok = f.fd >= 0 && verify_file(&f, &original) &&
             session(&f, generation + 1, NULL) && verify_file(&f, &original);
        if (f.fd >= 0 && close(f.fd)) ok = 0;
    }
    /* Leave any replacement path untouched, including a symlink. */
    if (!segmented && (!owned || lstat(path, &st) || !same_file(&original, &st) || unlink(path)))
        ok = 0;
    fprintf(stderr, "stats replies=%zu iso_reads=%zu raw_writes=%zu flushes=%zu reopened_reads=%zu\n",
            f.replies, image.reads, f.raw_writes, f.flushes, f.reopened_reads);
    return !(ok && f.flushes == 1 && image.reads && f.raw_writes && f.reopened_reads);
}
