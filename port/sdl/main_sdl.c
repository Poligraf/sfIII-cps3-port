/*
 * main_sdl.c  The PC front end (SDL2)
 *
 *     sfn [sfiiin.zip | folder]
 *
 * The ROM set is MAME's sfiiin.zip, read as it is (cps3_romset.c). With no argument it is looked for in the
 * roms folder next to sfn.exe, then in rom-data folders (bios.bin, cg.bin and user5.bin, as the 3DS unpacks
 * them). The settings EEPROM is saved next to the ROM set, with settings.ini (the region, cps3_region.c, and the
 * picture's shape and size, SCREEN and SCALE).
 *
 * Runs the board at its 59.59 Hz frame rate with the software renderer. Alt+Enter or F11 toggles full screen,
 * F12 saves frame.bmp, Escape quits.
 *
 * Controls (MAME's defaults where it has one): arrows, A S D punches, Z X C kicks, 1 start, 5 coin; 2 and 6 for
 * player 2's start and coin; F2 the test switch (settings, free play), 9 the service coin. Game controllers:
 * the first is player 1, the second player 2; D-pad or left stick, X Y RB punches, A B RT kicks, Start, Back
 * for a coin.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <SDL.h>

#ifdef SFN_PANDORY
#include <time.h>
#include <unistd.h>
#include "pandory_keys.h"
#include "render_pool.h"
#include "vblank.h"
#endif

#include "types.h"
#include "cps3_host.h"
#include "cps3_kernel.h"
#include "cps3_video.h"
#include "cps3_sound.h"
#include "cps3_region.h"
#include "cps3_romset.h"

#define FRAME_HZ (42954545.0 / 6.0 / 455.0 / 264.0)

#ifdef SFN_PANDORY
/* Pandory DX: SDL 2.0.7 has no per-texture filter (2.0.12): it is the hint's value when the texture is made */
#define SDL_SetTextureScaleMode(t, m) ((void)0)
static SDL_Texture* make_texture(SDL_Renderer* ren, Uint32 fmt, int access, int w, int h, int linear) {
    const char* old = SDL_GetHint(SDL_HINT_RENDER_SCALE_QUALITY);
    char saved[16];
    SDL_Texture* t;
    snprintf(saved, sizeof(saved), "%s", old != NULL ? old : "");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, linear ? "1" : "0");
    t = SDL_CreateTexture(ren, fmt, access, w, h);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, saved[0] != '\0' ? saved : "0");
    return t;
}
#else
#define make_texture(ren, fmt, access, w, h, linear) SDL_CreateTexture(ren, fmt, access, w, h)
#endif

static u32 frame[CPS3_VIDEO_MAX_H][CPS3_VIDEO_MAX_W];

#ifndef SFN_PANDORY
void host_divzero_install(void);
#endif

static SDL_GameController* pads[2];

#define TRIGGER_ON  1000    /* of 32767: any press of the trigger, above the noise some pads have at rest */

static u32 pad_input(SDL_GameController* c) {
    static const struct {
        SDL_GameControllerButton b;
        u32 in;
    } map[] = {
        { SDL_CONTROLLER_BUTTON_DPAD_UP, CPS3_IN_UP },       { SDL_CONTROLLER_BUTTON_DPAD_DOWN, CPS3_IN_DOWN },
        { SDL_CONTROLLER_BUTTON_DPAD_LEFT, CPS3_IN_LEFT },   { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, CPS3_IN_RIGHT },
        { SDL_CONTROLLER_BUTTON_X, CPS3_IN_LP },             { SDL_CONTROLLER_BUTTON_Y, CPS3_IN_MP },
        { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, CPS3_IN_HP }, { SDL_CONTROLLER_BUTTON_A, CPS3_IN_LK },
        { SDL_CONTROLLER_BUTTON_B, CPS3_IN_MK },             { SDL_CONTROLLER_BUTTON_START, CPS3_IN_START },
        { SDL_CONTROLLER_BUTTON_BACK, CPS3_IN_COIN },
    };
    u32 in = 0;
    u32 i;
    s32 x, y;
    if (c == NULL) {
        return 0;
    }
    for (i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        if (SDL_GameControllerGetButton(c, map[i].b)) {
            in |= map[i].in;
        }
    }
    if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > TRIGGER_ON) {
        in |= CPS3_IN_HK;
    }
    x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
    y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
    in |= x < -16000 ? CPS3_IN_LEFT : x > 16000 ? CPS3_IN_RIGHT : 0;
    in |= y < -16000 ? CPS3_IN_UP : y > 16000 ? CPS3_IN_DOWN : 0;
    return in;
}

static void open_pads(void) {
    s32 i, n = 0;
    for (i = 0; i < 2; i++) {
        if (pads[i] != NULL && !SDL_GameControllerGetAttached(pads[i])) {
            SDL_GameControllerClose(pads[i]);
            pads[i] = NULL;
        }
    }
    for (i = 0; i < SDL_NumJoysticks() && n < 2; i++) {
        if (SDL_IsGameController(i)) {
            SDL_GameController* c = SDL_GameControllerOpen(i);     /* returns the same one if already open */
            if (pads[0] != c && pads[1] != c) {
                if (pads[0] == NULL) {
                    pads[0] = c;
                } else if (pads[1] == NULL) {
                    pads[1] = c;
                }
            } else {
                SDL_GameControllerClose(c);                         /* drop the extra reference */
            }
            n++;
        }
    }
}

