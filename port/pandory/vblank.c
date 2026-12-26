/* See vblank.h. Same ioctl as neogeo-launcher's ports/pandory/vblank.c, with an absolute wait so a late frame can catch up. */
#define _GNU_SOURCE 1
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#include "vblank.h"

typedef union {                                  /* union drm_wait_vblank */
    struct {
        unsigned type, sequence;
        unsigned long signal;
    } request;
    struct {
        unsigned type, sequence;
        long sec, usec;
    } reply;
} Vbl;

static int fd = -1;

static double mono_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* absolute != 0: wait for the count `seq`; else seq refreshes from now (0 = just ask). Returns 0xFFFFFFFF on failure. */
static unsigned wait_vbl(int absolute, unsigned seq, double* at) {
    Vbl v;
    int r;
    if (fd < 0) {
        return 0xFFFFFFFFu;
    }
    do {
        memset(&v, 0, sizeof v);
        v.request.type = absolute ? 0 : 1;       /* 0 absolute, 1 relative */
        v.request.sequence = seq;
        r = ioctl(fd, _IOWR('d', 0x3a, Vbl), &v);
    } while (r < 0 && (errno == EINTR || errno == EAGAIN));
    if (r < 0) {
        fprintf(stderr, "display: waiting for the refresh failed (%s), the timer paces\n", strerror(errno));
        close(fd);
        fd = -1;
        return 0xFFFFFFFFu;
    }
    if (at != NULL) {
        *at = v.reply.sec * 1000.0 + v.reply.usec / 1000.0;
    }
    return v.reply.sequence;
}

int vb_open(double* period_ms) {
    double t0, t1, now;
    unsigned s0, s1;
    double p;
    fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "display: /dev/dri/card0: %s, the timer paces\n", strerror(errno));
        return 0;
    }
    s0 = wait_vbl(0, 1, &t0);
    s1 = s0 == 0xFFFFFFFFu ? s0 : wait_vbl(0, 12, &t1);
    now = mono_ms();
    if (s1 == 0xFFFFFFFFu) {
        return 0;
    }
    p = s1 != s0 ? (t1 - t0) / (s1 - s0) : 0;
    if (p < 16.0 || p > 17.5 || now - t1 > 50 || now - t1 < -1) {        /* the stamps are CLOCK_MONOTONIC: they must agree with ours */
        fprintf(stderr, "display: refresh every %.3f ms, seen %.1f ms late: not used, the timer paces\n", p, now - t1);
        close(fd);
        fd = -1;
        return 0;
    }
    *period_ms = p;
    return 1;
}

unsigned vb_count(void) {
    return wait_vbl(0, 0, NULL);
}

unsigned vb_wait_until(unsigned seq) {
    return wait_vbl(1, seq, NULL);
}

void vb_close(void) {
    if (fd >= 0) {
        close(fd);
        fd = -1;
    }
}
