/* keys_test.c  Unit test of pandory_keys.h: every cabinet button, the Start filter, the shortcuts.
 *   sh tests/keys_test.sh        (compiles this, then runs the mutants, which must fail) */
#include <stdio.h>
#include <string.h>
#include "pandory_keys.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static uint8_t keys[PK_NUM_SC];
static PkState st;
static uint32_t o1, o2, osys;
static void frame(void) { pk_frame(&st, keys, &o1, &o2, &osys); }
static void reset(void) { memset(keys, 0, sizeof(keys)); pk_init(&st); }

int main(void) {
    int i, len, f;
    /* 1. every button of both players reaches exactly its game bit, and nothing else */
    {
        static const struct { int sc; uint32_t bit; int player; const char* name; } t[] = {
            { PK_SC_UP, PK_UP, 1, "P1 up" }, { PK_SC_DOWN, PK_DOWN, 1, "P1 down" }, { PK_SC_LEFT, PK_LEFT, 1, "P1 left" },
            { PK_SC_RIGHT, PK_RIGHT, 1, "P1 right" }, { PK_SC_A, PK_LP, 1, "P1 A light punch" },
            { PK_SC_B, PK_MP, 1, "P1 B medium punch" }, { PK_SC_C, PK_HP, 1, "P1 C heavy punch" },
            { PK_SC_D, PK_LK, 1, "P1 D light kick" }, { PK_SC_E, PK_MK, 1, "P1 E medium kick" },
            { PK_SC_F, PK_HK, 1, "P1 F heavy kick" }, { PK_SC_I, PK_COIN, 1, "P1 Select = coin" },
            { PK_SC_PAGEUP, PK_UP, 2, "P2 up" }, { PK_SC_PAGEDOWN, PK_DOWN, 2, "P2 down" }, { PK_SC_HOME, PK_LEFT, 2, "P2 left" },
            { PK_SC_END, PK_RIGHT, 2, "P2 right" }, { PK_SC_K, PK_LP, 2, "P2 K light punch" },
            { PK_SC_L, PK_MP, 2, "P2 L medium punch" }, { PK_SC_M, PK_HP, 2, "P2 M heavy punch" },
            { PK_SC_N, PK_LK, 2, "P2 N light kick" }, { PK_SC_O, PK_MK, 2, "P2 O medium kick" },
            { PK_SC_P, PK_HK, 2, "P2 P heavy kick" }, { PK_SC_9, PK_COIN, 2, "P2 Select = coin" },
        };
        for (i = 0; i < (int)(sizeof(t) / sizeof(t[0])); i++) {
            uint32_t want1 = t[i].player == 1 ? t[i].bit : 0, want2 = t[i].player == 2 ? t[i].bit : 0;
            reset();
            keys[t[i].sc] = 1;
            frame();
            CHECK(o1 == want1 && o2 == want2 && osys == 0, "%s: p1=%x p2=%x sys=%x (want %x %x)", t[i].name, o1, o2, osys, want1, want2);
            keys[t[i].sc] = 0;
            frame();
            CHECK(o1 == 0 && o2 == 0, "%s: still down after release", t[i].name);
        }
    }
    /* 2. Start: coin first, then Start, never together; a tap of any length reaches the game; held = held */
    for (len = 1; len <= 30; len++) {
        for (int pl = 0; pl < 2; pl++) {
            int coin_at = -1, start_at = -1, start_frames = 0;
            reset();
            for (f = 0; f < 60; f++) {
                keys[pl ? PK_SC_2 : PK_SC_1] = f < len;
                frame();
                uint32_t o = pl ? o2 : o1;
                CHECK(!((o & PK_COIN) && (o & PK_START)), "len %d: coin and Start in the same frame %d", len, f);
                CHECK((pl ? o1 : o2) == 0, "len %d: the other player got input", len);
                if ((o & PK_COIN) && coin_at < 0) coin_at = f;
                if (o & PK_START) { if (start_at < 0) start_at = f; start_frames++; }
            }
            CHECK(coin_at >= 6, "len %d: coin at frame %d (a Start is held back 6 frames)", len, coin_at);
            CHECK(start_at > coin_at && coin_at >= 0, "len %d: Start at %d, coin at %d", len, start_at, coin_at);
            CHECK(start_frames >= 5, "len %d: Start lasted %d frames (a tap is at least 5)", len, start_frames);
            if (len > PK_START_AT + PK_PULSE) CHECK(start_frames >= len - PK_START_AT, "len %d: held Start cut short (%d)", len, start_frames);
        }
    }
    /* presses work again afterwards */
    {
        int got = 0;
        reset();
        for (f = 0; f < 40; f++) { keys[PK_SC_1] = f < 20; frame(); }
        for (f = 0; f < 40; f++) { keys[PK_SC_1] = f < 20; frame(); got += (o1 & PK_START) != 0; }
        CHECK(got >= 5, "second press gave no Start");
    }
    /* 3. shortcuts: Start held, then D = quit (not sent to the game), Start gets nothing */
    {
        static const struct { int sc; const char* n; } q[] = { { PK_SC_D, "P1 D" }, { PK_SC_N, "P2 N" } };
        for (i = 0; i < 2; i++) for (int sk = 0; sk < 2; sk++) {
            uint32_t seen = 0;
            reset();
            keys[sk ? PK_SC_2 : PK_SC_1] = 1;
            for (f = 0; f < 3; f++) frame();
            keys[q[i].sc] = 1;
            for (f = 0; f < 40; f++) { frame(); seen |= o1 | o2; }
            CHECK(st.quit, "%s with Start %d: no quit", q[i].n, sk + 1);
            CHECK(!(seen & (PK_LK | PK_COIN | PK_START)), "%s with Start %d: the game saw %x", q[i].n, sk + 1, seen);
            keys[sk ? PK_SC_2 : PK_SC_1] = 0;
            for (f = 0; f < 5; f++) { frame(); CHECK(!((o1 | o2) & (PK_LK | PK_COIN | PK_START)), "%s: leak after Start released", q[i].n); }
        }
        /* a chord whose Start comes in the same frame as the button, or up to 5 frames before it, gives the game
           nothing from the Start: no coin, no Start, ever (held back 6 frames) */
        for (int gap = 0; gap <= 5; gap++) {
            uint32_t seen = 0;
            reset();
            keys[PK_SC_1] = 1;
            for (f = 0; f < gap; f++) { frame(); seen |= o1; }
            keys[PK_SC_D] = 1;
            for (f = 0; f < 40; f++) { frame(); seen |= o1; }
            keys[PK_SC_D] = 0; keys[PK_SC_1] = 0;
            CHECK(st.quit && !(seen & (PK_COIN | PK_START | PK_LK)), "chord with the button %d frames after Start: the game saw %x, quit %d", gap, seen, st.quit);
        }
        /* D alone, or D first and Start later, is just a kick */
        reset(); keys[PK_SC_D] = 1; frame(); CHECK(!st.quit && o1 == PK_LK, "D alone");
        reset(); keys[PK_SC_D] = 1; frame(); keys[PK_SC_1] = 1; for (f = 0; f < 3; f++) frame(); CHECK(!st.quit && (o1 & PK_LK), "D then Start");
        /* the other buttons held with Start are not shortcuts */
        reset(); keys[PK_SC_1] = 1; frame(); keys[PK_SC_C] = 1; frame(); CHECK(!st.quit && !st.test_on && !osys, "Start+C is not a shortcut");
    }
    /* test menu: Start + A toggles; A is not a punch then */
    {
        uint32_t punch = 0;
        reset();
        keys[PK_SC_1] = 1; frame(); keys[PK_SC_A] = 1; frame(); punch |= o1 & PK_LP;
        CHECK(osys & PK_SYS_TEST, "Start+A: test switch not on");
        keys[PK_SC_A] = 0; keys[PK_SC_1] = 0; frame(); frame();
        CHECK(osys & PK_SYS_TEST, "test switch must stay on until toggled off");
        keys[PK_SC_1] = 1; frame(); keys[PK_SC_A] = 1; frame();
        CHECK(!(osys & PK_SYS_TEST), "Start+A again: test switch not off");
        CHECK(!punch, "A was sent to the game as a punch");
    }
    /* service coin: Start + B, a short pulse */
    {
        int n = 0;
        reset();
        keys[PK_SC_1] = 1; frame(); keys[PK_SC_B] = 1;
        for (f = 0; f < 20; f++) { frame(); n += (osys & PK_SYS_SERVICE) != 0; }
        CHECK(n == PK_SERVICE_FRAMES, "service coin lasted %d frames", n);
    }
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("keys ok\n");
    return 0;
}