#ifdef SFN_PANDORY
/* the cabinet's keys (pandory_keys.h); the first 24 presses are logged */
#ifdef SFN_TEST
void sfn_test_probe(int* v);
#endif
static PkState keys_state;
static int quit_request;
#ifdef SFN_TEST
/* SFN_TEST_KEYS="frame:scancode:d;frame:scancode:u;...": cabinet scancodes, before the remap, so pk_frame is part of
   what is tested. The frame is the number of frames run so far. */
static int test_frame;
static Uint8 test_keys[PK_NUM_SC];
static void test_script(void) {
    static const char* pos;
    static int started;
    int fr, sc;
    char ud;
    int used;
    if (!started) {
        pos = getenv("SFN_TEST_KEYS");
        started = 1;
    }
    while (pos != NULL && *pos != '\0') {
        if (sscanf(pos, "%d:%d:%c%n", &fr, &sc, &ud, &used) != 3) {
            fprintf(stderr, "test: bad SFN_TEST_KEYS near '%s'\n", pos);
            exit(2);
        }
        if (fr > test_frame) {
            break;
        }
        test_keys[sc] = ud == 'd';
        pos += used;
        while (*pos == ';') {
            pos++;
        }
    }
}
#endif
static void read_inputs(void) {
    static int logged;
    static Uint8 prev[PK_NUM_SC];
#ifdef SFN_TEST
    const Uint8* k;
    test_script();
    k = test_keys;
#else
    const Uint8* k = SDL_GetKeyboardState(NULL);
#endif
    uint32_t p1, p2, sys;
    int i;
    for (i = 0; i < PK_NUM_SC && logged < 24; i++) {
        if (k[i] && !prev[i]) {
            logged++;
            fprintf(stderr, "key: scancode %d\n", i);
        }
    }
    memcpy(prev, k, PK_NUM_SC);
    pk_frame(&keys_state, k, &p1, &p2, &sys);
    p1 |= pad_input(pads[0]);
    p2 |= pad_input(pads[1]);
    if (keys_state.quit) {
        quit_request = 1;
    }
    cps3_set_inputs(p1, p2, sys);
}
#else
static void read_inputs(void) {
    static const struct {
        SDL_Scancode k;
        u32 in;
    } p1_keys[] = {
        { SDL_SCANCODE_UP, CPS3_IN_UP }, { SDL_SCANCODE_DOWN, CPS3_IN_DOWN }, { SDL_SCANCODE_LEFT, CPS3_IN_LEFT },
        { SDL_SCANCODE_RIGHT, CPS3_IN_RIGHT }, { SDL_SCANCODE_A, CPS3_IN_LP }, { SDL_SCANCODE_S, CPS3_IN_MP },
        { SDL_SCANCODE_D, CPS3_IN_HP }, { SDL_SCANCODE_Z, CPS3_IN_LK }, { SDL_SCANCODE_X, CPS3_IN_MK },
        { SDL_SCANCODE_C, CPS3_IN_HK }, { SDL_SCANCODE_1, CPS3_IN_START }, { SDL_SCANCODE_5, CPS3_IN_COIN },
    };
    const Uint8* k = SDL_GetKeyboardState(NULL);
    u32 p1 = pad_input(pads[0]);
    u32 p2 = pad_input(pads[1]);
    u32 sys = 0;
    u32 i;
    for (i = 0; i < sizeof(p1_keys) / sizeof(p1_keys[0]); i++) {
        if (k[p1_keys[i].k]) {
            p1 |= p1_keys[i].in;
        }
    }
    p2 |= k[SDL_SCANCODE_2] ? CPS3_IN_START : 0;
    p2 |= k[SDL_SCANCODE_6] ? CPS3_IN_COIN : 0;
    sys |= k[SDL_SCANCODE_F2] ? CPS3_SYS_TEST : 0;
    sys |= k[SDL_SCANCODE_9] ? CPS3_SYS_SERVICE : 0;
    cps3_set_inputs(p1, p2, sys);
}
#endif

static void save_bmp(const char* path, s32 w, s32 h) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom(frame, w, h, 32, CPS3_VIDEO_MAX_W * 4, SDL_PIXELFORMAT_ARGB8888);
    if (s != NULL) {
        SDL_SaveBMP(s, path);
        SDL_FreeSurface(s);
    }
}

/* ---- sound: each frame's samples are queued to the audio device ----
 *
 * The device is opened at its own rate and the sound chip's 37287 Hz is converted here (SDL_AudioStream).
 * Asking WASAPI to convert the odd rate itself made it drop about 8 ms of sound every second or so.
 */

static SDL_AudioDeviceID audio_dev;
static SDL_AudioStream* audio_conv;
static double audio_ratio;          /* device samples per sound chip sample */
static double sound_acc;
static s16 sound_buf[2 * 2048];
static s16 conv_buf[2 * 4096];

static void sound_queue(const s16* buf, u32 n) {
    int got;
    SDL_AudioStreamPut(audio_conv, buf, (int)(n * 4));
    while ((got = SDL_AudioStreamGet(audio_conv, conv_buf, sizeof(conv_buf))) > 0) {
        SDL_QueueAudio(audio_dev, conv_buf, (u32)got);
    }
}

static void sound_open(void) {
    SDL_AudioSpec want, have;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        return;
    }
    SDL_zero(want);
    want.freq = 48000;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
