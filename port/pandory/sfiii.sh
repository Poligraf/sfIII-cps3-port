#!/bin/sh
# Street Fighter III New Generation launcher for Pandory DX. Lives in <card>/roms_pandory/scripts/; the game is in
# <card>/pandory/sfiii/ with sfiiin.zip in its roms/ folder.
# Test build: writes sfiii.log in the game folder (an empty file named "nolog" there stops it) and logs the frame timing
# (SFN_PROFILE=1). Screen: SFN_SCALE=auto|integer|fit, SFN_SHAPE=square|43 (see README.txt).
BIN_NAME="sfiii"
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
if [ -e "${GAME_DIR}/nolog" ]; then LOG=/dev/null; else LOG="${GAME_DIR}/sfiii.log"; fi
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
# SFN_PROFILE=1 logs the frame timing every 120 frames; SFN_FRAMESKIP=0 turns the frame skip off; SFN_THREADS=1..4 sets how many threads draw
# the picture (not set here: the default is the number of cores, at most 4); SFN_VBLANK=0 paces with a timer instead of the panel's refresh.
HOME="$GAME_DIR" \
SFN_PROFILE=1 \
    ./"$BIN_NAME" roms/sfiiin.zip "$@" >> "$LOG" 2>&1
EXIT_CODE=$?
echo "${BIN_NAME} exit code: $EXIT_CODE (128 + n: killed by signal n)" >> "$LOG"
unset BIN_NAME GAME_DIR DIR GOV LOG HOLD P
exit "$EXIT_CODE"
