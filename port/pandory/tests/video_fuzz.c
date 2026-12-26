/*
 * video_fuzz.c  The strip renderer on 1..4 threads against the upstream one-thread renderer, on random video memory.
 *
 * Random sprite lists (all sizes, flips, alpha, both depths, tilemap sprites, line scroll), random tilemap and zoom
 * registers (including zoom != 1, which uses the two-phase path), random screen sizes, random text layer. Every case runs
 * the upstream renderer (tests/video_ref.c, renamed ref_*) and then rpool_render on the same memory and compares every
 * pixel. The frames of one run follow each other, so rows that a zoomed frame does not clear (stale rows) must agree too.
 * Built and run under qemu by tests/video_fuzz.sh, which also runs mutants of cps3_video.c and render_pool.c that must fail.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "types.h"
#include "cps3_host.h"
#include "cps3_video.h"
#include "render_pool.h"

void ref_cps3_video_render(u32* frame, s32 pitch);

u16 cps3_sprite_ram[CPS3_SPRITE_RAM_SIZE / 2];
static u16 color_store[CPS3_COLOR_RAM_SIZE];
u16* cps3_color_ram;
u16 cps3_video_reg[CPS3_VIDEO_REG_SIZE / 2];
u8 cps3_char_ram[CPS3_CHAR_RAM_SIZE];
u16 cps3_ss_ram[CPS3_SS_RAM_SIZE / 2];
u16 cps3_ss_reg[CPS3_SS_REG_SIZE / 2];
u32 cps3_spritelist[CPS3_SPRITE_RAM_SIZE / 4];
u32 cps3_gscroll_buff[8];
u32 cps3_chr_jobs;
u8 cps3_char_pending[CPS3_CHAR_RAM_SIZE / 256 / 8];
void cps3_chr_dma_need(u32 tile) {
    (void)tile;
}

static u32 rs = 12345;
static u32 rnd(void) {
    rs ^= rs << 13;
    rs ^= rs >> 17;
    rs ^= rs << 5;
    return rs;
}
static u32 below(u32 n) {
    return rnd() % n;
}
static void setreg(u32 ofs, u32 v) {
    cps3_video_reg[ofs / 2] = (u16)(v >> 16);
    cps3_video_reg[ofs / 2 + 1] = (u16)v;
}

static u32 fa[CPS3_VIDEO_MAX_H][CPS3_VIDEO_MAX_W], fb[CPS3_VIDEO_MAX_H][CPS3_VIDEO_MAX_W];

static void make_case(int n) {
    u32 i, k, nsp, w = 384, h = 224;
    for (i = 0; i < sizeof(cps3_char_ram); i++) {
        cps3_char_ram[i] = (rnd() & 3) == 0 ? (u8)rnd() : 0;
    }
    for (i = 0; i < CPS3_COLOR_RAM_SIZE / 2; i++) {
        cps3_color_ram[i] = (u16)rnd();
    }
    for (i = 0; i < CPS3_SS_RAM_SIZE / 2; i++) {
        cps3_ss_ram[i] = (rnd() & 1) ? (u16)rnd() : 0;
    }
    for (i = 0; i < CPS3_SS_REG_SIZE / 2; i++) {
        cps3_ss_reg[i] = (u16)rnd();
    }
    for (i = 0; i < CPS3_SPRITE_RAM_SIZE / 2; i++) {
        cps3_sprite_ram[i] = (u16)rnd();
    }
    if (below(4) == 0) {
        w = 256 + below(257);
        h = 128 + below(129);
    }
    setreg(0x60, 0);
    setreg(0x64, w << 16);
    setreg(0x70, 0);
    setreg(0x74, h << 16);
    /* zoom: mostly 1, sometimes smaller, larger, 0, past the clamp */
    k = below(4);
    setreg(0x6C, k == 0 ? below(0xA0) : 0x40);
    setreg(0x7C, k == 0 ? below(0xA0) : (k == 1 ? 0x40 : 0x40));
    if (below(3) == 0) {
        setreg(0x7C, below(0xA0));
    }
    for (i = 0; i < 4; i++) {
        u32 base = 0x20 + i * 16;
        setreg(base, (below(1024) << 16) | below(1024));
        setreg(base + 4, (rnd() & ~0x8000u) | (below(4) ? 0x8000u : 0));
        setreg(base + 8, ((below(0x7B) << 24) & 0x7F000000) | ((below(0x7B) << 16) & 0x007F0000));
    }
    for (i = 0; i < 8; i++) {
        cps3_gscroll_buff[i] = (below(1024) << 16) | below(1024);
    }
    /* the sprite list: entries, then the terminator; sublists anywhere in the list RAM */
    memset(cps3_spritelist, 0, sizeof(cps3_spritelist));
    for (i = 0; i < CPS3_SPRITE_RAM_SIZE / 4; i++) {
        cps3_spritelist[i] = rnd();
    }
    nsp = 1 + below(40);
    for (i = 0; i < 0x2000 / 4; i += 4) {
        if (i / 4 >= nsp) {
            cps3_spritelist[i] = 0x80000000;
            break;
        }
        cps3_spritelist[i] = (below(8) << 28) | (below(24) << 16) | (below(0x7FF) << 4);
        cps3_spritelist[i + 1] = (below(400) << 16) | below(260);
        cps3_spritelist[i + 2] = rnd() & 0x7FFFFFFF;
    }
    /* sublist entries: sizes that draw something */
    for (i = 0x2000 / 4; i < CPS3_SPRITE_RAM_SIZE / 4; i += 4) {
        u32 size = below(5);
        cps3_spritelist[i + 1] = (below(0x3FF) << 16) | below(0x3FF);
        cps3_spritelist[i + 2] = (below(0x80) << 24) | (below(0x80) << 16) | (below(4) << 4) | (size << 2) | below(4);
    }
    (void)n;
}