#ifdef SFN_PANDORY
    /* the card can be busy (confirmed on the device): retry a few times, then try the other device choice. Never an
       empty AUDIODEV. S16 samples: float plays static on the box's "internal" device. */
    {
        int attempt;
        audio_dev = 0;
        for (attempt = 0; attempt < 6 && audio_dev == 0; attempt++) {
            if (attempt == 3 && getenv("AUDIODEV") != NULL) {
                fprintf(stderr, "audio: AUDIODEV=%s failed, trying the default device\n", getenv("AUDIODEV"));
                unsetenv("AUDIODEV");
            }
            audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
            if (audio_dev == 0) {
                fprintf(stderr, "audio: open failed (try %d): %s\n", attempt + 1, SDL_GetError());
                SDL_Delay(200);
            }
        }
        if (audio_dev != 0) {
            fprintf(stderr, "audio: opened, device %d Hz, %d channels, %d frames a buffer (%s)\n", have.freq,
                    have.channels, (int)have.samples, SDL_GetCurrentAudioDriver());
        }
    }
#else
    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
#endif
    if (audio_dev != 0) {
        audio_conv = SDL_NewAudioStream(AUDIO_S16SYS, 2, (int)(CPS3_SOUND_RATE + 0.5), AUDIO_S16SYS, 2, have.freq);
        if (audio_conv == NULL) {
            SDL_CloseAudioDevice(audio_dev);
            audio_dev = 0;
        }
    }
    if (audio_dev == 0) {
        fprintf(stderr, "no sound: %s\n", SDL_GetError());
    } else {
        u32 n = (u32)(CPS3_SOUND_RATE / FRAME_HZ) * 3;
        audio_ratio = have.freq / CPS3_SOUND_RATE;
        memset(sound_buf, 0, sizeof(sound_buf));
        sound_queue(sound_buf, n);      /* three frames ahead */
        SDL_PauseAudioDevice(audio_dev, 0);
    }
}

/* stretches n stereo samples to m (linear) into stretch_buf */
static s16 stretch_buf[2 * 2200];

static void stretch(const s16* in, u32 n, u32 m) {
    u32 i;
    for (i = 0; i < m; i++) {
        u32 at = (u32)(((Uint64)i * (n - 1) << 16) / (m > 1 ? m - 1 : 1));
        u32 k = at >> 16, f = at & 0xFFFF;
        u32 k1 = k + 1 < n ? k + 1 : k;
        stretch_buf[i * 2] = (s16)(in[k * 2] + (((s32)in[k1 * 2] - in[k * 2]) * (s32)f >> 16));
        stretch_buf[i * 2 + 1] = (s16)(in[k * 2 + 1] + (((s32)in[k1 * 2 + 1] - in[k * 2 + 1]) * (s32)f >> 16));
    }
}

/* Each frame renders the board's samples for a frame: the game reads the voices' state back, so the count must
   not depend on the sound device. The device's clock drifts from the frame rate, so to keep 2-6 frames queued
   the samples are stretched a little (under 1%) on the way out, or a frame of silence goes ahead after a stall. */
static double sound_per_frame = CPS3_SOUND_RATE / CPS3_FRAME_HZ;     /* the panel's refresh instead, when the game follows it */
static void sound_frame(void) {
    u32 n;
    sound_acc += sound_per_frame;
    n = (u32)sound_acc;
    sound_acc -= n;
    cps3_sound_render(sound_buf, n);
    if (audio_dev != 0) {
        u32 queued = (u32)(SDL_GetQueuedAudioSize(audio_dev) / 4 / audio_ratio);
        u32 per = (u32)sound_per_frame;
        if (queued < per) {
            memset(stretch_buf, 0, per * 4);
            sound_queue(stretch_buf, per);
        }
        if (queued > per * 6) {
            stretch(sound_buf, n, n - n / 128);
            sound_queue(stretch_buf, n - n / 128);
        } else if (queued < per * 2) {
            stretch(sound_buf, n, n + n / 128);
            sound_queue(stretch_buf, n + n / 128);
        } else {
            sound_queue(sound_buf, n);
        }
    }
}

#ifdef SFN_TEST
/* the one-thread renderer of the upstream commit (tests/video_ref.c, renamed): every drawn frame is compared with it */
void ref_cps3_video_render(u32* frame, s32 pitch);
static u32 ref_frame[CPS3_VIDEO_MAX_H][CPS3_VIDEO_MAX_W];
static int cmp_on = -1, cmp_frames, cmp_bad;
static void compare_frame(s32 w, s32 h) {
    s32 y, x;
    if (cmp_on < 0) {
        cmp_on = getenv("SFN_TEST_COMPARE") != NULL;
    }
    if (!cmp_on) {
        return;
    }
    ref_cps3_video_render(&ref_frame[0][0], CPS3_VIDEO_MAX_W);
    cmp_frames++;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            if (frame[y][x] != ref_frame[y][x]) {
                if (cmp_bad++ < 5) {
                    fprintf(stderr, "compare: frame %d differs at x %d y %d: %08x, the one-thread renderer gives %08x\n", cmp_frames, x, y,
                            frame[y][x], ref_frame[y][x]);
                }
                return;
            }
        }
    }
}
#endif

#ifdef SFN_PANDORY
static double now_ms(void);
static double sound_ms;
/* sound_frame, timed; on the game thread, while the other cores draw the picture */
static void sound_timed(void) {
    double a = now_ms();
    sound_frame();
    sound_ms += now_ms() - a;
}
#endif

#define TITLE "Street Fighter III New Generation"

static int is_file(const char* path) {
    FILE* f = fopen(path, "rb");
    if (f != NULL) {
        fclose(f);
    }
    return f != NULL;
}

