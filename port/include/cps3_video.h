/*
 * cps3_video.h  Reference software renderer (cps3_video.c)
 */

#ifndef CPS3_VIDEO_H
#define CPS3_VIDEO_H

#include "types.h"

#define CPS3_VIDEO_MAX_W 512
#define CPS3_VIDEO_MAX_H 256

/* Visible size from the CRTC registers (384x224 until set). */
void cps3_video_size(s32* width, s32* height);
/* Draws a frame as 0xAARRGGBB. Pitch is in pixels. */
void cps3_video_render(u32* frame, s32 pitch);

/* The same frame in independent strips, for a renderer with several threads (cps3_video.c has the rules).
   cps3_video_begin returns 0 when the frame must be drawn by cps3_video_render on one thread. */
#define CPS3_VIDEO_STRIP 16
int cps3_video_begin(u32* frame, s32 pitch, s32* draw_strips, s32* resolve_strips);
int cps3_video_strips_fused(void);
void cps3_video_draw_strip(s32 i);
void cps3_video_resolve_strip(s32 i);

#endif
