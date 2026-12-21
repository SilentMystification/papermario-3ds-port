#!/bin/sh
# HOSTTIER: fast
# EXITFIX: the order in pm_shutdown (pm_main.c). The audio join runs before the ROM stream stop; the log stop, the flash stop and the
# watchdog quiet run before the core 1 limit drops. Two seeded faults (each order undone) must fail the check.
S=build3ds/out/exitfix_seed
mkdir -p $S
body() { awk '/^static void pm_shutdown\(void\)/{on=1} on{print} on && /^}/{exit}' "$1" > "$2"; }
chk() {
  body "$1" "$S/body.txt"
  p() { grep -n -m1 "$1" "$S/body.txt" | cut -d: -f1; }
  j=$(p 'pm_audio_join_at(0);'); r=$(p 'pm_rom_stream_stop();'); l=$(p 'pm_log_stop();\|pm_log_crash_close();')
  f=$(p 'pm_flash_stop();'); q=$(p 'pm_wd_quiet = 1;'); c=$(p 'pm_cpu_limit_exit();')
  [ "$j" -lt "$r" ] 2>/dev/null && [ "$r" -lt "$l" ] 2>/dev/null && [ "$l" -lt "$f" ] 2>/dev/null && [ "$f" -lt "$q" ] 2>/dev/null && [ "$q" -lt "$c" ] 2>/dev/null && echo ok || echo bad
}
awk 'BEGIN{inf=0} /^static void pm_shutdown\(void\)/{inf=1} inf && /pm_audio_join_at\(0\);/{held=$0; next} inf && /pm_rom_stream_stop\(\);/{print; print held; next} inf && /^}/{inf=0} {print}' 3ds/src/pm_main.c > $S/seed_a.c
awk 'BEGIN{inf=0} /^static void pm_shutdown\(void\)/{inf=1} inf && /pm_cpu_limit_exit\(\);/{held=$0; next} inf && /pm_log_crash_close\(\); else pm_log_stop\(\);/{print held} inf && /^}/{inf=0} {print}' 3ds/src/pm_main.c > $S/seed_b.c
[ "$(chk 3ds/src/pm_main.c)" = ok ] || { echo "exitfix FAIL: pm_shutdown order is not join, stream stop, log stop, flash stop, wd quiet, core 1 limit"; exit 1; }
[ "$(chk $S/seed_a.c)" = bad ] || { echo "exitfix seed FAIL: the check misses the audio join after the stream stop"; exit 1; }
[ "$(chk $S/seed_b.c)" = bad ] || { echo "exitfix seed FAIL: the check misses the core 1 limit before the log stop"; exit 1; }
echo "exitfix gate ok"