/* an error: a message box on the PC, the log on the device (the box has no desktop for a message box) */
static void show_error(const char* title, const char* msg) {
#ifdef SFN_PANDORY
    fprintf(stderr, "%s: %s\n", title, msg);
#else
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, msg, NULL);
#endif
}

static int ends_with(const char* s, const char* end) {
    size_t n = strlen(s), m = strlen(end);
    return n >= m && SDL_strcasecmp(s + n - m, end) == 0;
}

/* loads the ROM set from the argument or the usual places; save_dir gets the folder for the EEPROM */
static int load_game(const char* arg, char* save_dir, size_t len) {
    char* base = SDL_GetBasePath();     /* sfn.exe's folder, with a trailing slash */
    char zip[512], dir[512], msg[1200];
    int found = 0;
    zip[0] = dir[0] = '\0';
    if (arg != NULL && ends_with(arg, ".zip")) {
        snprintf(zip, sizeof(zip), "%s", arg);
    } else if (arg != NULL) {
        snprintf(zip, sizeof(zip), "%s/sfiiin.zip", arg);
        if (!is_file(zip)) {
            zip[0] = '\0';
            snprintf(dir, sizeof(dir), "%s", arg);
        }
    } else {
#ifdef SFN_PANDORY
        const char* tries[4][2] = { { base, "roms" }, { base, "" }, { base, "rom-data" }, { "", "rom-data" } };
#define TRIES 4
#else
        const char* tries[3][2] = { { base, "roms" }, { base, "rom-data" }, { "", "rom-data" } };
#define TRIES 3
#endif
        int i;
        for (i = 0; i < TRIES && !found; i++) {
            snprintf(zip, sizeof(zip), "%s%s/sfiiin.zip", tries[i][0] ? tries[i][0] : "", tries[i][1]);
            snprintf(dir, sizeof(dir), "%s%s", tries[i][0] ? tries[i][0] : "", tries[i][1]);
            if (is_file(zip)) {
                dir[0] = '\0';
                found = 1;
            } else {
                char bios[600];
                zip[0] = '\0';
                snprintf(bios, sizeof(bios), "%s/bios.bin", dir);
                found = is_file(bios);
            }
        }
        if (!found) {
            snprintf(msg, sizeof(msg), "The ROM set was not found.\n\nPut sfiiin.zip (MAME, non-merged) in\n%sroms",
                     base ? base : "");
            show_error(TITLE, msg);
            SDL_free(base);
            return 0;
        }
    }
    SDL_free(base);
    if (zip[0] != '\0') {
        const char* slash = strrchr(zip, '/');
        if (strrchr(zip, '\\') > slash) {
            slash = strrchr(zip, '\\');
        }
        snprintf(save_dir, len, "%.*s", slash != NULL ? (int)(slash - zip) : 1, slash != NULL ? zip : ".");
        if (cps3_load_romset(zip) != 0) {
            snprintf(msg, sizeof(msg), "Could not load the ROM set:\n%s\n\n%s", zip, cps3_romset_error);
            show_error(TITLE, msg);
            return 0;
        }
    } else {
        snprintf(save_dir, len, "%s", dir);
        if (cps3_load_rom(dir) != 0) {
            snprintf(msg, sizeof(msg), "Could not load the ROM files (bios.bin, cg.bin, user5.bin) from\n%s", dir);
            show_error(TITLE, msg);
            return 0;
        }
    }
    return 1;
}

/* ---- the picture: its shape (settings.ini SCREEN) and size in the window (SCALE) ----
 *
 * SQUARE shows the game's pixels square. 4:3 gives them the shape a 4:3 arcade monitor did: 384x224 filled its
 * screen, so a pixel is 7/9 as wide as it is tall.
 *   INTEGER  the height a whole multiple of the game's, as big as fits: lines stay sharp
 *   PERFECT  whole multiples both ways, so every pixel is the same; for 4:3 the nearest whole-number shape
 *            within 5% (3x4 at 1080p, 4x5 at 1440p, exactly 7x9 at 4K), or as INTEGER if none fits
 *   FIT      as big as the window allows
 * A size that isn't a whole multiple is drawn "sharp bilinear": scaled up by whole numbers (nearest) into
 * `big`, then smoothed to the size, so only the pixels' edges blend.
 */

enum { SHAPE_SQUARE, SHAPE_43 };
enum { SCALE_INTEGER, SCALE_PERFECT, SCALE_FIT, SCALE_AUTO };

static const char* const shape_names[] = { "SQUARE", "4:3" };
static const char* const scale_names[] = { "INTEGER", "PERFECT", "FIT", "AUTO" };
static int shape = SHAPE_SQUARE;
#ifdef SFN_PANDORY
static int scale_mode = SCALE_AUTO;     /* integer when the picture comes out big enough, else fit (GPU scaling) */
#else
static int scale_mode = SCALE_INTEGER;
#endif
static const char* scale_note = "";     /* for the log line */

/* the width of a w-pixel line n lines tall */
static s32 shaped_width(s32 w, s32 n) {
    return shape == SHAPE_43 ? (w * n * 7 + 4) / 9 : w * n;
}

