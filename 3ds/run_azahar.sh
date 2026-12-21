#!/bin/sh
# run_azahar.sh - Linux port of the core of 3ds/run_azahar.ps1 (flatpak Azahar).
# Usage (repo root): PM_ROW=<row> sh 3ds/run_azahar.sh [-x 3dsx] [-d "switches"] [-t secs] [-u regex] [-o outlog] [-c n] [-F] [-A raw] [-S pct]
#   -x 3dsx or cxi to run (default build3ds/pm_3ds.3dsx)   -d game switches (debug3ds.txt)
#   -t timeout in seconds (default 60)               -u stop when a log line matches this regex
#   -o copy of the game log (default build3ds/last_log.txt)
#   -c n  stop when -u matched n times (default 1)
#   -F    fast: Azahar frame_limit=1000, vsync off. Saves qt-config.ini first and restores it at the end (also on Ctrl-C).
#   -A raw  record Azahar's sound output to raw (s16le stereo 44.1 kHz, absolute path): the ttyd-3ds disk sink
#           (docs/PORT_3DS_AUDIO.md). Sets output_type=4 and the SDL disk driver envs; emulation held at -S percent.
#   -S pct  frame limit for -A (default 34)
# Same rules as the .ps1: 8 starts per row (3ds/logs/test_budget.csv, PM_BUDGET overrides), kill only this run's Azahar, stop on
# [CRASH] or 10 s of log silence.
# AZSLOT: at most 3 Azahar instances at once (3ds/tools/az_slot.sh, PM_AZ_SLOTS). The start takes a free slot first (it waits, with
# a status line, when all are busy). Slot k has its own Azahar config, data (sdmc, nand) and cache under
# ~/.var/app/org.azahar_emu.Azahar/pm_slots/slot<k>, so two instances never write the same file. The user's own Azahar folders are
# only read (the config is copied into the slot at each start, nand, sysdata and firmware once per slot).
# -u is a PCRE (grep -P) like the .NET regex of the scenarios (\d, \b). Not ported: -Turbo, -Capture, -Gdb, -Smoke, cached reruns, the tour size check.
set -u
[ -n "${PM_PCWRAP:-}" ] || { . "$(dirname "$0")/tools/cpu_pool.sh"; pc_wrap "$0" "$@"; } # PCWRAP: low priority (cpu_pool.sh)
cd "$(dirname "$0")/.."
sh 3ds/tools/disk_guard.sh || exit $? # DISKGC: free space check first (cleanup below 40 GB, stop below 15 GB)
X=build3ds/pm_3ds.3dsx; D=""; T=60; U=""; O=build3ds/last_log.txt; C=1; FAST=0; A=""; S=34
while [ $# -gt 0 ]; do case "$1" in
    -F) FAST=1; shift; continue ;;
    -x) X=$2;; -d) D=$2;; -t) T=$2;; -u) U=$2;; -o) O=$2;; -c) C=$2;; -A) A=$2;; -S) S=$2;;
    *) echo "bad arg $1"; exit 2;; esac; shift 2; done
