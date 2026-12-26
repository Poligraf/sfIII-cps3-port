#!/bin/sh
# run_once.sh <sfn test binary> <rom zip> <key script> <out log>: one qemu run (device SDL, dummy drivers)
PDX=${PDX:-/opt/pandorydx}
D=$(mktemp -d); ln -s "$2" "$D/sfiiin.zip"; cd "$D" || exit 1
SFN_TEST_KEYS="$3" SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=disk SDL_DISKAUDIOFILE=/dev/null \
  QEMU_LD_PREFIX=$PDX/ports/.sysroot LD_LIBRARY_PATH=$PDX/libraries_from_pandoradx SFN_FRAMESKIP=${SFN_FRAMESKIP:-1} \
  timeout 900 "$1" "$D/sfiiin.zip" > "$4" 2>&1
echo "exit code: $?" >> "$4"
cd /; rm -rf "$D"