/* where a w x h frame goes in an ow x oh window */
static void place(s32 w, s32 h, s32 ow, s32 oh, SDL_Rect* r) {
    s32 n, b;
    r->w = r->h = 0;
    if (scale_mode == SCALE_PERFECT && shape == SHAPE_43) {
        for (b = oh / h; b >= 1 && r->w == 0; b--) {
            s32 a = (b * 7 + 4) / 9;
            double err = (double)a * 9 / ((double)b * 7) - 1.0;
            if (a >= 1 && a * w <= ow && err <= 0.05 && err >= -0.05) {
                r->w = a * w;
                r->h = b * h;
            }
        }
    }
    if (r->w == 0 && scale_mode != SCALE_FIT) {
        for (n = oh / h; n >= 1 && shaped_width(w, n) > ow; n--) {
        }
        if (n >= 1) {
            r->w = shaped_width(w, n);
            r->h = n * h;
        }
        /* AUTO: a 1x picture that leaves most of the screen empty (384x224 on 640x480) is scaled to fit instead */
        if (scale_mode == SCALE_AUTO && (n < 1 || n * h * 100 < oh * 60)) {
            r->w = 0;
        }
    }
    if (r->w == 0) {        /* FIT, or a window smaller than the game */
        double aspect = (double)w * (shape == SHAPE_43 ? 7.0 / 9.0 : 1.0) / h;
        r->h = oh;
        r->w = (s32)(oh * aspect + 0.5);
        if (r->w > ow) {
            r->w = ow;
            r->h = (s32)(ow / aspect + 0.5);
        }
    }
    r->x = (ow - r->w) / 2;
    r->y = (oh - r->h) / 2;
}

static SDL_Texture* big;
static s32 big_w, big_h;

/* draws the w x h frame in `tex` into the window */
static void draw_picture(SDL_Renderer* ren, SDL_Texture* tex, s32 w, s32 h) {
    SDL_Rect src, dst;
    s32 ow, oh, px, py;
    src.x = 0;
    src.y = 0;
    src.w = w;
    src.h = h;
    SDL_GetRendererOutputSize(ren, &ow, &oh);
    place(w, h, ow, oh, &dst);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);
    if (dst.w % w == 0 && dst.h % h == 0) {
        SDL_RenderCopy(ren, tex, &src, &dst);       /* whole multiples: nearest is exact */
        return;
    }
    px = (dst.w + w - 1) / w;
    py = (dst.h + h - 1) / h;
    if (big == NULL || big_w != w * px || big_h != h * py) {
        if (big != NULL) {
            SDL_DestroyTexture(big);
        }
        big = make_texture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w * px, h * py, 1);
        big_w = w * px;
        big_h = h * py;
        if (big != NULL) {
            SDL_SetTextureScaleMode(big, SDL_ScaleModeLinear);
        }
    }
    if (big == NULL || SDL_SetRenderTarget(ren, big) != 0) {
        SDL_RenderCopy(ren, tex, &src, &dst);       /* no render targets: plain nearest */
        return;
    }
    SDL_RenderCopy(ren, tex, &src, NULL);
    SDL_SetRenderTarget(ren, NULL);
    SDL_RenderCopy(ren, big, NULL, &dst);
}

/* settings.ini, next to the EEPROM: the region, SCREEN and SCALE. The lines it lacks are added, as the 3DS adds
   them to its controls.ini */
static void load_settings(const char* dir) {
    char path[600];
    char line[256];
    int region = CPS3_REGION_BIOS;
    int found = 0, have_screen = 0, have_scale = 0, full = 0;
    FILE* f;
    snprintf(path, sizeof(path), "%s/settings.ini", dir);
    if ((f = fopen(path, "r")) != NULL) {
        while (fgets(line, sizeof(line), f) != NULL) {
            char* eq;
            char* key;
            line[strcspn(line, ";#\r\n")] = '\0';
            if ((eq = strchr(line, '=')) == NULL) {
                continue;
            }
            *eq = '\0';
            key = strtok(line, " \t");
            if (key != NULL && strcasecmp(key, "REGION") == 0) {
                region = cps3_region_find(eq + 1) >= 0 ? cps3_region_find(eq + 1) : CPS3_REGION_BIOS;
                found = 1;
            } else if (key != NULL && strcasecmp(key, "SCREEN") == 0) {
                char* v = strtok(eq + 1, " \t");
                have_screen = 1;
                shape = v != NULL && strcmp(v, "4:3") == 0 ? SHAPE_43 : SHAPE_SQUARE;
                v = strtok(NULL, " \t");
                full = shape == SHAPE_43 && v != NULL && strcasecmp(v, "FULL") == 0;   /* the 3DS's: as FIT */
            } else if (key != NULL && strcasecmp(key, "SCALE") == 0) {
                char* v = strtok(eq + 1, " \t");
                have_scale = 1;
                scale_mode = SCALE_INTEGER;
                if (v != NULL && strcasecmp(v, "PERFECT") == 0) {
                    scale_mode = SCALE_PERFECT;
                } else if (v != NULL && strcasecmp(v, "FIT") == 0) {
                    scale_mode = SCALE_FIT;
                } else if (v != NULL && strcasecmp(v, "AUTO") == 0) {
                    scale_mode = SCALE_AUTO;
                }
            }
        }
        fclose(f);
    }
    if (full && !have_scale) {
        scale_mode = SCALE_FIT;
    }
    if ((!found || !have_screen || !have_scale) && (f = fopen(path, "a")) != NULL) {
        fseek(f, 0, SEEK_END);
        if (ftell(f) == 0) {
            fputs("; " TITLE ": settings\n\n", f);
        }
        if (!found) {
            cps3_region_write(f, region);
        }
        if (!have_screen || !have_scale) {
            fputs("\n; SCREEN: SQUARE shows the game's pixels square. 4:3 gives them the shape a 4:3 arcade monitor did,\n"
                  "; so the picture is narrower.\n"
                  "; SCALE: INTEGER makes the height a whole multiple of the game's, so lines stay sharp. PERFECT makes\n"
                  "; every pixel the same size (with 4:3, a shape within 5% of it; exact on a 4K screen). FIT fills\n"
                  "; the window.\n",
                  f);
#ifdef SFN_PANDORY
            fputs("; AUTO (the default on the Pandory DX) is INTEGER when the picture comes out big enough (1280x720: 3x) and\n"
                  "; FIT when it would be small (640x480: fitted to the width).\n",
                  f);
#endif
        }
        if (!have_screen) {
            fprintf(f, "SCREEN = %s\n", shape_names[shape]);
        }
        if (!have_scale) {
            fprintf(f, "SCALE = %s\n", scale_names[scale_mode]);
        }
        fclose(f);
    }
    cps3_region_apply(region);
}