int main(int argc, char** argv) {
    int cases = argc > 1 ? atoi(argv[1]) : 120;
    int threads = argc > 2 ? atoi(argv[2]) : 4;
    int bad = 0, c, used;
    cps3_color_ram = (u16*)(((uintptr_t)color_store + CPS3_COLOR_RAM_SIZE - 1) & ~(uintptr_t)(CPS3_COLOR_RAM_SIZE - 1));
    used = rpool_start(threads);
    printf("fuzz: %d cases, %d threads\n", cases, used);
    for (c = 0; c < cases && bad < 3; c++) {
        s32 w, h, x, y;
        int zoomed;
        make_case(c);
        zoomed = ((cps3_video_reg[0x6C / 2 + 1] & 0xFF) != 0x40) || ((cps3_video_reg[0x7C / 2 + 1] & 0xFF) != 0x40);
        memset(fa, 0xAA, sizeof(fa));
        memset(fb, 0xAA, sizeof(fb));
        ref_cps3_video_render(&fa[0][0], CPS3_VIDEO_MAX_W);
        rpool_render(&fb[0][0], CPS3_VIDEO_MAX_W, NULL);
        cps3_video_size(&w, &h);
        for (y = 0; y < CPS3_VIDEO_MAX_H; y++) {
            for (x = 0; x < CPS3_VIDEO_MAX_W; x++) {
                if (fa[y][x] != fb[y][x]) {
                    printf("FAIL case %d (%dx%d%s): x %d y %d: strips %08x, upstream %08x\n", c, w, h, zoomed ? ", zoomed" : "", x, y, fb[y][x],
                           fa[y][x]);
                    bad++;
                    y = CPS3_VIDEO_MAX_H;
                    break;
                }
            }
        }
    }
    rpool_stop();
    printf(bad ? "fuzz FAILED\n" : "fuzz ok: %d cases identical\n", c);
    return bad != 0;
}
