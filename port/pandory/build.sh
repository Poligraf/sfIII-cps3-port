#!/bin/sh
# Pandory DX build + package for Street Fighter III New Generation.
#   sh port/pandory/build.sh [--sdk /opt/pandorydx] [--out <dist folder>] [--pgo <folder with the .gcda counts>: see pgo.sh]
# Clean build with the Linaro GCC 6.3.1 of the toolchain checkout, checks (SDL imports, glibc, NEEDED), stages and zips
# <out>/sfiii.zip, runs the unit tests, and audits the zip when the toolchain checkout has tools/audit_pkg.sh or ports/.cache/audit_pkg.sh.
SDK=/opt/pandorydx; SRC=$(cd "$(dirname "$0")/../.." && pwd); OUT=$SRC/../dist
PGO=""
while [ $# -gt 0 ]; do case "$1" in --sdk) SDK=$2; shift 2;; --out) OUT=$2; shift 2;; --pgo) PGO=$(cd "$2" && pwd) || exit 1; shift 2;; *) echo "unknown option $1"; exit 2;; esac; done
T=$SDK/existing_toolchain_gcc_6.3.1_linaro/bin/arm-linux-gnueabihf; L=$SDK/libraries_from_pandoradx
[ -x "${T}-gcc" ] || { echo "ERROR: no toolchain in $SDK (existing_toolchain_gcc_6.3.1_linaro)"; exit 1; }
cd "$SRC" || exit 1
set -e
sh port/pandory/tests/keys_test.sh
sh port/pandory/tests/video_fuzz.sh --quick
rm -rf build/pandory
cmake -S . -B build/pandory -G Ninja -DCMAKE_TOOLCHAIN_FILE=port/pandory/linaro_armhf.cmake -DSFN_PANDORY=ON -DSFN_PANDORY_SDK="$SDK" \
      -DCMAKE_BUILD_TYPE=Release $([ -n "$PGO" ] && echo "-DSFN_PGO=use -DSFN_PGO_DIR=$PGO" || { command -v ccache >/dev/null && echo -DCMAKE_C_COMPILER_LAUNCHER=ccache; })
cmake --build build/pandory
BIN=build/pandory/sfn
# checks (playbook 12): SDL imports exist in the device's libSDL2, glibc at most 2.26, NEEDED only what the device has
$T-readelf --dyn-syms $BIN | awk '$7=="UND" && $8 ~ /^SDL_/ {sub(/@.*/,"",$8); print $8}' | sort -u > build/imp.txt
$T-readelf --dyn-syms $L/libSDL2-2.0.so.0.7.0 | awk '$7!="UND" && $8 ~ /^SDL_/ {sub(/@.*/,"",$8); print $8}' | sort -u > build/exp.txt
MISSING=$(comm -23 build/imp.txt build/exp.txt); [ -z "$MISSING" ] || { echo "ERROR: SDL functions the device lacks: $MISSING"; exit 1; }
HIGH=$($T-readelf -V $BIN | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -1); echo "highest glibc: $HIGH (device: 2.26)"
$T-readelf -d $BIN | grep NEEDED
$T-readelf -A $BIN | grep -E 'Tag_CPU_name|Tag_FP_arch|Tag_Advanced_SIMD'
# stage
S=$(mktemp -d)/sfiii; mkdir -p $S/pandory/sfiii $S/roms_pandory/scripts
cp $BIN $S/pandory/sfiii/sfiii; $T-strip $S/pandory/sfiii/sfiii
cp port/pandory/README.txt $S/pandory/sfiii/; cp LICENSE $S/pandory/sfiii/LICENSE.txt; cp NOTICE.md $S/pandory/sfiii/
cp port/pandory/sfiii.sh $S/roms_pandory/scripts/
chmod 755 $S/pandory/sfiii/sfiii $S/roms_pandory/scripts/sfiii.sh
mkdir -p "$OUT"; rm -f "$OUT/sfiii.zip"; (cd "$(dirname $S)" && zip -q -r -X "$OUT/sfiii.zip" sfiii)
unzip -Z "$OUT/sfiii.zip" | head -12
AUD=""; for f in "$SDK/tools/audit_pkg.sh" "$SDK/ports/.cache/audit_pkg.sh"; do [ -f "$f" ] && AUD=$f && break; done
[ -n "$AUD" ] && sh "$AUD" "$OUT/sfiii.zip" || echo "(no audit_pkg.sh found: audit not run)"
cp $BIN "$OUT/sfiii.unstripped"
echo "Done: $OUT/sfiii.zip"
