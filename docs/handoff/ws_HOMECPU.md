# ws_HOMECPU: core 1 limit drops to 30 at the HOME press, on both consoles (user)

## Why
The HOME hook lowers the limit only at the end of quiet_enter, after the audio, save and log waits. The user wants the HOME menu
fast: lower it at the start of the suspend hook, on the O3DS and on the N3DS. Sleep, wake and exit keep today's behaviour.

## Start
`sh 3ds/tools/wt_new.sh HOMECPU`. PM_ROW=HOMECPU, PM_LANE=HOMECPU. Work in build3ds/wt/HOMECPU.

## Edits (all in 3ds/src/pm_log.c, CRLF file, use the Edit tool)
1. cpu_hook: replace the line `if (h == APTHOOK_ONSUSPEND) pm_wd_quiet = 1; /* the watchdog stays quiet while the hook waits */`
   with `if (h == APTHOOK_ONSUSPEND) { pm_wd_quiet = 1; cpu_apply(30, "HOME press"); } /* the watchdog stays quiet while the hook waits; HOMECPU: the HOME menu gets core 1 first */`
2. cpu_hook, case APTHOOK_ONRESTORE: replace `cpu_hold("home close", cpu_game, "HOME menu closed");` with
   `cpu_apply(cpu_game, "HOME menu closed");`
3. quiet_enter: delete the line `cpu_hold(tag, 30, why);`.
4. sleep_enter_hook: after `quiet_enter("sleep", "sleep");` add `cpu_hold("sleep", 30, "sleep");`
5. Comments, in place, no history text:
   - N3DSCPU comment above `static int cpu_keep_n3ds;`: the N3DS keeps the start value at sleep, wake and exit. HOME sets 30 on both.
   - Comment "Hook runs in the thread that calls aptMainLoop": HOME suspend sets 30 first on both consoles, restore sets the game value.
     Sleep, wake and exit change the limit on the O3DS only.
   - SLEEP3 comment above step_slot_idle: HOME lowers the limit before the sequence, sleep lowers it after the sequence (O3DS).

## Gates
`sh 3ds/build.sh`; `PM_HOSTSEL=all sh 3ds/tools/nd_host_test.sh`; `python3 3ds/tools/c0gate.py <ELF>` reads 0 / 0 / 0.
No bench and no Azahar start: Azahar has no HOME menu. Console check (user): HOME in a field and in a battle on the N3DS and on an
O3DS, return, wait 30 s.

## Done
One commit: pm_log.c and the deletion of this page. Hand back the commit hash and the gate values. Do not merge.
