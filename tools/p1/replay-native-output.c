/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Optional host factory linked by Exoboot, never by a default Skrillex build. */
#define _POSIX_C_SOURCE 200809L
#include "replay_host_output.h"
#include "native-virgl-presenter.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>

static int configure_capture(P1NativePresenter *native) {
    const char *directory = getenv("EXO_NATIVE_CAPTURE_DIR");
    if (!directory) return 1;
    int fd = open(directory, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return 0;
    int ok = p1_native_presenter_capture_configure(native, fd, 1);
    int error = errno;
    (void)close(fd); errno = error;
    return ok;
}

int replay_host_output_open(ReplayHostOutput *out, const char *options, FILE *log) {
    if (!out || out->state || out->egl_display || out->presenter) {
        errno = EINVAL; return 0;
    }
    P1NativePresenter *native = calloc(1, sizeof *native);
    if (!native) return 0;
    out->state = native;
    if (!p1_native_presenter_open(native, options, log)) return 0;
    if (!configure_capture(native)) {
        fprintf(log ? log : stderr, "native-presenter capture=configuration_failed errno=%d\n", errno);
        return 0;
    }
    out->egl_display = native->display;
    out->presenter = &native->sink;
    return 1;
}

int replay_host_output_close(ReplayHostOutput *out) {
    if (!out) return 0;
    int ok = !out->state || p1_native_presenter_close(out->state);
    free(out->state);
    *out = (ReplayHostOutput){0};
    return ok;
}