static void toggle_fullscreen(SDL_Window* win) {
    int full = (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
    SDL_SetWindowFullscreen(win, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
    SDL_ShowCursor(full ? SDL_ENABLE : SDL_DISABLE);
}

#ifdef SFN_PANDORY
static int prof_on, frameskip_on, exit_frames, frames_done, logged_display, skip_picture;
static int skipped;

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* every 120 frames: where a frame's time goes (the budget is 16.8 ms) */
static double vb_period_ms;
static unsigned vb_seq;     /* the refresh count the current picture is meant for */
static double draw_ms;      /* of the picture: the drawing alone (render_pool.c), the rest is upload + scale + present */
static int vb_irregular;    /* ticks that did not land exactly one refresh after the one before: a picture shown twice, or two ticks in one refresh */
static int vb_on, vb_missed;        /* following the panel's refresh; refreshes a picture was late for, since the last profile line */
static void prof_add(double game, double sound, double picture, double wait) {
    static double sg, ss, sp, sw, sd, since, worst, worst_game, worst_pic;
    static int n;
    if (n == 0) {
        since = now_ms();
    }
    if (game + sound + picture + wait > 100.0) {    /* a pause: not a frame */
        n = 0;
        sg = ss = sp = sw = sd = worst = 0;
        return;
    }
    sg += game;
    ss += sound;
    sp += picture;
    sw += wait;
    sd += draw_ms;
    if (game + picture > worst) {
        worst = game + picture;
        worst_game = game;
        worst_pic = picture;
    }
    if (++n == 120) {
        double dt = now_ms() - since;
        FILE* f = fopen("/proc/self/status", "r");
        char l[128];
        long rss = 0;
        while (f != NULL && fgets(l, sizeof(l), f) != NULL) {
            if (strncmp(l, "VmRSS:", 6) == 0) {
                rss = atol(l + 6);
            }
        }
        if (f != NULL) {
            fclose(f);
        }
        fprintf(stderr, "profile: %.1f fps | game %.1f sound %.1f picture %.1f = draw %.1f on %d threads (the sound runs inside it) + upload and present | wait %.1f ms a frame | worst frame %.1f ms (game %.1f, picture %.1f) | %d of 120 pictures skipped, %d refreshes missed, %d irregular steps | rss %ld kB\n",
                n * 1000.0 / dt, sg / n, ss / n, sp / n, sd / n, rpool_threads(), sw / n, worst, worst_game, worst_pic, skipped, vb_missed, vb_irregular, rss);
        n = 0;
        sg = ss = sp = sw = sd = worst = 0;
        skipped = 0;
        vb_missed = 0;
        vb_irregular = 0;
    }
}
#endif

int main(int argc, char** argv) {
    char dir[512];
    char path[600];
    SDL_Window* win;
    SDL_Renderer* ren;
    SDL_Texture* tex;
    Uint64 freq, next;
    s32 w = 384, h = 224;
    s32 running = 1;
    s32 n;
    SDL_DisplayMode desk;

#ifndef SFN_PANDORY
    host_divzero_install();      /* the Pandory build wraps the division helpers at link time (divzero_arm.c) */
#endif
    if (!load_game(argc > 1 ? argv[1] : NULL, dir, sizeof(dir))) {
        return 1;
    }
    load_settings(dir);
    snprintf(path, sizeof(path), "%s/eeprom.bin", dir);
    cps3_eeprom_load(path);

    /* the window in real pixels: with Windows' display scaling stretching it, no size would be a whole multiple */
#ifdef SDL_HINT_WINDOWS_DPI_AWARENESS
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    /* the window starts a whole multiple of the game's height, about 3/4 of the screen's */
    n = SDL_GetDesktopDisplayMode(0, &desk) == 0 ? desk.h * 3 / 4 / 224 : 3;
    if (n < 1) {
        n = 1;
    }
#ifdef SFN_PANDORY
    /* the cabinet's screen, whatever size it is (640x480; 1280x720 on a TV): one fullscreen window, no cursor */
#ifdef SFN_TEST
    {   /* scaling test: a window of an exact size (qemu's dummy video driver has its own fixed desktop size) */
        int tw = 0, th = 0;
        if (getenv("SFN_TEST_WINDOW") != NULL && sscanf(getenv("SFN_TEST_WINDOW"), "%dx%d", &tw, &th) == 2) {
            win = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, tw, th, 0);
        } else {
            win = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 480,
                                   SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
    }
#else
    win = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 640, 480,
                           SDL_WINDOW_FULLSCREEN_DESKTOP);
#endif
    SDL_ShowCursor(SDL_DISABLE);
    if (win == NULL) {
        fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return 1;
    }
    {
        const char* e = getenv("SFN_SCALE");        /* integer | fit | auto (stretch = fit) */
        if (e != NULL) {
            scale_mode = strcasecmp(e, "integer") == 0 ? SCALE_INTEGER : strcasecmp(e, "auto") == 0 ? SCALE_AUTO : SCALE_FIT;
        }
        e = getenv("SFN_SHAPE");                    /* square | 43 */
        if (e != NULL) {
            shape = strcmp(e, "43") == 0 || strcmp(e, "4:3") == 0 ? SHAPE_43 : SHAPE_SQUARE;
        }
    }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (ren == NULL) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    }
    if (ren == NULL) {                              /* qemu's dummy video driver has no accelerated renderer */
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (ren == NULL) {
        fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return 1;
    }
    {
        SDL_RendererInfo ri;
        if (SDL_GetRendererInfo(ren, &ri) == 0) {
            fprintf(stderr, "Renderer: %s%s\n", ri.name, (ri.flags & SDL_RENDERER_ACCELERATED) ? " (accelerated)" : "");
        }
    }
#else
    win = SDL_CreateWindow(TITLE, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, shaped_width(384, n), 224 * n,
                           SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE);
    if (ren == NULL) {
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    }
#endif
    tex = make_texture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, CPS3_VIDEO_MAX_W,
                       CPS3_VIDEO_MAX_H, 0);
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);

    open_pads();
    sound_open();
    cps3_boot();
    freq = SDL_GetPerformanceFrequency();
    next = SDL_GetPerformanceCounter();
