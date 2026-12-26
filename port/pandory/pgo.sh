#!/bin/sh
# Profile-guided build of the Pandory DX port, trained on the cabinet itself (the Cortex-A7 runs the real fights).
#   sh port/pandory/pgo.sh gen             build the counting program: dist/pgo/sfiii-pgo.zip (push it with pdx, run sfiii_pgo.sh with a fight)
#   sh port/pandory/pgo.sh collect <tar>   unpack the counts the cabinet wrote (tar of /tmp/sfiii_gcov) into build/pgo-profile
#   sh build.sh --pgo build/pgo-profile    the final, optimised zip (build.sh does the clean build, the checks and the audit)
# Nothing of the game goes into the counts or the program; the counts are only how often each branch was taken.
set -e
SRC=$(cd "$(dirname "$0")/../.." && pwd); SDK=${SDK:-/opt/pandorydx}; cd "$SRC"
T=$SDK/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf
case "$1" in
gen)
    rm -rf build/pandory-pgo-gen
    cmake -S . -B build/pandory-pgo-gen -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/pandory/linaro_armhf.cmake -DSFN_PANDORY=ON -DSFN_PANDORY_SDK="$SDK" \
        -DSFN_PGO=generate -DCMAKE_BUILD_TYPE=Release >/dev/null
    cmake --build build/pandory-pgo-gen
    S=$(mktemp -d)/sfiii-pgo; mkdir -p $S/pandory/sfiii $S/roms_pandory/scripts
    cp build/pandory-pgo-gen/sfn $S/pandory/sfiii/sfiii_pgo; cp port/pandory/sfiii_pgo.sh $S/roms_pandory/scripts/
    chmod 755 $S/pandory/sfiii/sfiii_pgo $S/roms_pandory/scripts/sfiii_pgo.sh
    mkdir -p ../dist/pgo; rm -f ../dist/pgo/sfiii-pgo.zip; (cd "$(dirname $S)" && zip -q -r -X "$SRC/../dist/pgo/sfiii-pgo.zip" sfiii-pgo)
    echo "built ../dist/pgo/sfiii-pgo.zip (a counting build: never to be played or shipped)" ;;
collect)
    [ -f "$2" ] || { echo "usage: pgo.sh collect <tar of the counts>"; exit 2; }
    rm -rf build/pgo-raw build/pgo-profile; mkdir -p build/pgo-raw build/pgo-profile
    tar -xf "$2" -C build/pgo-raw
    # -fprofile-use finds a file by the object's name: one folder, the counts named after the source file
    find build/pgo-raw -name '*.gcda' -exec cp {} build/pgo-profile/ \;
    echo "counts for $(ls build/pgo-profile | wc -l) source files in build/pgo-profile" ;;
*) sed -n 2,6p "$0"; exit 2 ;;
esac
