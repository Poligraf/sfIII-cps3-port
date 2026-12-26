#!/bin/sh
# Builds the mutant test binaries for buttons_test.sh (a modified pandory_keys.h placed first on the include path):
#   build/pandory-mut-b_kick   P1 B mapped to a kick (the SDLPoP kind of bug: a button doing something else)
#   build/pandory-mut-d_off    P1 D unmapped
#   build/pandory-mut-p2_swap  P2 L and M swapped
# then:  MUTANT_BIN="build/pandory-mut-b_kick/sfn build/pandory-mut-d_off/sfn build/pandory-mut-p2_swap/sfn" sh tests/buttons_test.sh <rom.zip>
SRC=$(cd "$(dirname "$0")/../../.." && pwd); cd "$SRC" || exit 1
mk() {
    O=$SRC/build/overlay-$1; mkdir -p "$O"; sed "$2" port/pandory/pandory_keys.h > "$O/pandory_keys.h"
    cmp -s port/pandory/pandory_keys.h "$O/pandory_keys.h" && { echo "$1: sed changed nothing"; exit 1; }
    CFLAGS="-iquote $O" cmake -S . -B "build/pandory-mut-$1" -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/pandory/linaro_armhf.cmake -DSFN_PANDORY=ON \
          -DSFN_PANDORY_TEST=ON -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER_LAUNCHER=ccache >/dev/null &&
    cmake --build "build/pandory-mut-$1" 2>&1 | tail -1
    strings "build/pandory-mut-$1/sfn" >/dev/null
}
mk b_kick  's/{ PK_SC_B, PK_MP }/{ PK_SC_B, PK_LK }/'
mk d_off   's/{ PK_SC_D, PK_LK }, { PK_SC_E/{ 0, 0 }, { PK_SC_E/'
mk p2_swap 's/{ PK_SC_L, PK_MP }, { PK_SC_M, PK_HP }/{ PK_SC_L, PK_HP }, { PK_SC_M, PK_MP }/'
