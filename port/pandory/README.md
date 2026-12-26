# Street Fighter III New Generation on the Pandory DX

The `pandorydx` branch of this repository adds a Pandory DX (RK3128, Cortex-A7, 256 MB, SDL 2.0.7) build of the SDL front end
(`port/sdl/main_sdl.c`, under `SFN_PANDORY`). Everything for the device is in `port/pandory/`; the front end has `#ifdef SFN_PANDORY`
edits only. Upstream: <https://github.com/gibletto/sfIII-cps3-port> (AGPL-3.0). You need your own `sfiiin.zip` (MAME, non-merged).

## Build (Linux, Linaro GCC 6.3.1 from the Pandory toolchain checkout)

    sh port/pandory/build.sh --sdk /opt/pandorydx --out /some/folder

or by hand:

    cmake -S . -B build/pandory -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/pandory/linaro_armhf.cmake -DSFN_PANDORY=ON \
          -DSFN_PANDORY_SDK=/opt/pandorydx -DCMAKE_BUILD_TYPE=Release
    cmake --build build/pandory

Needs `/opt/pandorydx/ports/.cache/inc207/SDL2` (SDL 2.0.7 headers) and `.../zlib-inc` (zlib.h, zconf.h), or give
`-DSFN_SDL2_INCLUDE=` / `-DSFN_ZLIB_INCLUDE=`. It links against the device's `libSDL2-2.0.so.0` and `libz.so.1` from
`libraries_from_pandoradx`.

What differs from the 3DS/PC builds, and why:

* `-march=armv7-a -mtune=cortex-a7` (not `-mcpu=cortex-a7`): no hardware divide, so the game's divisions go through `__aeabi_idiv`
  and `port/sys/divzero_arm.c` (linked with `--wrap`) makes `x/0` and `x%0` return 0 as the arcade's compiler did. A Cortex-A7 `sdiv`
  gives `x%0 = x`.
* `-fno-common`: `cps3_hw.c` defines symbols at offsets of tentative definitions.
* `-std=gnu11`: GCC 6.3 has no `gnu17`. `__FILE_NAME__` (GCC 12) is defined as `__FILE__` in `host_null.h` for older compilers.
* SDL 2.0.7 has no per-texture filter: the filter is the render-scale hint at texture creation (`make_texture`).

## Controls (cabinet)

P1 arrows, A B C = LP MP HP, D E F = LK MK HK, `1` Start, `I` coin. P2 PageUp/PageDown/Home/End, K L M = punches, N O P = kicks, `2`
Start, `9` coin. Start also puts in a coin. Hold Start + button 1 = test menu, + button 2 = service coin, + button 4 = quit.
The mapping is `port/pandory/pandory_keys.h` (pure functions).

## Speed: threads and GPU

The game is the decompiled arcade program, so its picture is drawn by the CPU (`port/cps3/cps3_video.c`), and the Mali-400 only scales and shows
it (SDL's GLES2 renderer, one 384x224 texture). The drawing is cut into strips of 16 rows that do not depend on each other; `render_pool.c` lets up to
4 threads take strips (the game thread too) while the game thread's own sound work runs beside them. The pixels are the same as the one-thread
renderer's (tests above). Game logic stays on one thread: it is the arcade's cooperative program. The sprite blending cannot go to the GPU as it is:
the arcade ORs alpha bits into the colour *index* buffer, which needs a read of what is already drawn, and a Mali-400 (GLES2, no framebuffer fetch) cannot.

## Pacing (locked to the panel) and PGO

The device's SDL puts a picture up without waiting for the refresh and the panel is 59.52 Hz (the arcade is 59.60), so a timer-paced game loses or
repeats a picture every few seconds while its fps log says 60. `vblank.c` waits on the kernel's refresh counter (DRM_IOCTL_WAIT_VBLANK, no DRM
master needed): one game tick per refresh, absolute targets, so a slow frame is paid back by the slack of the next ones; a tick that ends a whole
refresh late leaves the next picture undrawn. The sound is made at the panel's rate. The profile line counts `refreshes missed` and `irregular steps`
(a refresh that did not get exactly one new tick). `SFN_VBLANK=0` goes back to the timer; without `/dev/dri/card0` (qemu) the timer paces.

The shipped binary is profile-guided, trained on the cabinet: `sh port/pandory/pgo.sh gen` builds the counting program (`dist/pgo/sfiii-pgo.zip`: binary
`sfiii_pgo` and launcher `sfiii_pgo.sh`, one thread, no skip, ends itself after 9000 frames and writes the counts to `/tmp/sfiii_gcov`); play a match with it
(`pdx test sfiii_pgo.sh <dir> <steps>`), tar and pull `/tmp/sfiii_gcov`, `sh port/pandory/pgo.sh collect <tar>`, then
`sh port/pandory/build.sh --pgo build/pgo-profile`. Measured on the cabinet, same fight: picture 12.0 -> 9.1 ms. The profile only decides how code is laid out
and inlined: `SFN_TEST` builds and the qemu comparison (same picture, byte for byte) show the output does not change. The assembler `coro_swap` is built
without counters (they break the stack switch).

## Tests

* `sh port/pandory/tests/keys_test.sh` : the key logic (every button, the Start filter, the shortcuts) and 8 mutants that must fail.
* `sh port/pandory/tests/scaling_host.sh` : the picture scaling in a host-native build at 640x480, 1280x720 and the bonus sizes, and 3 mutants. No ROM.
* `sh port/pandory/tests/buttons_test.sh <sfiiin.zip>` : every cabinet button through the game's own input words (ARM test build under qemu with the
  device's SDL); needs `-DSFN_PANDORY_TEST=ON` in `build/pandory-test`; `tests/build_mutants.sh` builds the mutants that must fail.
* `sh port/pandory/tests/video_fuzz.sh [--quick]` : the picture drawn in strips on 1 to 4 threads against the upstream one-thread renderer
  (`tests/video_ref.c`, a copy of upstream's `cps3_video.c` taken at 5117dc4) on random video memory (qemu, device SDL), and 7 mutants that must fail. No ROM.
  In the ARM test build `SFN_TEST_COMPARE=1` does the same on every drawn frame of the real game (5200 frames of title, character select and a fight: 0 different).
* `tests/scaling_test.sh <sfiiin.zip>` : the same scaling check on the real ARM build under qemu (software renderer of SDL 2.0.7: block
  exactness is only checked host-side, SDL 2.0.7's software stretch is uneven by a pixel).

## Switches

`SFN_PROFILE=1` (frame timing), `SFN_FRAMESKIP=0`, `SFN_THREADS=1..4` (threads that draw the picture; default: the CPU count, at most 4), `SFN_VBLANK=0` (a timer paces instead of the panel's refresh), `SFN_SCALE=auto|integer|fit`, `SFN_SHAPE=square|43`; `settings.ini`: `REGION`, `SCREEN`, `SCALE`.