#ifdef SFN_PANDORY
    pk_init(&keys_state);
    prof_on = getenv("SFN_PROFILE") != NULL && atoi(getenv("SFN_PROFILE")) != 0;
    frameskip_on = getenv("SFN_FRAMESKIP") == NULL || atoi(getenv("SFN_FRAMESKIP")) != 0;
    exit_frames = getenv("SFN_EXIT_FRAMES") != NULL ? atoi(getenv("SFN_EXIT_FRAMES")) : 0;
    fprintf(stderr, "frame skip: %s (1 in a row at most)\n", frameskip_on ? "on" : "off");
    {
        /* the picture is drawn in strips by several threads (render_pool.c); SFN_THREADS=1 draws on the game thread only */
        int want = SDL_GetCPUCount();
        if (want > 4) {
            want = 4;
        }
        if (getenv("SFN_THREADS") != NULL) {
            want = atoi(getenv("SFN_THREADS"));
        }
        want = rpool_start(want);
        {
            double period;
            if ((getenv("SFN_VBLANK") == NULL || atoi(getenv("SFN_VBLANK")) != 0) && vb_open(&period)) {
                vb_on = 1;
                vb_period_ms = period;
                vb_seq = vb_count();
                sound_per_frame = CPS3_SOUND_RATE * period / 1000.0;
                fprintf(stderr, "display: %.2f Hz refresh, the game follows it (arcade %.2f Hz; SFN_VBLANK=0: a timer paces)\n", 1000.0 / period,
                        FRAME_HZ);
            } else {
                fprintf(stderr, "display: a timer paces the game at %.2f Hz\n", FRAME_HZ);
            }
        }
        fprintf(stderr, "render threads: %d (%d CPUs; SFN_THREADS=1 draws on the game thread only)\n", want, SDL_GetCPUCount());
    }
    fprintf(stderr, "profile: %s\n", prof_on ? "on" : "off (set SFN_PROFILE=1 in the launcher)");
#endif
    while (running) {
#ifdef SFN_PANDORY
        double t0 = now_ms(), t1, t2, t3;
#endif
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE)) {
                running = 0;
            } else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F12) {
                save_bmp("frame.bmp", w, h);
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat &&
                       (e.key.keysym.sym == SDLK_F11 ||
                        (e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT) != 0))) {
                toggle_fullscreen(win);
            } else if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) {
                open_pads();
            }
        }
        read_inputs();
        cps3_run_frame();
#ifdef SFN_PANDORY
        t1 = now_ms();
