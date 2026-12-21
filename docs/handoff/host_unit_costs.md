# Host unit costs (PIPE5)

Load on the PC during the runs: 2.5 to 5 of 16 cores (FACT uptime). Not a quiet machine. Numbers are integer seconds (FACT: the unit timer is integer seconds).
Raw logs: build3ds/out/ (named in the table).

## Targets (PIPE3 S4)

| Target | Measured | Status | Log |
|---|---|---|---|
| FAST src-only, one comment line in 3ds/src/nd_geo.c, warm caches | 4 s (2nd probe); 10 s (1st probe) | MET on the 2nd probe; the 1st probe is NOT MET (10 s) | meas2_src2.txt, meas2_src1.txt |
| FAST cold (PM_CACHE=off: no ccache, no gfx entry, no hostsel) | 97 s | NOT MET (20 s) | meas_cold.txt |
| FAST fresh worktree (content caches shared, the merge-gate case) | 12 s | MET (20 s) | meas2_fresh.txt |

## Measured runs (FAST unless marked)

| Run | Change | gfx | hostsel | container s | wall s | rc | Log |
|---|---|---|---|---|---|---|---|
| src-only, 2nd probe | nd_geo.c comment | hit | 150 of 183, 1 run | 3 | 4 | 0 | meas2_src2.txt |
| src-only, 1st probe | nd_geo.c comment | hit | 150 of 183, 1 run | 3-5 | 10 | 0 | meas2_src1.txt |
| fresh worktree | none (new worktree of HEAD) | hit | 149 of 183, 2 runs | 9 | 12 | 0 | meas2_fresh.txt |
| runner-only | comment in nd_host_test.sh | hit | 150 of 183, 1 run | 3 | 6 | 0 | gfxk_b.txt |
| gfx key change | gfx key without runner sha | miss in container | 0 of 183, 151 run | 28 | 31 | 0 | gfxk_a.txt |
| forced gfx miss (gen change) | comment in gen_gfx_tab.sh | miss in container | 0 of 183, 151 run | 29 | 32 | 0 | fold_miss1.txt |
| cold | PM_CACHE=off | miss in container | not used | 29 | 97 | 0 | meas_cold.txt |
| --all (final tree) | PM_HOSTSEL=all | miss in container | 183 run | 32 | 390 | 0 | all_final.txt |
| base, all units (before PIPE5) | none | hit | 182 run | 45 | 262 units sum | 0 | base_all_1.txt |

--all wall 390 s is mostly the host-shell pipeline tests (SLOW, see below): run.sh all 244 s, kit 57 s, kitguard 29 s, doctor 8 s, fixtools 7 s (pipe_times.txt, FACT).

## Answers

1. Units compiled game sources again. FACT: the build makes ARM objects; host units need x86 objects built with gcc -m32. Each unit linked its own copy of the 12-file LIBS set, and ccache cannot cache a compile-and-link call. Fix: 3ds/tools/hostlink.sh runs gcc -c per source (ccache hit) then links. A static archive was not used: the seeded units pass different -I flags, so one archive would be wrong for them. ccache keyed by content and flags gives the same sharing.

2. Why a container. FACT: native gcc -m32 compiles but does not link on this PC (no Scrt1.o, crti.o). Container cost (FACT, measured): start 1.2 s, tar of the 47 MB host_in.tar 1.5 s, readtrace shim build 1 s (2 links, not cacheable: OPEN, in readkey.sh, not owned by PIPE5). Docker runs now: asset volume check only when its marker is missing; the gfx table miss runs gen_gfx_tab in the unit container (one docker run for the tier); crash page is unit crashpage.sh. A warm run starts 1 container, a gfx miss still 1 (folded).

3. Units with a sed mutation. The unmutated files hit ccache. Only the mutated copy compiles; ccache keeps it too (same content each run), so it hits on the next run.

4. Causes of the 29 s container with the gfx entry hit and all units running (FACT): the units' own compile (ccache off in cold) and the 1 s tar and start. With ccache on, the 151-unit container is 28 s (gfxk_a.txt).

## Changes that matter

- The gfx table key no longer holds the sha1 of nd_host_test.sh (was: self $SELF). A runner-only edit hits the gfx table (run B: 6 s). The gen output does not depend on the runner text; the traced reads of gen_gfx_tab hold its inputs.
- The asset volume check is a marker file (build3ds/assetvol_ok_<AHASH>) and volume inspect. No container on a warm run.
- The gfx miss folded into the unit container (gen runs first, host_prep reads GCSRC=/gcw). Forced miss: rc 0.
- Pipeline host tests are SLOW (--all only). Merge gate: merge_row.sh:151-174 runs them when the merge touches 3ds/tools, 3ds/tests, libs/ctr-devkit, 3ds/build.sh or docker/ (FACT, that is the place they run in the gate). nd_host_test.sh --all runs them too (the daily audit).
- Units tagged `# HOSTTIER: fast|slow` on line 2. The check fails a unit with no tier. Slow: buildlock, azslot, movetest, mapconv, captool (OPEN), and the 5 pipeline host commands (host shell, not a unit).

## Open

- Cold target 20 s is NOT met: 97 s (PM_CACHE=off rebuilds the gfx table and the gconv objects, and disables ccache). Decide if cold means that.
- Fresh worktree notes a warning: libs/ctr-devkit/devupdate is missing in a new worktree (kit gitlink not initialized). Harmless to the host units, but noisy.
- readtrace shim build costs 1 s per container start (readkey.sh RK_SO: 2 uncacheable links). Not owned by PIPE5.
- Fresh worktree container 9 s: 2 units ran (hostsel: 149 of 183 hit). Cause of the 1st probe 10 s: OPEN (same unit count as the 2nd probe).
