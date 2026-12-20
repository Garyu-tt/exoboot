/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Test only the newly added timer helper. Supply all clock samples in memory. */
#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static int problem;
static unsigned calls;
static int fake_clock(clockid_t id, struct timespec *t)
{
    assert(id == CLOCK_MONOTONIC && calls < 6);
    int index = (int)++calls;
    errno = EIO;
    if (problem == index) return -1;
    t->tv_sec = 1;
    t->tv_nsec = index;
    if (index == 3) {
        if (problem == 7) t->tv_nsec = -1;
        if (problem == 8) t->tv_nsec = 1000000000;
        if (problem == 9) t->tv_sec = -1;
        if (problem == 10) t->tv_nsec = 0;
        if (problem == 11) {
            t->tv_sec = 18446744073LL;
            t->tv_nsec = 709551616;
        }
    }
    if (problem == 12) {
        t->tv_sec = 18446744073LL;
        t->tv_nsec = 709551615;
    }
    return 0;
}
#define clock_gettime fake_clock
#include "own_helper.inc"
#undef clock_gettime

int main(void)
{
    for (problem=0; problem<=12; ++problem) {
        PresentTimes times = {.clock_ok=1};
        for (unsigned j=0; j<6; ++j) {
            errno = ERANGE;
            present_stamp(&times,j);
            assert(errno == ERANGE);
        }
        assert(times.clock_ok == (problem == 0 || problem == 12));
        assert(calls == (problem == 0 || problem == 12 ? 6u : problem <= 6 ? (unsigned)problem : 3u));
        for (unsigned k=0; k<6; ++k)
            assert(times.ns[k] == (problem == 12 ? UINT64_MAX : problem ? 0 : 1000000001u+k));
        uint64_t id = problem == 12 ? UINT64_MAX : (uint64_t)problem+1;
        errno = ERANGE;
        present_times_write(stdout,&times,id,id,id,(unsigned)problem%5);
        assert(errno == ERANGE);
        calls = 0;
    }
    return 0;
}
