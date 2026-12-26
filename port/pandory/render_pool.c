/*
 * render_pool.c  See render_pool.h.
 *
 * Every phase (draw the strips, resolve the strips; one phase when the picture is not zoomed) is a handshake: the calling
 * thread fills in the phase, wakes every worker, takes strips itself, and returns only when every worker has left the
 * phase. No thread is ever inside a phase while the next one is set up, so the strip counter needs no epoch.
 */
#include <sched.h>

#include <SDL.h>

#include "cps3_video.h"
#include "render_pool.h"

#define MAX_WORKERS 7

enum { PH_DRAW, PH_RESOLVE, PH_BOTH };

static SDL_Thread* thread[MAX_WORKERS];
static SDL_sem* wake[MAX_WORKERS];
static int workers;
static volatile int stopping;
static int phase_mode, phase_total;
static SDL_atomic_t next_strip, left_phase;

static void run_strips(void) {
    for (;;) {
        int i = SDL_AtomicAdd(&next_strip, 1);
        if (i >= phase_total) {
            return;
        }
        if (phase_mode != PH_RESOLVE) {
            cps3_video_draw_strip(i);
        }
        if (phase_mode != PH_DRAW) {
            cps3_video_resolve_strip(i);
        }
    }
}

static int worker_main(void* arg) {
    int k = (int)(intptr_t)arg;
    for (;;) {
        SDL_SemWait(wake[k]);
        if (stopping) {
            return 0;
        }
        run_strips();
        SDL_AtomicAdd(&left_phase, 1);
    }
}

static void begin_phase(int mode, int total) {
    int k;
    phase_mode = mode;
    phase_total = total;
    SDL_AtomicSet(&left_phase, 0);
    SDL_AtomicSet(&next_strip, 0);      /* last: a full barrier, the fields above are visible to whoever wakes */
    for (k = 0; k < workers; k++) {
        SDL_SemPost(wake[k]);
    }
}

static void end_phase(void) {
    while (SDL_AtomicGet(&left_phase) < workers) {
        sched_yield();
    }
}

int rpool_start(int threads) {
    if (threads > MAX_WORKERS + 1) {
        threads = MAX_WORKERS + 1;
    }
    while (workers + 1 < threads) {
        int k = workers;
        wake[k] = SDL_CreateSemaphore(0);
        thread[k] = wake[k] != NULL ? SDL_CreateThread(worker_main, "sfn-draw", (void*)(intptr_t)k) : NULL;
        if (thread[k] == NULL) {
            if (wake[k] != NULL) {
                SDL_DestroySemaphore(wake[k]);
                wake[k] = NULL;
            }
            break;                      /* fewer threads than asked for is fine */
        }
        workers++;
    }
    return workers + 1;
}

void rpool_stop(void) {
    int k;
    stopping = 1;
    for (k = 0; k < workers; k++) {
        SDL_SemPost(wake[k]);
    }
    for (k = 0; k < workers; k++) {
        SDL_WaitThread(thread[k], NULL);
        SDL_DestroySemaphore(wake[k]);
    }
    workers = 0;
}

int rpool_threads(void) {
    return workers + 1;
}

void rpool_render(u32* frame, s32 pitch, void (*overlap)(void)) {
    s32 nd, nr;
    if (!cps3_video_begin(frame, pitch, &nd, &nr) || workers == 0) {
        if (overlap != NULL) {
            overlap();
        }
        cps3_video_render(frame, pitch);
        return;
    }
    if (cps3_video_strips_fused()) {
        begin_phase(PH_BOTH, nd);
        if (overlap != NULL) {
            overlap();
        }
        run_strips();
        end_phase();
    } else {
        begin_phase(PH_DRAW, nd);
        if (overlap != NULL) {
            overlap();
        }
        run_strips();
        end_phase();
        begin_phase(PH_RESOLVE, nr);
        run_strips();
        end_phase();
    }
}
