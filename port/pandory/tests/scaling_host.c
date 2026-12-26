/* scaling_host.c  Host-native test of the picture scaling (CLAUDE.md 5.3): the real main_sdl.c (SFN_PANDORY + SFN_TEST) built for the
 * PC's SDL2 with the board stubbed out. Every frame is a pattern where no two neighbouring pixels are equal, so an exact
 * n x n block per source pixel can be checked. Run by scaling_host.sh (offscreen video, software renderer, a window of each size). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <SDL.h>
#include "types.h"
#include "cps3_host.h"
#include "cps3_video.h"
#include "cps3_region.h"
#include "cps3_romset.h"
#include "cps3_kernel.h"
#include "cps3_sound.h"

char cps3_romset_error[512];
s32 cps3_load_romset(const char* p) { (void)p; return 0; }
s32 cps3_load_rom(const char* d) { (void)d; return 0; }
void cps3_eeprom_load(const char* p) { (void)p; }
void cps3_boot(void) {}
void cps3_run_frame(void) {}
void cps3_set_inputs(u32 a, u32 b, u32 c) { (void)a; (void)b; (void)c; }
void cps3_sound_render(s16* o, u32 n) { memset(o, 0, n * 4); }
void cps3_sound_reset(void) {}
void cps3_video_size(s32* w, s32* h) { *w = 384; *h = 224; }
/* the render pool and the upstream-renderer comparison are not part of the picture test: one thread, nothing to compare */
int rpool_start(int t) { (void)t; return 1; }
void rpool_stop(void) {}
int rpool_threads(void) { return 1; }
void rpool_render(u32* f, s32 p, void (*o)(void)) { (void)f; (void)p; (void)o; }
void ref_cps3_video_render(u32* f, s32 pitch) { (void)f; (void)pitch; }
void cps3_video_render(u32* f, s32 pitch) {
    s32 x, y;
    int smooth = getenv("SFN_TEST_PATTERN") != NULL;    /* a gradient: a fitted (non-integer) picture can be compared with it */
    for (y = 0; y < 224; y++)
        for (x = 0; x < 384; x++)
            f[y * pitch + x] = smooth ? (0xFF000000u | (u32)(x * 255 / 383) << 16 | (u32)(y * 255 / 223) << 8 | 128u) : 0xFF000000u | (u32)((x * 37 + y * 11) & 0xFF) << 16 | (u32)((x * 7 + y * 53 + 100) & 0xFF) << 8 | (u32)((x ^ y) * 29 & 0xFF) | 0x010101u * ((x + y) & 1) * 3;
}
int cps3_region_find(const char* n) { (void)n; return 0; }
void cps3_region_write(FILE* f, int r) { (void)f; (void)r; }
void cps3_region_apply(int r) { (void)r; }
void sfn_test_probe(int* v) { memset(v, 0, 8 * sizeof(int)); }

#define main sfn_front_end_main
#include "../../sdl/main_sdl.c"
#undef main
int main(int argc, char** argv) { return sfn_front_end_main(argc, argv); }
