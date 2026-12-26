/*
 * pandory_keys.h  The Pandory DX cabinet's keys for Street Fighter III, as pure functions (no SDL)
 *
 * The cabinet's buttons are keyboard keys (SDL scancodes below). Layout, per player:
 *     P1: arrows, A B C = light/medium/heavy punch, D E F = light/medium/heavy kick, 1 = Start, I = coin
 *     P2: PageUp PageDown Home End = up down left right, K L M = punches, N O P = kicks, 2 = Start, 9 = coin
 * Start is also a coin (the cabinet may have no Select): a press puts a coin in and, a moment later, Start.
 *
 * Shortcuts: hold Start, then press a button of the same cabinet (the button is not sent to the game):
 *     button 1 (A / K): the operator's test menu, on and off (settings, free play)
 *     button 2 (B / L): service coin
 *     button 4 (D / N): quit the game
 *
 * The frame-by-frame state is in PkState; pk_frame() takes the keyboard state of the frame and returns what the
 * board sees. The clock is the frames it is stepped with, so it is testable (tests/keys_test.c).
 */
#ifndef PANDORY_KEYS_H
#define PANDORY_KEYS_H

#include <stdint.h>

/* the game's input bits (the same values as CPS3_IN_*, checked in main_sdl.c) */
#define PK_UP    0x0001
#define PK_DOWN  0x0002
#define PK_LEFT  0x0004
#define PK_RIGHT 0x0008
#define PK_LP    0x0010
#define PK_MP    0x0020
#define PK_HP    0x0040
#define PK_LK    0x0080
#define PK_MK    0x0100
#define PK_HK    0x0200
#define PK_COIN  0x0800
#define PK_START 0x1000
#define PK_SYS_SERVICE 1
#define PK_SYS_TEST    2

/* SDL scancodes (SDL_scancode.h) */
#define PK_SC_A 4
#define PK_SC_B 5
#define PK_SC_C 6
#define PK_SC_D 7
#define PK_SC_E 8
#define PK_SC_F 9
#define PK_SC_I 12
#define PK_SC_K 14
#define PK_SC_L 15
#define PK_SC_M 16
#define PK_SC_N 17
#define PK_SC_O 18
#define PK_SC_P 19
#define PK_SC_1 30
#define PK_SC_2 31
#define PK_SC_9 38
#define PK_SC_RIGHT 79
#define PK_SC_LEFT 80
#define PK_SC_DOWN 81
#define PK_SC_UP 82
#define PK_SC_PAGEUP 75
#define PK_SC_HOME 74
#define PK_SC_END 77
#define PK_SC_PAGEDOWN 78
#define PK_NUM_SC 512

/* ---- the Start filter (Appendix B of the porting playbook, in C) ---- */
#define PK_HOLD_BACK 6     /* frames before the coin: a shortcut's first key comes to nothing */
#define PK_COIN_FRAMES 4
#define PK_GAP 2
#define PK_PULSE 5         /* the shortest Start the game gets (a quick tap) */
#define PK_START_AT (PK_HOLD_BACK + PK_COIN_FRAMES + PK_GAP)

typedef struct {
    int age;        /* frames since the press being played out (-1: none) */
    int was;
    int blocked;
} PkStartFilter;

static inline void pk_filter_init(PkStartFilter* f) {
    f->age = -1;
    f->was = 0;
    f->blocked = 0;
}

/* returns PK_COIN and/or PK_START for this frame; `down`: the Start key as it is this frame */
static inline uint32_t pk_filter_step(PkStartFilter* f, int down) {
    int pressed = down && !f->was;
    int age;
    uint32_t out = 0;
    f->was = down;
    if (f->blocked) {
        f->blocked = down;     /* after a shortcut: nothing until the key is let go */
        return 0;
    }
    if (f->age < 0) {
        if (!pressed) {
            return 0;
        }
        f->age = 0;
    }
    age = f->age++;
    if (age >= PK_HOLD_BACK && age < PK_HOLD_BACK + PK_COIN_FRAMES) {
        out |= PK_COIN;
    }
    if (age >= PK_START_AT) {
        if (down || age < PK_START_AT + PK_PULSE) {
            out |= PK_START;
        } else {
            f->age = -1;
        }
    }
    return out;
}

static inline void pk_filter_cancel(PkStartFilter* f) {
    f->age = -1;
    f->blocked = 1;
}

