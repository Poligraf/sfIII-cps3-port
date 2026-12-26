#!/bin/sh
# video_fuzz.sh [--quick]: the strip renderer on 1..4 threads against the upstream renderer on random video memory (qemu, the
# device's SDL), then mutants of the renderer that must each fail. Needs the Linaro toolchain checkout (PDX, default /opt/pandorydx).
PDX=${PDX:-/opt/pandorydx}; SRC=$(cd "$(dirname "$0")/../../.." && pwd); T=$PDX/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf
O=$(mktemp -d); trap 'rm -rf "$O"' EXIT
CASES=120; [ "$1" = "--quick" ] && CASES=30
PH=$SRC/port/pandory
build() {   # build <exe> <cps3_video.c> <render_pool.c>
    $T-gcc -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fno-common -O2 -std=gnu11 -fwrapv -fno-strict-aliasing -fsigned-char \
        -I$PDX/ports/.cache/inc207/SDL2 -I$SRC/port/include -I$SRC/games/sfn/include -I$PH \
        -Dcps3_video_render=ref_cps3_video_render -Dcps3_video_size=ref_cps3_video_size -c $PH/tests/video_ref.c -o $O/ref.o || return 1
    $T-gcc -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -fno-common -O2 -std=gnu11 -fwrapv -fno-strict-aliasing -fsigned-char \
        -I$PDX/ports/.cache/inc207/SDL2 -I$SRC/port/include -I$SRC/games/sfn/include -I$PH \
        $2 $3 $PH/tests/video_fuzz.c $O/ref.o -o "$1" -Wl,-rpath-link,$PDX/libraries_from_pandoradx -Wl,--allow-shlib-undefined \
        $PDX/libraries_from_pandoradx/libSDL2-2.0.so.0 -lm -lpthread -ldl
}
run() {
    QEMU_LD_PREFIX=$PDX/ports/.sysroot LD_LIBRARY_PATH=$PDX/libraries_from_pandoradx SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy \
        timeout 600 "$1" $CASES "$2"
}
V=$SRC/port/cps3/cps3_video.c; P=$PH/render_pool.c
build $O/real $V $P || { echo "build failed"; exit 1; }
for t in 1 2 3 4; do run $O/real $t > $O/real$t.out 2>&1 || { cat $O/real$t.out; echo "FAIL: real renderer, $t threads"; exit 1; }; tail -1 $O/real$t.out; done
# mutants: each breaks one thing the threads rely on
mutant() {  # mutant <name> <file: V or P> <sed expression>
    if [ "$2" = V ]; then sed "$3" $V > $O/m_$1.c; MV=$O/m_$1.c; MP=$P; else sed "$3" $P > $O/m_$1.c; MV=$V; MP=$O/m_$1.c; fi
    cmp -s $O/m_$1.c $([ "$2" = V ] && echo $V || echo $P) && { echo "MUTANT $1 is the same as the original: the sed matched nothing"; MISS=1; return; }
    build $O/mut_$1 $MV $MP -I$SRC/port/cps3 2>$O/b_$1.err || { echo "MUTANT $1 did not build"; head -3 $O/b_$1.err; MISS=1; return; }
    if run $O/mut_$1 4 > $O/mut_$1.out 2>&1; then echo "MUTANT SURVIVED: $1"; MISS=1; else echo "mutant caught: $1 ($(grep -m1 FAIL $O/mut_$1.out | cut -c1-70))"; fi
}
MISS=0
mutant strip_overlap V 's/c.b = c.t + CPS3_VIDEO_STRIP - 1;/c.b = c.t + CPS3_VIDEO_STRIP;/'
mutant strip_gap V 's/c.b = c.t + CPS3_VIDEO_STRIP - 1;/c.b = c.t + CPS3_VIDEO_STRIP - 2;/'
mutant fg_last_row V 's/draw_fg_layer(fr.frame, fr.pitch, y0, y1);/draw_fg_layer(fr.frame, fr.pitch, y0, y1 - 1);/'
mutant fused_always V 's/return fr.identity;/return 1;/'
mutant resolve_last_row V 's/^        y1 = fr.h;/        y1 = fr.h - 1;/'
mutant resolve_short P 's/begin_phase(PH_RESOLVE, nr);/begin_phase(PH_RESOLVE, nr - 1);/'
mutant skip_last_strip P 's/begin_phase(PH_BOTH, nd);/begin_phase(PH_BOTH, nd - 1);/'
[ $MISS = 0 ] && echo "video fuzz ok: identical on 1-4 threads, 7/7 mutants caught" || { echo "video fuzz: PROBLEM (see above)"; exit 1; }
