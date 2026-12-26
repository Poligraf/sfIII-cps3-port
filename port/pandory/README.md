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

## Tests

* `sh port/pandory/tests/keys_test.sh` : the key logic (every button, the Start filter, the shortcuts) and 8 mutants that must fail.
* `sh port/pandory/tests/scaling_host.sh` : the picture scaling in a host-native build at 640x480, 1280x720 and the bonus sizes, and 3 mutants. No ROM.
* `sh port/pandory/tests/buttons_test.sh <sfiiin.zip>` : every cabinet button through the game's own input words (ARM test build under qemu with the
  device's SDL); needs `-DSFN_PANDORY_TEST=ON` in `build/pandory-test`; `tests/build_mutants.sh` builds the mutants that must fail.
* `tests/scaling_test.sh <sfiiin.zip>` : the same scaling check on the real ARM build under qemu (software renderer of SDL 2.0.7: block
  exactness is only checked host-side, SDL 2.0.7's software stretch is uneven by a pixel).

## Switches

`SFN_PROFILE=1` (frame timing), `SFN_FRAMESKIP=0`, `SFN_SCALE=auto|integer|fit`, `SFN_SHAPE=square|43`; `settings.ini`: `REGION`, `SCREEN`, `SCALE`.
