# Host unit costs (PIPE5)

Load on the PC during the measurements: 2.5 to 3.8 of 16 cores (FACT uptime). Not a quiet machine: other lanes ran.
Numbers are integer seconds (FACT: the unit timer is integer seconds).

## Measured runs

| Run | Tree | Cache | Wall s | gfx-table s | container-end s | Units run | Units sum s | Source |
|---|---|---|---|---|---|---|---|---|
| Base, all units | main + PIPE5 start | warm | (rc 0) | 0 (hit) | 45 | 182 (all) | 262 | build3ds/out/base_all_1.txt |
| FAST, first after edits | hostlink | warm ccache, gfx miss (SELF change) | 426 | 11 | 27 | 151 | 80 | build3ds/out/fast_run1.txt (426 s: pipeline-host 345 s, see below) |
| FAST cold | commit e1e6bfa39c | PM_CACHE=off (no ccache, no gfx, no hostsel) | 147 | 108 | 29 | 151 | 76 | build3ds/out/fast_cold.txt |
| FAST src-only, 1st after cold | commit e1e6bfa39c + one comment line in nd_geo.c | ccache warm, gfx hit, hostsel 0 hits (stale K0) | 31 | 0 | 27 | 151 | OPEN | build3ds/out/fast_warm_src.txt |
| FAST src-only, 2nd (hostsel warm) | same change, new text | ccache warm, gfx hit (2 s), hostsel 150 of 183 hit, 1 unit ran (geounit) | 8 | 2 | 3 | 1 | OPEN | build3ds/out/fast_warm_src2.txt |

Pipeline host tests (host shell, not in the container), FACT from build3ds/out/pipe_times.txt:
run.sh all 244 s, kit.sh 57 s, kitguard/run.sh 29 s, doctor.sh 8 s, fixtools.sh 7 s. Sum 345 s.
They are SLOW now (run with `--all` only).

## Answers to the four questions

1. Why units compile game sources again. FACT: the build compiles ARM objects. The host units compile x86 objects with gcc -m32 (the build cannot share them). Each unit linked its own copy of the LIBS set (12 files) in one gcc call. ccache cannot cache a compile-and-link call (FACT: 46 % of host ccache calls were uncacheable before the change). Fix (commit e1e6bfa39c): 3ds/tools/hostlink.sh compiles each .c with `gcc -c` (ccache hit, keyed by content and flags) and links the objects. A static archive was not used: the unit flags differ (-I of the seeded headers, -w or -Wall), so one archive would give wrong objects for the seeded units. ccache gives the same sharing with the right key.

2. Why a container. FACT: native `gcc -m32` compiles but does not link on this PC (ld: cannot find Scrt1.o, crti.o; no 32-bit libc dev files). So every link runs in pm3ds-host:1. Docker runs per gate, before this change: asset volume check (was line 110), gfx table on a miss (line 139), the unit container (line 188), crash page (line 231). After: asset check only on a missing marker (build3ds/assetvol_ok_<AHASH> and the volume), crash page is unit crashpage.sh, the unit container starts only when a unit runs. A warm run starts 1 container. A gfx miss starts 2 (OPEN: fold gfx into the unit container).

3. Units with a sed mutation. The unmutated files hit ccache. Only the mutated file compiles (FACT: ccache stores the mutated copy too, its content is the same each run, so it hits on the next run). Costs remain for one file per seed.

4. SLOW tier. buildlock, azslot, movetest, mapconv, captool(OPEN), and the pipeline host tests are SLOW (`# HOSTTIER: slow` in the unit, pipeline list under --all).

## Per unit (baseline all-run seconds, cause, fix or move)

| Unit | s (base) | Cause (FACT: read script) | Fix or move |
|---|---|---|---|
| nmdl0 | 23 | 3 link calls of the LIBS set, uncacheable | hostlink; fast run now <2 s |
| buildlock | 22 | sleep 3 s per docker fake run, 3 slots, 12 builders | SLOW |
| stunit | 18 | 6 link calls of LIBS | hostlink; now <2 s |
| azslot | 14 | sleep 3 s holds, 5 dummies on 3 slots, kill test | SLOW |
| texunit | 8 | 2 link calls of LIBS | hostlink; now <2 s |
| shapevk | 8 | 2 compile+link of nd_shape_conv, -O2 | hostlink; now <2 s |
| ns3unit | 8 | 2 link calls of LIBS | hostlink; now <2 s |
| mapconv | 8 | converter writes .nds/.seam/.dlc from ROM assets | SLOW |
| movetest | 7 | game sim build (mt_build.sh) and 5 seeded game builds | SLOW |
| captool | 7 | 2 python tests (test_pm_logrecv, test_capture_check) | OPEN: SLOW until read |
| shapefp | 6 | 2 compile+link, -O0 and -O2 | hostlink; now <2 s |
| uqunit | 5 | 2 link calls of LIBS | hostlink |
| stateleak | 5 | 3 link calls of LIBS | hostlink |
| order2 | 5 | 1 link of LIBS with -static | hostlink |
| order1c | 5 | 2 link calls of LIBS | hostlink |
| nat5a | 5 | 2 link calls of LIBS | hostlink |
| hunit | 5 | 2 link calls of LIBS | hostlink |
| fxlt | 5 | OPEN (no gcc or python in the script) | read at next run |
| conv2c | 5 | 3 compile+link calls with -Werror | hostlink |
| order1 | 4 | 1 link of LIBS | hostlink |
| geounit | 4 | 2 link calls of LIBS | hostlink |
| fogmix1 | 4 | 1 link of LIBS | hostlink |
| firefx5 | 4 | 2 link calls of LIBS | hostlink |
| kamek2dec | 3 | 3 compile+link | hostlink |
| vrom | 2 | 1 compile+link | hostlink |
| psolk | 2 | game source compile, python generator | hostlink |
| nolist | 2 | 3 gcc -fsyntax-only (no link) | none needed |
| mergeq | 2 | sleep 0.1 wait loop, hang test sleep 4 | fast (below 2 s after the run) |
| lcen | 2 | python tool | fast |
| fltgt | 2 | compile+link | hostlink |
| conv2c2 | 2 | python and compile | fast |
| behavfix_ovl | 2 | game source compile per file (ccache) | fast |

## Measured after the change (fast_run1, warm ccache)

Units that were 3 s to 23 s in the base run are 2 s or less now (list: flamesize, gfxinc, gset, hudreuse, kamek3, psotab, readtrace, tattlear at 2 s). The rest are 1 s or 0 s.

## Targets (FACT measured, PIPE5 commit e1e6bfa39c)

- FAST cold (PM_CACHE=off): 147 s wall. Target 20 s: NOT MET. gfx-table 108 s (no cache) and the container 29 s.
- FAST src-only (one line in nd_geo.c): 8 s wall on the second run (3 s container for 1 unit, gfx 2 s, store 1 s). Target 5 s: NOT MET (8 s). The first run after a cold run took 31 s (stale hostsel K0 from the gfx key).
- Pipeline host tests: 345 s. Moved to SLOW.

## Open

- Container end 27-29 s with 150 units: the units sum 76 s over 8 jobs. Trim each unit to under 1 s and cut the container start.
- gfx table on a miss: 108 s cold. Cache hit is 0 s. Needed for FAST cold.
- Read captool and fxlt for their waits.
- SELF (nd_host_test.sh sha1) is in GFX_K0: every edit of the runner misses the gfx table once.
