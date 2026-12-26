#!/bin/sh
# Scaling test, host-native (needs no ROM):  sh scaling_host.sh        the cases, then the mutants (each must make a case FAIL)
# 640x480 and 1280x720 every time, the bonus sizes as listed.
HERE=$(cd "$(dirname "$0")" && pwd); SRC=$(cd "$HERE/../../.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
build() {   # <front end source> <output>
    sed "s|\"../../sdl/main_sdl.c\"|\"$1\"|" "$HERE/scaling_host.c" > "$T/use.c"
    cc -O1 -Wall -Wno-unused -DSFN_PANDORY=1 -DSFN_TEST=1 -DHOST_PORT=1 -I"$SRC/port/include" -I"$SRC/games/sfn/include" -I"$SRC/port/pandory" \
       $(sdl2-config --cflags) "$T/use.c" -o "$2" $(sdl2-config --libs) -lz -lm 2>"$T/cc.err" || { cat "$T/cc.err"; exit 1; }
}
run() {   # <binary> W H expect [ENV=VALUE] [ENV=VALUE]
    mkdir -p "$T/run"; rm -f "$T/run"/*; : > "$T/run/x.zip"
    ( cd "$T/run" && SFN_TEST_WINDOW=$2x$3 SFN_EXIT_FRAMES=3 SFN_FRAMESKIP=0 SFN_SHOT="$T/run/game.bmp" SFN_SHOT_WINDOW="$T/run/win.bmp" \
      env ${5:+$5} ${6:+$6} SDL_VIDEODRIVER=offscreen SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy "$1" "$T/run/x.zip" > "$T/run/log" 2>&1 )
    echo "== $2x$3 (want $4) $5"
    python3 -I "$HERE/check_scaling.py" "$T/run/game.bmp" "$T/run/win.bmp" "$T/run/log" "$2" "$3" "$4"
}
cases() {   # <binary>: number of failing cases
    n=0
    run "$1" 640 480 fit "" SFN_TEST_PATTERN=1 || n=$((n+1))
    run "$1" 1280 720 integer || n=$((n+1))
    run "$1" 1024 600 integer || n=$((n+1))
    run "$1" 384 224 integer || n=$((n+1))
    run "$1" 336 240 unsupported "" SFN_TEST_PATTERN=1 || n=$((n+1))
    run "$1" 640 480 integer SFN_SCALE=integer || n=$((n+1))
    run "$1" 1280 720 fit SFN_SCALE=fit SFN_TEST_PATTERN=1 || n=$((n+1))
    return $n
}
build "$SRC/port/sdl/main_sdl.c" "$T/real"
cases "$T/real"; bad=$?
echo "real build: $bad failing cases"
rc=0; [ "$bad" = 0 ] || rc=1
for m in 's/oh \* 60)/oh * 20)/' 's|r->x = (ow - r->w) / 2;|r->x = (ow - r->w) / 3;|' 's/for (n = oh \/ h; n >= 1 \&\& shaped_width(w, n) > ow; n--)/for (n = oh \/ h - 1; n >= 1 \&\& shaped_width(w, n) > ow; n--)/'; do
    sed "$m" "$SRC/port/sdl/main_sdl.c" > "$T/mut_main.c"
    cmp -s "$T/mut_main.c" "$SRC/port/sdl/main_sdl.c" && { echo "MUTANT sed changed nothing: $m"; rc=1; continue; }
    build "$T/mut_main.c" "$T/mut"
    cases "$T/mut" >/dev/null 2>&1; k=$?
    if [ "$k" = 0 ]; then echo "MUTANT SURVIVED: $m"; rc=1; else echo "mutant caught ($k cases fail): $m"; fi
done
exit $rc
