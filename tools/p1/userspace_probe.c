// SPDX-License-Identifier: GPL-3.0-or-later
/* P1 Linux userspace qualification. Run as an ordinary dynamic ELF, never PID 1.
 * A PASS requires real results from Linux syscalls and pthread synchronization.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <unistd.h>

static _Thread_local int tls_value = 19;
static pthread_barrier_t barrier;
static atomic_int failures;
static atomic_int futex_word;
static atomic_int waiter_ready;
static const char self_path[] = "/usr/bin/p1-userspace";

static int failed(const char *stage)
{
    printf("P1:%s FAIL errno=%d\n", stage, errno);
    return 1;
}

static int test_files(void)
{
    const char expected[] = "p1-file-payload:173*3+7=526";
    char actual[sizeof expected];
    const char path[] = "/tmp/p1-userspace-file";
    struct stat st;
    int fd = open(path, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (fd < 0) return failed("file-open");
    int ok = write(fd, expected, sizeof expected) == sizeof expected &&
        lseek(fd, 0, SEEK_SET) == 0 && read(fd, actual, sizeof actual) == sizeof actual &&
        !memcmp(expected, actual, sizeof expected) && fstat(fd, &st) == 0 &&
        st.st_size == sizeof expected;
    if (close(fd) || unlink(path)) ok = 0;
    if (!ok) return failed("file-io");
    puts("P1:file-io PASS");
    return 0;
}

static int test_memory(void)
{
    long page = sysconf(_SC_PAGESIZE);
    if (page < 1024 || page > 65536) return failed("page-size");
    size_t bytes = (size_t)page * 3;
    unsigned char *p = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                            MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return failed("mmap");
    for (size_t i = 0; i < bytes; ++i) p[i] = (unsigned char)(i * 13 + 7);
    if (mprotect(p, bytes, PROT_READ)) return failed("mprotect");
    for (size_t i = 0; i < bytes; ++i)
        if (p[i] != (unsigned char)(i * 13 + 7)) return failed("mmap-verify");
    if (munmap(p, bytes)) return failed("munmap");
    puts("P1:mmap-mprotect PASS");
    return 0;
}

static int test_process(void)
{
    int channels[2];
    if (pipe(channels)) return failed("pipe");
    pid_t pid = fork();
    if (pid < 0) return failed("fork");
    if (!pid) {
        close(channels[0]);
        if (dup2(channels[1], STDOUT_FILENO) < 0) _exit(91);
        close(channels[1]);
        execl(self_path, self_path, "--child", (char *)NULL);
        _exit(92);
    }
    close(channels[1]);
    char response[64];
    size_t n = 0;
    ssize_t got;
    while (n < sizeof response && (got = read(channels[0], response + n, sizeof response - n)) > 0)
        n += (size_t)got;
    close(channels[0]);
    int status;
    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 37 ||
            n != sizeof("P1:exec-child 526\n") - 1 ||
            memcmp(response, "P1:exec-child 526\n", n)) return failed("fork-exec-wait");
    puts("P1:fork-exec-wait PASS child_exit=37 child_value=526");
    return 0;
}

static void *thread_worker(void *arg)
{
    int value = (int)(long)arg;
    if (tls_value != 19) atomic_fetch_add(&failures, 1);
    tls_value = value;
    errno = value + 100;
    int rc = pthread_barrier_wait(&barrier);
    if (rc && rc != PTHREAD_BARRIER_SERIAL_THREAD) atomic_fetch_add(&failures, 1);
    for (int i = 0; i < 32; ++i) sched_yield();
    if (tls_value != value || errno != value + 100) atomic_fetch_add(&failures, 1);
    return (void *)(long)(tls_value * 3 + 7);
}

static int test_threads(void)
{
    pthread_t workers[2];
    void *result[2];
    if (pthread_barrier_init(&barrier, NULL, 3)) return failed("pthread-barrier");
    tls_value = 71;
    if (pthread_create(&workers[0], NULL, thread_worker, (void *)23L) ||
        pthread_create(&workers[1], NULL, thread_worker, (void *)41L)) return failed("pthread-create");
    int rc = pthread_barrier_wait(&barrier);
    if (rc && rc != PTHREAD_BARRIER_SERIAL_THREAD) return failed("pthread-barrier-main");
    if (pthread_join(workers[0], &result[0]) || pthread_join(workers[1], &result[1]) ||
        result[0] != (void *)76L || result[1] != (void *)130L || tls_value != 71 ||
        atomic_load(&failures) || pthread_barrier_destroy(&barrier)) return failed("pthread-tls");
    puts("P1:pthread-tls PASS workers=2 tls=71,23,41 values=76,130");
    return 0;
}

static void *futex_waiter(void *unused)
{
    (void)unused;
    atomic_store_explicit(&waiter_ready, 1, memory_order_release);
    /* Linux FUTEX_WAIT_PRIVATE=128. A wake must find this actual waiter. */
    for (;;) {
        long rc = syscall(SYS_futex, &futex_word, 128, 0, NULL, NULL, 0);
        if (rc == 0) return (void *)43L;
        if (errno != EINTR) return (void *)97L;
    }
}

static int test_futex(void)
{
    pthread_t worker;
    void *result;
    if (pthread_create(&worker, NULL, futex_waiter, NULL)) return failed("futex-thread");
    while (!atomic_load_explicit(&waiter_ready, memory_order_acquire)) sched_yield();
    long count;
    do {
        /* FUTEX_WAKE_PRIVATE=129. Do not count an empty wake as success. */
        count = syscall(SYS_futex, &futex_word, 129, 1, NULL, NULL, 0);
        if (count < 0) return failed("futex-wake");
        if (!count) sched_yield();
    } while (!count);
    if (count != 1 || pthread_join(worker, &result) || result != (void *)43L)
        return failed("futex-wait-wake");
    puts("P1:futex-wait-wake PASS awakened=1 returned=43");
    return 0;
}

int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    alarm(30);
    if (argc == 2 && !strcmp(argv[1], "--child")) {
        printf("P1:exec-child %d\n", 173 * 3 + 7);
        return 37;
    }
    struct utsname name;
    if (uname(&name)) return failed("uname");
    printf("P1:dynamic-enter machine=%s kernel=%s pid=%ld\n", name.machine, name.release, (long)getpid());
    if (strcmp(name.machine, "x86_64")) return failed("architecture");
    if (test_files() || test_memory() || test_process() || test_threads() || test_futex()) return 1;
    puts("P1:SUITE PASS");
    return 0;
}