APP=org.azahar_emu.Azahar
ROW=${PM_ROW:-adhoc}; MAX=${PM_BUDGET:-8}; [ "$ROW" = adhoc ] && MAX=12
B=$(sh 3ds/tools/store_path.sh test_budget.csv); touch "$B" # PIPE4 B: build3ds/store of the main folder
. 3ds/tools/az_slot.sh
. 3ds/tools/cpu_pool.sh
AZ_INST=""; PID=""
azah_stop() { # kills this run's Azahar only: its flatpak instance (found by azah_find) and the launcher tree
    [ -n "$AZ_INST" ] && flatpak kill "$AZ_INST" >/dev/null 2>&1
    [ -n "$PID" ] && { pkill -TERM -P "$PID" 2>/dev/null; kill "$PID" 2>/dev/null; }
    AZ_INST=""; rm -f "$SR/inst"
}
azah_find() { # $1 the slot's XDG_DATA_HOME: the instance id whose environment has it (only this slot's Azahar)
    flatpak ps --columns=instance,application,pid 2>/dev/null | awk -v a="$APP" '$2==a && $3>0 {print $1, $3}' | while read -r inst pid; do
        # pid 0 (instance still starting) has no /proc entry: skipped, and the 2>/dev/null covers the < redirect too
        if { tr '\0' '\n' < "/proc/$pid/environ"; } 2>/dev/null | grep -qx "XDG_DATA_HOME=$1"; then echo "$inst"; break; fi
    done
}
echo "Azahar slot: waiting for a free slot (max ${PM_AZ_SLOTS:-3}, env PM_AZSLOT_DIR)" >&2
azslot_take || { echo "LOCK TIMEOUT"; exit 3; }
pc_take 2 || { echo "CPU POOL: no cores taken"; azslot_release; exit 3; } # CPUPOOL: an Azahar slot takes 2 cores of the shared cap (cpu_pool.sh)
SR=$HOME/.var/app/$APP/pm_slots/slot$AZ_SLOT
mkdir -p "$SR/data/azahar-emu" "$SR/config/azahar-emu" "$SR/cache" "$SR/state"
# The first start of a slot copies the user's Azahar data (nand, sysdata, firmware), not the sdmc folder.
if [ ! -f "$SR/init.ok" ] && [ -d "$HOME/.var/app/$APP/data/azahar-emu" ]; then
    (cd "$HOME/.var/app/$APP/data/azahar-emu" && tar cf - --exclude=./sdmc .) | (cd "$SR/data/azahar-emu" && tar xf -)
    touch "$SR/init.ok"
fi
# A run of a killed script can leave its Azahar running in this slot: stop it before this start (the slot is ours now).
if [ -f "$SR/inst" ]; then
    old=$(cat "$SR/inst")
    if flatpak ps --columns=instance 2>/dev/null | grep -qx "$old"; then flatpak kill "$old" >/dev/null 2>&1; echo "slot $AZ_SLOT: stopped the Azahar of a killed run ($old)"; fi
    rm -f "$SR/inst"
