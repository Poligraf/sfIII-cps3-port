/*
 * render_pool.h  The picture drawn by several threads (Pandory DX: 4 cores)
 *
 * cps3_video.c cuts a frame into strips of rows that do not depend on each other. This pool lets spare cores take strips
 * while the game thread (which also takes strips) is waiting for the picture. The pixels are the same as the one-thread
 * renderer's: tests/video_diff_test.sh compares them.
 */
#ifndef RENDER_POOL_H
#define RENDER_POOL_H

#include "types.h"

/* threads in total, the calling one included: 1 (or less) draws on the calling thread only. Returns the number in use. */
int rpool_start(int threads);
void rpool_stop(void);
int rpool_threads(void);
/* Draws the frame (cps3_video_render's result). `overlap`, if not NULL, runs on the calling thread while the other
   threads already draw: it must not touch the video memory. */
void rpool_render(u32* frame, s32 pitch, void (*overlap)(void));

#endif
