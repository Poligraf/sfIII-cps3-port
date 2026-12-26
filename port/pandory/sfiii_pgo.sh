#!/bin/sh
# TRAINING run for the profile-guided build (port/pandory/pgo.sh): starts the counting build "sfiii_pgo" (slower than the real one), which
# writes what it did to /tmp/sfiii_gcov when it ends by itself after SFN_EXIT_FRAMES frames. NOT the game: do not play it, do not use it
# to judge speed. One thread, no frame skip, no refresh pacing, so every frame is drawn the same way and the counts are even.
# Same card layout as sfiii.sh; log: sfiii_pgo.log in the game folder.
BIN_NAME="sfiii_pgo"
GAME_DIR=""
for DIR in \
    "/media/usb0/pandory/sfiii" \
    "/media/sdcard/pandory/sfiii" \
    "/mnt/sdcard/pandory/sfiii" \
    "/media/mmcblk1p1/pandory/sfiii"
do
    if [ -x "${DIR}/${BIN_NAME}" ]; then GAME_DIR="$DIR"; break; fi
done
if [ -z "$GAME_DIR" ]; then echo "ERROR: Could not find ${BIN_NAME}" >&2; exit 1; fi
cd "$GAME_DIR" || exit 1
for GOV in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    echo performance > "$GOV" 2>/dev/null
done
LOG="${GAME_DIR}/sfiii_pgo.log"
rm -rf /tmp/sfiii_gcov; mkdir -p /tmp/sfiii_gcov
echo "governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)" > "$LOG"
echo "stack limit: $(ulimit -s), $(grep -E 'MemAvailable|MemFree' /proc/meminfo 2>/dev/null | head -1)" >> "$LOG"
if [ -f "${GAME_DIR}/roms/sfiiin.zip" ]; then
    echo "rom: ${GAME_DIR}/roms/sfiiin.zip" >> "$LOG"
else
    echo "rom: sfiiin.zip not found in ${GAME_DIR}/roms" >> "$LOG"
fi
# Sound (CLAUDE.md 8.1): the stock sound setup, then the stock card. SDL's "default" can be busy.
[ -x /usr/bin/av_config_hp.sh ] && /usr/bin/av_config_hp.sh --set-playback internal >/dev/null 2>&1
amixer cset name='Playback Path' 'HP' >/dev/null 2>&1
AUDIODEV=internal; export AUDIODEV
HOLD=""; for P in $(fuser /dev/snd/pcmC*p 2>/dev/null); do case "$P" in *[!0-9]*) continue;; esac; HOLD="$HOLD $P($(cat /proc/$P/comm 2>/dev/null))"; done   # BusyBox fuser: no -v
echo "audio: /tmp/alsa_device.cfg = $(cat /tmp/alsa_device.cfg 2>/dev/null), AUDIODEV=$AUDIODEV, card held by:${HOLD:- nobody}" >> "$LOG"
echo "volume: mixer at $(amixer cget name='Master Playback Volume' 2>/dev/null | sed -n 's/.*: values=//p')" >> "$LOG"
# SFN_EXIT_FRAMES ends the run by itself (the counts are written at a normal exit only: a stop by signal loses them).
HOME="$GAME_DIR" \
GCOV_PREFIX=/tmp/sfiii_gcov \
SFN_THREADS=1 SFN_FRAMESKIP=0 SFN_VBLANK=0 SFN_EXIT_FRAMES="${SFN_EXIT_FRAMES:-9000}" \
SFN_PROFILE=1 \
    ./"$BIN_NAME" roms/sfiiin.zip "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n); counts: $(find /tmp/sfiii_gcov -name '*.gcda' 2>/dev/null | wc -l) files" >> "$LOG"
unset BIN_NAME GAME_DIR DIR GOV LOG HOLD P
exit "$EXIT_CODE"