fi
azslot_reap || { echo "slot $AZ_SLOT busy: start refused (its sdmc is shared with a running Azahar)"; azslot_release; exit 8; } # TOOLDET10: the slot's sdmc is ours only with no Azahar of it left (a run of another build wrote its log.txt into a shared slot)
used=$(awk -F, -v r="$ROW" '$2==r && /,start,,/' $B | wc -l) # a comma in the switches must not move the kind column
if [ "$used" -ge "$MAX" ]; then echo "BUDGET: row $ROW used $used runs. Stop and report what blocks you."; exit 9; fi
echo "Azahar slot $AZ_SLOT taken."
SD=$SR/data/azahar-emu/sdmc/3ds/PaperMario
# The ROM is read from the user's sdmc once per slot (the slot sdmc is not copied): without it Azahar logs "ROM missing".
mkdir -p "$SD"; [ -f "$SD/papermario.z64" ] || cp -f "$HOME/.var/app/$APP/data/azahar-emu/sdmc/3ds/PaperMario/papermario.z64" "$SD/papermario.z64"
# The saved options (prof_disk=1: profiling lines reach log.txt) are a copy of the user's options.ini at each start, as the old runs read it.
[ -f 3ds/tools/azahar/options.ini ] && cp -f 3ds/tools/azahar/options.ini "$SD/options.ini"   # pinned copy (T1): the run never reads the user's file
sha=$(sha256sum "$X" | cut -c1-64); stamp=$(date +%Y-%m-%dT%H:%M:%S)
echo "$stamp,$ROW,$sha,x=$X d=$(printf %s "$D" | tr , ';'),start,," >> $B
rm -rf "$SD/shots" "$(dirname "$O")/shots"   # the "shots" switch writes $SD/shots; golden.py reads it next to the log
mkdir -p "$SD"; RUN="$SD/pm_3ds.${X##*.}"; cp -f "$X" "$RUN"; rm -f "$SD/log.txt" "$SD/crash.txt"   # TOOLDET10: crash.txt of an older run (watchdog lines) is not this run's   # .3dsx, or .cxi (its exheader mappings apply)
if [ -n "$D" ]; then printf '%s' "$D" > "$SD/debug3ds.txt"; else rm -f "$SD/debug3ds.txt"; fi
echo "budget: row $ROW run $((used+1))/$MAX; flatpak run $APP $RUN; switches: $D; slot $AZ_SLOT"
trap 'azah_stop; azslot_release; exit 130' INT TERM
# Xvfb has no DRI3: the Vulkan surface query there aborts Azahar (vk::OutOfHostMemoryError, getSurfaceFormatsKHR). The hidden run uses
# OpenGL (graphics_api=1, PM_GAPI overrides). PM_N3DS=true|false sets the console model.
# The slot's config is a copy of the user's file at each start: the user's file is never written.
QC=$SR/config/azahar-emu/qt-config.ini
UQC=3ds/tools/azahar/qt-config.ini
[ -f "$UQC" ] && cp -f "$UQC" "$QC"   # pinned copy (T1): the run never reads the user's file
# The user's file names the user's sdmc and nand folders: the slot uses its own.
[ -f "$QC" ] && sed -i -e "s|^sdmc_directory=.*|sdmc_directory=$SR/data/azahar-emu/sdmc/|" -e "s|^nand_directory=.*|nand_directory=$SR/data/azahar-emu/nand/|" "$QC"
sed -i -e "s/^graphics_api=.*/graphics_api=${PM_GAPI:-$(sed -n 's/^graphics_api=//p' "$QC")}/" -e 's/^graphics_api\\default=.*/graphics_api\\default=false/' "$QC"  # TOOLDET: the pinned file's value unless PM_GAPI is set
# Async shader compile skips a draw until its shader is ready, so a run with a cold shader cache gives other shots. Off for each run.
sed -i -e 's/^async_shader_compilation=.*/async_shader_compilation=false/' -e 's/^async_shader_compilation\\default=.*/async_shader_compilation\\default=false/' "$QC"
sh 3ds/tools/azcfg_det.sh "$QC" || exit 8 # TOOLDET4 E1a: file operations on emulated time
[ -n "${PM_N3DS:-}" ] && sed -i -e "s/^is_new_3ds=.*/is_new_3ds=$PM_N3DS/" -e 's/^is_new_3ds\\default=.*/is_new_3ds\\default=false/' "$QC"
echo "config: $(grep -E '^(graphics_api|is_new_3ds)=' "$QC" | tr '\n' ' ')"
ENVS=""
if [ -n "$A" ]; then # ttyd-3ds disk sink: Azahar's SDL2 sink writes its output to $A; the disk driver runs at the speed of emulation
    sed -i -e "s/^frame_limit=.*/frame_limit=$S/" -e 's/^frame_limit\\default=.*/frame_limit\\default=false/' \
           -e 's/^output_type=.*/output_type=4/' -e 's/^output_type\\default=.*/output_type\\default=false/' \
           -e 's/^output_device=.*/output_device=System audio playback device/' -e 's/^output_device\\default=.*/output_device\\default=false/' "$QC"
    ENVS="--env=SDL_AUDIODRIVER=disk --env=SDL_AUDIO_DRIVER=disk --env=SDL_DISKAUDIOFILE=$A --env=SDL_AUDIO_DISK_OUTPUT_FILE=$A --env=SDL_AUDIO_DISK_TIMESCALE=$(awk "BEGIN{printf \"%.4f\", 100.0/$S}")"
    echo "audio: $(grep -E '^(output_type|output_device|frame_limit)=' "$QC" | tr '\n' ' ') $ENVS"
fi
if [ "$FAST" -eq 1 ]; then
    sed -i -e "s/^frame_limit=.*/frame_limit=${PM_FL:-1000}/" -e 's/^frame_limit\\default=.*/frame_limit\\default=false/' \
           -e 's/^use_vsync=.*/use_vsync=false/' -e 's/^use_vsync\\default=.*/use_vsync\\default=false/' "$QC"
    echo "fast: $(grep -E '^(frame_limit|use_vsync|is_new_3ds)=' "$QC" | tr '\n' ' ')"
