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
# Same rules as the .ps1: one Azahar user at a time (flock), 8 starts per row (3ds/logs/test_budget.csv,
# PM_BUDGET overrides), kill only this run's Azahar (flatpak kill by app id), stop on [CRASH] or 10 s of log silence.
# -u is a PCRE (grep -P) like the .NET regex of the scenarios (\d, \b). Not ported: -Turbo, -Capture, -Gdb, -Smoke, cached reruns, the tour size check.
set -u
cd "$(dirname "$0")/.."
X=build3ds/pm_3ds.3dsx; D=""; T=60; U=""; O=build3ds/last_log.txt; C=1; FAST=0; A=""; S=34
while [ $# -gt 0 ]; do case "$1" in
    -F) FAST=1; shift; continue ;;
    -x) X=$2;; -d) D=$2;; -t) T=$2;; -u) U=$2;; -o) O=$2;; -c) C=$2;; -A) A=$2;; -S) S=$2;;
    *) echo "bad arg $1"; exit 2;; esac; shift 2; done
APP=org.azahar_emu.Azahar
SD=$HOME/.var/app/$APP/data/azahar-emu/sdmc/3ds/PaperMario
ROW=${PM_ROW:-adhoc}; MAX=${PM_BUDGET:-8}; [ "$ROW" = adhoc ] && MAX=12
B=3ds/logs/test_budget.csv; mkdir -p 3ds/logs; touch $B
used=$(awk -F, -v r="$ROW" '$2==r && /,start,,/' $B | wc -l) # a comma in the switches must not move the kind column
if [ "$used" -ge "$MAX" ]; then echo "BUDGET: row $ROW used $used runs. Stop and report what blocks you."; exit 9; fi
exec 9>/tmp/pm_azahar_run.lock
flock -w 900 9 || { echo "LOCK TIMEOUT"; exit 3; }
w=0; while flatpak ps 2>/dev/null | grep -q $APP; do [ $w -ge 600 ] && { echo "Azahar already runs (not started by this script) for 600 s. Stop."; exit 4; }; [ $w -eq 0 ] && echo "Azahar of another user runs, waiting up to 600 s"; sleep 5; w=$((w+5)); done
sha=$(sha256sum "$X" | cut -c1-64); stamp=$(date +%Y-%m-%dT%H:%M:%S)
echo "$stamp,$ROW,$sha,x=$X d=$(printf %s "$D" | tr , ';'),start,," >> $B
rm -rf "$SD/shots" "$(dirname "$O")/shots"   # the "shots" switch writes $SD/shots; golden.py reads it next to the log
mkdir -p "$SD"; RUN="$SD/pm_3ds.${X##*.}"; cp -f "$X" "$RUN"; rm -f "$SD/log.txt"   # .3dsx, or .cxi (its exheader mappings apply)
if [ -n "$D" ]; then printf '%s' "$D" > "$SD/debug3ds.txt"; else rm -f "$SD/debug3ds.txt"; fi
echo "budget: row $ROW run $((used+1))/$MAX; flatpak run $APP $RUN; switches: $D"
QC=$HOME/.var/app/$APP/config/azahar-emu/qt-config.ini
restore_cfg() { [ -f /tmp/claude-1000/qt-config.user ] && cp -f /tmp/claude-1000/qt-config.user "$QC" && rm -f /tmp/claude-1000/qt-config.user; }
trap 'flatpak kill $APP >/dev/null 2>&1; restore_cfg; exit 130' INT TERM
restore_cfg   # a killed earlier run left a backup: put the user file back first
# Xvfb has no DRI3: the Vulkan surface query there aborts Azahar (vk::OutOfHostMemoryError, getSurfaceFormatsKHR). The hidden run uses
# OpenGL (graphics_api=1, PM_GAPI overrides). PM_N3DS=true|false sets the console model. The user's file comes back at the end.
mkdir -p /tmp/claude-1000
cp -f "$QC" /tmp/claude-1000/qt-config.user
sed -i -e "s/^graphics_api=.*/graphics_api=${PM_GAPI:-1}/" -e 's/^graphics_api\\default=.*/graphics_api\\default=false/' "$QC"
# Async shader compile skips a draw until its shader is ready, so a run with a cold shader cache gives other shots. Off for each run.
sed -i -e 's/^async_shader_compilation=.*/async_shader_compilation=false/' -e 's/^async_shader_compilation\\default=.*/async_shader_compilation\\default=false/' "$QC"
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
xvfb-run -a -s "-screen 0 1280x960x24" flatpak run --nosocket=wayland --nosocket=pulseaudio --socket=x11 --env=QT_QPA_PLATFORM=xcb $ENVS \
    $APP "$RUN" >/tmp/claude-1000/azahar_stdout.txt 2>&1 &
start=$(date +%s); t0=$(date +%s%N); tl=0; reason="timeout ($T s)"; last=-1; lastgrow=$start
while [ $(( $(date +%s) - start )) -lt "$T" ]; do
    sleep 0.2
    if [ -f "$SD/log.txt" ]; then
        [ "$tl" = 0 ] && tl=$(date +%s%N)
        sz=$(wc -c < "$SD/log.txt")
        if [ "$sz" != "$last" ]; then last=$sz; lastgrow=$(date +%s)
        elif [ $(( $(date +%s) - lastgrow )) -gt 10 ]; then reason="game log silent for 10 s"; break; fi
        if grep -q '\[CRASH\]' "$SD/log.txt"; then reason=crash; break; fi
        if [ -n "$U" ] && [ "$(grep -cP "$U" "$SD/log.txt")" -ge "$C" ]; then reason="matched $U"; break; fi
    elif [ $(( $(date +%s) - start )) -gt 40 ]; then reason="no game log after 40 s (dialog?)"; break; fi
done
sleep 1; flatpak kill $APP >/dev/null 2>&1; wait 2>/dev/null; restore_cfg
rm -f "$SD/debug3ds.txt"
[ -f "$SD/log.txt" ] && cp -f "$SD/log.txt" "$O"
[ -d "$SD/shots" ] && cp -r "$SD/shots" "$(dirname "$O")/shots"
t1=$(date +%s%N); run_ms=$(( (t1 - t0) / 1000000 )); log_ms=0
[ "$tl" != 0 ] && log_ms=$(( (t1 - tl) / 1000000 ))
echo "stopped after $(( $(date +%s) - start )) s: $reason (run ms $run_ms, from first log line ms $log_ms)"
echo "$(date +%Y-%m-%dT%H:%M:%S),$ROW,$sha,x=$X d=$D,end,0,$reason" >> $B
tail -n 8 "$O" 2>/dev/null