/* ---- the whole keyboard ---- */
typedef struct {
    PkStartFilter start[2];
    uint8_t prev[PK_NUM_SC];     /* the keys last frame */
    uint8_t consumed[PK_NUM_SC]; /* shortcut buttons held: not for the game until they are let go */
    int test_on;                 /* the test menu switch (toggled by Start + button 1) */
    int service_frames;          /* frames of service coin left */
    int quit;
} PkState;

static inline void pk_init(PkState* s) {
    int i;
    for (i = 0; i < PK_NUM_SC; i++) {
        s->prev[i] = s->consumed[i] = 0;
    }
    pk_filter_init(&s->start[0]);
    pk_filter_init(&s->start[1]);
    s->test_on = s->service_frames = s->quit = 0;
}

static const struct { uint16_t sc; uint16_t in; } pk_p1_map[] = {
    { PK_SC_UP, PK_UP }, { PK_SC_DOWN, PK_DOWN }, { PK_SC_LEFT, PK_LEFT }, { PK_SC_RIGHT, PK_RIGHT },
    { PK_SC_A, PK_LP }, { PK_SC_B, PK_MP }, { PK_SC_C, PK_HP }, { PK_SC_D, PK_LK }, { PK_SC_E, PK_MK }, { PK_SC_F, PK_HK },
};
static const struct { uint16_t sc; uint16_t in; } pk_p2_map[] = {
    { PK_SC_PAGEUP, PK_UP }, { PK_SC_PAGEDOWN, PK_DOWN }, { PK_SC_HOME, PK_LEFT }, { PK_SC_END, PK_RIGHT },
    { PK_SC_K, PK_LP }, { PK_SC_L, PK_MP }, { PK_SC_M, PK_HP }, { PK_SC_N, PK_LK }, { PK_SC_O, PK_MK }, { PK_SC_P, PK_HK },
};
#define PK_MAP_N 10
/* the shortcut buttons: button 1 = test menu, 2 = service coin, 4 = quit (A B D / K L N) */
static const uint16_t pk_shortcut_sc[2][3] = { { PK_SC_A, PK_SC_B, PK_SC_D }, { PK_SC_K, PK_SC_L, PK_SC_N } };
#define PK_SERVICE_FRAMES 4

/* One frame. `keys`: the keyboard state (1 = down). Returns the board's inputs for both players and the system
   switches; s->quit is set when the quit shortcut was used. */
static inline void pk_frame(PkState* s, const uint8_t* keys, uint32_t* p1, uint32_t* p2, uint32_t* sys) {
    uint32_t in[2] = { 0, 0 };
    int start_key[2] = { PK_SC_1, PK_SC_2 };
    int coin_key[2] = { PK_SC_I, PK_SC_9 };
    int start_held[2], any_start, p, i, j;
    start_held[0] = keys[PK_SC_1] != 0;
    start_held[1] = keys[PK_SC_2] != 0;
    any_start = start_held[0] || start_held[1];

    /* shortcuts: a button going down while a Start key is held (either one) */
    for (p = 0; p < 2; p++) {
        for (j = 0; j < 3; j++) {
            int sc = pk_shortcut_sc[p][j];
            if (keys[sc] && !s->prev[sc] && any_start) {
                s->consumed[sc] = 1;
                pk_filter_cancel(&s->start[0]);
                pk_filter_cancel(&s->start[1]);
                if (j == 0) {
                    s->test_on = !s->test_on;
                } else if (j == 1) {
                    s->service_frames = PK_SERVICE_FRAMES;
                } else {
                    s->quit = 1;
                }
            }
        }
    }
    /* map at key-down, keep until key-up: a consumed button stays out of the game until it is let go */
    for (p = 0; p < 2; p++) {
        for (i = 0; i < PK_MAP_N; i++) {
            int sc = p == 0 ? pk_p1_map[i].sc : pk_p2_map[i].sc;
            uint32_t bit = p == 0 ? pk_p1_map[i].in : pk_p2_map[i].in;
            if (!keys[sc]) {
                s->consumed[sc] = 0;
            } else if (!s->consumed[sc]) {
                in[p] |= bit;
            }
        }
        if (keys[coin_key[p]]) {
            in[p] |= PK_COIN;
        }
        in[p] |= pk_filter_step(&s->start[p], keys[start_key[p]] != 0);
    }
    *sys = (s->test_on ? PK_SYS_TEST : 0) | (s->service_frames > 0 ? PK_SYS_SERVICE : 0);
    if (s->service_frames > 0) {
        s->service_frames--;
    }
    *p1 = in[0];
    *p2 = in[1];
    for (i = 0; i < PK_NUM_SC; i++) {
        s->prev[i] = keys[i] != 0;
    }
}

#endif