fi
# Hidden: Azahar draws on a private Xvfb display with no sound, so no window opens on the desktop.
# The slot's XDG dirs (config, data, cache, state) keep this instance's files apart from the other slots. The slot's lock fd is closed
# in the launcher, so only this script holds the slot.
fdc=$(azslot_fd "$AZ_SLOT")
( exec 7>&- 8>&- 9>&-; exec xvfb-run -a -s "-screen 0 1280x960x24" flatpak run --nosocket=wayland --nosocket=pulseaudio --socket=x11 --env=QT_QPA_PLATFORM=xcb \
    $ENVS --command=sh $APP -c 'export XDG_CONFIG_HOME=$0 XDG_DATA_HOME=$1 XDG_CACHE_HOME=$2 XDG_STATE_HOME=$3; exec azahar-launcher "$4"' \
    "$SR/config" "$SR/data" "$SR/cache" "$SR/state" "$RUN" >"$SR/stdout.txt" 2>&1 ) &
PID=$!
# The instance id of this start (the one whose XDG_DATA_HOME is the slot's): kept in the slot folder for the next start's reap.
i=0
while [ -z "$AZ_INST" ] && [ "$i" -lt 60 ]; do
    sleep 0.5; i=$((i + 1))
    AZ_INST=$(azah_find "$SR/data")
    [ -z "$AZ_INST" ] && ! kill -0 "$PID" 2>/dev/null && break
done
[ -n "$AZ_INST" ] && echo "$AZ_INST" > "$SR/inst"
start=$(date +%s); t0=$(date +%s%N); tl=0; gs=0; reason="timeout ($T s)"; last=-1; lastgrow=$start
SILENT=${PM_SILENT_S:-10}; [ "${PM_GAPI:-}" = 0 ] && SILENT=${PM_SILENT_S:-30}  # TOOLDET7: the software renderer (PM_GAPI=0) runs slow frames: silence limit 30 s
# The cap counts from the game start (gs, set with tl at the first log line), not from the Azahar launch: the boot is not in the cap.
while :; do
    now=$(date +%s); [ "$gs" != 0 ] && [ $((now - gs)) -ge "$T" ] && break
    sleep 0.2
    if [ -f "$SD/log.txt" ]; then
        if [ "$tl" = 0 ]; then tl=$(date +%s%N); gs=$(date +%s); fi
        sz=$(wc -c < "$SD/log.txt")
        if [ "$sz" != "$last" ]; then last=$sz; lastgrow=$(date +%s)
        elif [ $(( $(date +%s) - lastgrow )) -gt "$SILENT" ]; then reason="game log silent for $SILENT s"; break; fi
        if grep -q '\[CRASH\]' "$SD/log.txt"; then reason=crash; break; fi
        if [ -n "$U" ] && [ "$(grep -cP "$U" "$SD/log.txt")" -ge "$C" ]; then reason="matched $U"; break; fi
    elif [ $(( $(date +%s) - start )) -gt "${PM_BOOT_S:-120}" ]; then reason="no game log after ${PM_BOOT_S:-120} s (boot or dialog)"; break; fi
done
sleep 1; azah_stop; wait 2>/dev/null
azslot_reap || echo "slot $AZ_SLOT: leftover Azahar after the run: the next start of this slot is refused until it stops" # TOOLDET10: the lock is released with no Azahar of this slot left
rm -f "$SD/debug3ds.txt"
[ -f "$SD/log.txt" ] && cp -f "$SD/log.txt" "$O"
[ -d "$SD/shots" ] && cp -r "$SD/shots" "$(dirname "$O")/shots"
t1=$(date +%s%N); run_ms=$(( (t1 - t0) / 1000000 )); log_ms=0
[ "$tl" != 0 ] && log_ms=$(( (t1 - tl) / 1000000 ))
echo "stopped after $(( $(date +%s) - start )) s: $reason (run ms $run_ms, from first log line ms $log_ms)"
echo "$(date +%Y-%m-%dT%H:%M:%S),$ROW,$sha,x=$X d=$D,end,0,$reason" >> $B
azslot_release
[ -f "$O" ] || { echo "no game log: $reason"; exit 4; } # TOOLFIX: a missing log is rc 4 (was tail rc 1 with no message)
tail -n 8 "$O" 2>/dev/null