#ifdef SFN_TEST
        {
            int v[8];
            sfn_test_probe(v);
            fprintf(stderr, "test: frame %d p1sw=%04x p2sw=%04x sys=%02x credit1=%d credit2=%d g_no=%d play=%d testflag=%d\n",
                    test_frame, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
            test_frame++;
        }
#endif
#endif
#ifdef SFN_PANDORY
        sound_ms = 0;
        if (skip_picture || rpool_threads() < 2) {
            sound_timed();              /* otherwise it runs while the other cores draw */
        }
        t2 = now_ms();
        if (skip_picture) {
            draw_ms = 0;
            skipped++;          /* the previous picture stays on screen; game, sound and input went on at full speed */
        } else
#endif
        {
#ifdef SFN_PANDORY
            if (rpool_threads() > 1) {
                rpool_render(&frame[0][0], CPS3_VIDEO_MAX_W, sound_timed);
            } else {
                cps3_video_render(&frame[0][0], CPS3_VIDEO_MAX_W);
            }
            draw_ms = now_ms() - t2;
#else
            sound_frame();
            cps3_video_render(&frame[0][0], CPS3_VIDEO_MAX_W);
#endif
            cps3_video_size(&w, &h);
#ifdef SFN_TEST
            compare_frame(w, h);
#endif
#ifdef SFN_PANDORY
            {
                /* only the picture (and one more row and column of the zeroed buffer, so no filter can see untouched texels):
                   the texture is 512x256, the picture 384x224 */
                SDL_Rect up;
                up.x = 0;
                up.y = 0;
                up.w = w + 1 < CPS3_VIDEO_MAX_W ? w + 1 : CPS3_VIDEO_MAX_W;
                up.h = h + 1 < CPS3_VIDEO_MAX_H ? h + 1 : CPS3_VIDEO_MAX_H;
                SDL_UpdateTexture(tex, &up, frame, CPS3_VIDEO_MAX_W * 4);
            }
#else
            SDL_UpdateTexture(tex, NULL, frame, CPS3_VIDEO_MAX_W * 4);
#endif
            draw_picture(ren, tex, w, h);
#ifdef SFN_TEST
            if (getenv("SFN_SHOT_WINDOW") != NULL && frames_done + 1 == exit_frames) {
                /* what the window shows (SDL_RenderReadPixels never works on the device: test builds only) */
                s32 ow, oh;
                SDL_Surface* ws;
                SDL_GetRendererOutputSize(ren, &ow, &oh);
                ws = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
                if (ws != NULL && SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, ws->pixels, ws->pitch) == 0) {
                    SDL_SaveBMP(ws, getenv("SFN_SHOT_WINDOW"));
                }
            }
#endif
            SDL_RenderPresent(ren);
        }
#ifdef SFN_PANDORY
        t3 = now_ms();
        if (!logged_display) {
            s32 ow, oh;
            SDL_Rect r;
            SDL_GetRendererOutputSize(ren, &ow, &oh);
            place(w, h, ow, oh, &r);
            if (r.w < w || r.h < h) {
                fprintf(stderr, "display: %dx%d, game %dx%d, not supported: the picture would shrink below native (shown fitted, %dx%d)\n",
                        ow, oh, w, h, r.w, r.h);
            } else if (r.w % w == 0 && r.h % h == 0) {
                fprintf(stderr, "display: %dx%d, game %dx%d, integer %dx (%dx%d)\n", ow, oh, w, h, r.w / w, r.w, r.h);
            } else {
                fprintf(stderr, "display: %dx%d, game %dx%d, fit %.2fx (%dx%d)\n", ow, oh, w, h, (double)r.h / h, r.w, r.h);
            }
            logged_display = 1;
        }
        if (quit_request) {
#ifdef SFN_TEST
            fprintf(stderr, "test: quit at frame %d\n", test_frame);
#endif
            running = 0;
        }
        if (++frames_done == exit_frames) {
            const char* shot = getenv("SFN_SHOT");
            if (shot != NULL) {
                save_bmp(shot, w, h);
            }
            running = 0;
        }
#endif

#ifdef SFN_PANDORY
        if (vb_on) {
            /* one game tick per refresh: wait for the refresh this picture is shown on. A tick that ends after it was
               missed that refresh (late) and the next picture is not drawn, so the next tick is short and catches up. */
            double wa = now_ms(), wait_ms;
            unsigned got;
            int late;
            vb_seq++;
            got = vb_wait_until(vb_seq);
            wait_ms = now_ms() - wa;
            if (got == 0xFFFFFFFFu) {
                vb_on = 0;
                sound_per_frame = CPS3_SOUND_RATE / CPS3_FRAME_HZ;
                next = SDL_GetPerformanceCounter();
                wait_ms = 0;
                late = 0;
            } else {
                late = (int)(got - vb_seq);
                if (late >= 12) {               /* a pause or a stall, not a late frame */
                    vb_seq = got;
                    late = 0;
                    next = SDL_GetPerformanceCounter();
                }
            }
            {
                static unsigned last_got;
                if (last_got != 0 && vb_on && got - last_got != 1 && late < 12) {
                    vb_irregular++;
                }
                last_got = got;
            }
            skip_picture = frameskip_on && !skip_picture && late >= 1;
            vb_missed += late > 0 ? late : 0;
            if (prof_on) {
                prof_add(t1 - t0, sound_ms, t3 - t2, wait_ms);
            }
            continue;
        }
#endif
        next += (Uint64)(freq / FRAME_HZ);
        {
            Uint64 now = SDL_GetPerformanceCounter();
#ifdef SFN_PANDORY
            double wait_ms = 0;
            /* more than half a frame late: the next picture is not drawn (never two in a row) */
            skip_picture = frameskip_on && !skip_picture && now > next + (Uint64)(freq / FRAME_HZ / 2);
            if (now < next) {
                wait_ms = (double)(next - now) * 1000.0 / (double)freq;
            }
            if (prof_on) {
                prof_add(t1 - t0, sound_ms, t3 - t2, wait_ms);
            }
#endif
            if (now < next) {
                SDL_Delay((u32)((next - now) * 1000 / freq));
            } else if (now > next + freq / 4) {
                next = now;     /* far behind: don't try to catch up */
            }
        }
    }
#ifdef SFN_PANDORY
    rpool_stop();
#ifdef SFN_TEST
    if (cmp_on > 0) {
        fprintf(stderr, "compare: %d frames drawn, %d different from the one-thread renderer\n", cmp_frames, cmp_bad);
    }
#endif
#endif
    if (audio_dev != 0) {
        SDL_CloseAudioDevice(audio_dev);
        SDL_FreeAudioStream(audio_conv);
    }
    if (big != NULL) {
        SDL_DestroyTexture(big);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
