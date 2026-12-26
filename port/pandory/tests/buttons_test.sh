#!/bin/sh
# Button test (playbook 8.7): every cabinet button is pushed through the game's own input path (the real ARM test build under qemu
# with the device's SDL) and the game's own input words are checked. Then the mutants (reported bug back in, one button unmapped)
# must FAIL. Needs a ROM:   sh buttons_test.sh /path/to/sfiiin.zip   (about 1 minute a run)
# Build the test binary first: cmake -S . -B build/pandory-test -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/pandory/linaro_armhf.cmake \
#                                    -DSFN_PANDORY=ON -DSFN_PANDORY_TEST=ON && cmake --build build/pandory-test
HERE=$(cd "$(dirname "$0")" && pwd); SRC=$(cd "$HERE/../../.." && pwd)
ROM=$1; [ -f "$ROM" ] || { echo "usage: $0 <sfiiin.zip>"; exit 2; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
bin() { echo "$SRC/build/$1/sfn"; }
one() {   # <binary> <quit player> <tag>
    python3 -I "$HERE/gen_keys.py" "$2" > "$T/plan-$3.json" || return 1
    KEYS=$(python3 -I -c "import json,sys;print(json.load(open(sys.argv[1]))['script'])" "$T/plan-$3.json")
    sh "$HERE/run_once.sh" "$1" "$ROM" "$KEYS" "$T/log-$3.txt"
    python3 -I "$HERE/check_buttons.py" "$T/plan-$3.json" "$T/log-$3.txt"
}
rc=0
echo "== real build, quit with player 2's keys"; one "$(bin pandory-test)" p2 real2 || rc=1
echo "== real build, quit with player 1's keys"; one "$(bin pandory-test)" p1 real1 || rc=1
[ -n "$MUTANT_BIN" ] && for mb in $MUTANT_BIN; do
    echo "== mutant $mb (must FAIL)"
    if one "$mb" p2 mut >"$T/mut.out" 2>&1; then echo "MUTANT SURVIVED: $mb"; rc=1; else echo "caught: $(grep -c FAIL "$T/mut.out") FAIL lines"; fi
done
exit $rc
