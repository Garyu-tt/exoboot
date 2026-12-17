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

/* Pipe framing is private to the host test. The storage service owns the
 * request and response format, including sequencing, CRCs and block limits. */
enum { FRAME = 64, BOUNCE = 65536 };
struct optical_image {
    FILE *file;
    size_t reads, bytes;
};
struct fixture {
    int fd;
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
    if (off > sizeof f->expected || bytes > sizeof f->expected - off ||
        pread(f->fd, dst, bytes, (off_t)off) != (ssize_t)bytes)
        return -1;
    if (f->flushes) ++f->reopened_reads;
    f->read_bytes = bytes;
    return 0;
}

static int raw_write(void *ctx, uint64_t off, const void *src, size_t bytes)
{
    struct fixture *f = ctx;
    if (f->flushes || off > sizeof f->expected || bytes > sizeof f->expected - off ||
        pwrite(f->fd, src, bytes, (off_t)off) != (ssize_t)bytes)
        return -1;
    memcpy(f->expected + off, src, bytes);
    ++f->raw_writes;
    return 0;
}

static int raw_flush(void *ctx)
{
    struct fixture *f = ctx;
    if (fsync(f->fd)) return -1;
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
        iso ? &writable : &readonly, f, sizeof f->expected / 512, 512, !iso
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
        if (op != 1 || status) f->read_bytes = 0;
        else if (iso && exo_cmd_get(request + 6 * 4) == 1)
            f->read_bytes = ((struct optical_image *)iso->context)->bytes;
        if (f->read_bytes > BOUNCE) return 0;
        memset(data + f->read_bytes, 0, BOUNCE - f->read_bytes);
        if (fwrite(response, 1, sizeof response, stdout) != sizeof response ||
            fwrite(data, 1, BOUNCE, stdout) != BOUNCE || fflush(stdout))
            return 0;
        ++f->replies;
        if (op == 3 && !status) return iso && f->flushes == 1;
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

int main(int argc, char **argv)
{
    static const struct exo_block_ops optical = {iso_read, NULL, NULL};
    const uint64_t generation = UINT64_C(0x100000011);
    struct fixture f = {0};
    struct optical_image image = {0};
    struct stat st, original;
    char path[PATH_MAX];
    const char *dir = getenv("TMPDIR");
    if (!dir || !*dir) dir = "/tmp";
    int n = snprintf(path, sizeof path, "%s/exoboot-ld16-XXXXXX", dir);
    if (n < 0 || (size_t)n >= sizeof path || signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        return 2;
    int ok = 0;
    if (argc != 2 || !(image.file = fopen(argv[1], "rb"))) return 2;
    memset(f.expected, 0x5a, sizeof f.expected);
    f.fd = mkstemp(path);
    int owned = f.fd >= 0 && !fstat(f.fd, &original);
    if (owned && !fstat(fileno(image.file), &st) && S_ISREG(st.st_mode) &&
        st.st_size > 0 && st.st_size % 2048 == 0 &&
        pwrite(f.fd, f.expected, sizeof f.expected, 0) == (ssize_t)sizeof f.expected) {
        const struct exo_block iso = {&optical, &image, (uint64_t)st.st_size / 2048, 2048, 1};
        ok = session(&f, generation, &iso);
    }
    if (fclose(image.file)) ok = 0;
    image.file = NULL;
    if (f.fd >= 0 && close(f.fd)) ok = 0;
    if (ok) {
        f.fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
        ok = f.fd >= 0 && verify_file(&f, &original) &&
             session(&f, generation + 1, NULL) && verify_file(&f, &original);
        if (f.fd >= 0 && close(f.fd)) ok = 0;
    }
    /* Leave any replacement path untouched, including a symlink. */
    if (!owned || lstat(path, &st) || !same_file(&original, &st) || unlink(path))
        ok = 0;
    fprintf(stderr, "stats replies=%zu iso_reads=%zu raw_writes=%zu flushes=%zu reopened_reads=%zu\n",
            f.replies, image.reads, f.raw_writes, f.flushes, f.reopened_reads);
    return !(ok && f.flushes == 1 && image.reads && f.raw_writes && f.reopened_reads);
}
