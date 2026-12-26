#!/bin/sh
# Scaling test: the ARM test build under qemu (device SDL, dummy video, software renderer) in a window of each size; the game's own
# frame is compared with what the window shows. 640x480 and 1280x720 every time; the bonus sizes as listed.
#   sh scaling_test.sh /path/to/sfiiin.zip
HERE=$(cd "$(dirname "$0")" && pwd); SRC=$(cd "$HERE/../../.." && pwd); PDX=${PDX:-/opt/pandorydx}
ROM=$1; [ -f "$ROM" ] || { echo "usage: $0 <sfiiin.zip>"; exit 2; }
BIN=$SRC/build/pandory-test/sfn; rc=0
run() {   # W H expect
    T=$(mktemp -d); ln -s "$ROM" "$T/sfiiin.zip"
    ( cd "$T" && SFN_TEST_WINDOW=$1x$2 SFN_EXIT_FRAMES=1900 SFN_FRAMESKIP=0 SFN_SHOT="$T/game.bmp" SFN_SHOT_WINDOW="$T/win.bmp" env ${4:-SFN_X=1} \
      SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/dev/null QEMU_LD_PREFIX=$PDX/ports/.sysroot \
      LD_LIBRARY_PATH=$PDX/libraries_from_pandoradx timeout 600 "$BIN" "$T/sfiiin.zip" > "$T/log" 2>&1 )
    echo "== $1x$2 (want $3) $4"
    python3 -I "$HERE/check_scaling.py" "$T/game.bmp" "$T/win.bmp" "$T/log" "$1" "$2" "$3" || { rc=1; tail -5 "$T/log"; }
    rm -rf "$T"
}
run 640 480 fit
run 1280 720 integer
run 1024 600 integer
run 384 224 integer
run 336 240 unsupported
run 640 480 integer "SFN_SCALE=integer"
exit $rc
