# PIPE3: one simple pipeline (replaces ws_PIPE2.md; delete both pages in the commit of step S9)

Top requirement (owner): a SIMPLE system. One entry point `3ds/pm` with 5 subcommands. Every flag is in docs/pipeline.md.
A coder runs `pm build`, `pm test`, `pm gate`. The orchestrator runs `pm gate <row>...`, `pm status`. Nothing else.
Goal (PIPE2, unchanged): a change lands only when the MERGED tree passes a gate of 180 s or less. Slow work is async.
Numbers: FACT = measured or read (source given). GUESS = estimate. OPEN = not known.

## 1. Root causes (file:line, why the earlier design had no such fault)

| # | Fault (user fact) | Cause | Earlier design |
|---|---|---|---|
| R1 | 16-33 min post-merge per merge | post_merge.sh runs per merge commit (postmerge_bg.sh:61 drains every job, oldest first). Step 1 runs the generators cold each time (post_merge.sh:33, FACT 108-289 s, post_merge_*.txt STAGE gen). Step 2 builds a base in a second workspace (FACT slot-wait 15-251 s, compile-link 39-187 s). Step 3 is a cold build on every 3rd merge (postmerge_bg.sh:17,67). Step 4 is the full host set (post_merge.sh:44). FACT 17.6 min with cold 0 shots 0 (ac08cb552c), 32.8 min with cold 1 (6f66786d21), postmerge_runner.txt | Same steps since 11-16 (c29e3e1908). They were short while the unit set was small and the PC had no Azahar load. Units 123 at 12-14, 168 at 12-21 (FACT git ls-tree). Azahar moved onto this PC at 12-12/12-14 (FACT BENCHLX 1ef9a4fdea, AZSLOT eb5078a8c0) |
| R2 | Merges serial behind R1 | The untracked waiter build3ds/out/mergeq/run.py:27 waited up to 40 min for the post-merge result before the next merge | MERGEQ (07d237caa4) removed the wait. The refusal on postmerge_FAIL.txt stays (merge_row.sh:45-48, mergeq.py:118) |
| R3 | Builds wait 7-15 min for cores | PCLOAD 4383e40592 (12-20): pool of 8 cores on 16 (cpu_pool.sh:13), 4 cores per job (:14), so only 2 jobs run. Host tests hold 4 cores for the full run (nd_host_test.sh:99-101). Builds run at nice 19 and CPUWeight 20 like the tests (build.sh:16, cpu_pool.sh:80-90). No priority | No pool before 12-20 |
| R4 | Load 24-31 on 16 cores | Oversubscription in each container: ninja -j 16 (build.sh:370) and GCONV_JOBS 16 (build.sh:137) in `--cpus 4` (cpu_pool.sh:16). Host batches run up to 12 units in parallel (nd_host_test.sh:188) in `--cpus 4`. Plus 3 Azahar instances. FACT load 40.1 at 12:53 today (uptime) | Fewer lanes, no Azahar on this PC |
| R5 | Host cache misses on almost every merge | Every unit key holds the sha1 of the full path list of HOST_IN (hostsel.py:35-39) and the sha1 of nd_host_test.sh (nd_host_test.sh:56,166). FACT 54 of 73 merges since 12-14 add, delete or rename a HOST_IN file or edit nd_host_test.sh: each one voids every unit entry. The 25 inline tests share one key (nd_host_test.sh:219-317) | The path list came in with HOSTSEL (11-17). Few files were added per day then (tools 255 at 11-17, 369 now, FACT) |
| R6 | Generator keys miss | K0 of gfx_tab and pso_tab holds the sha1 of the path list of GT_IN and PT_IN (build_key.py:277-296). GT_IN holds all of 3ds/tools, src and the include folders (build.sh:198,218). A new file anywhere there misses both generators (100-290 s). The host gfx table has the same path key (nd_host_test.sh:76-81). Cause of the path key: readtrace.c logs only successful opens of regular files (readtrace.c:36,42), not directory reads or failed opens | Same |
| R7 | Build-number time tag | build.sh:108 adds the time and pid to BN on every lane build. pm_build.h then changes (build.sh:355-358: 4 TUs and the link) and PM_BUILD_NUM changes in CMakeCache (build.sh:447), so configure runs each time. PM_BUILD_NUM has no use in CMake (CMakeLists.txt:544-546 only sets a default, FACT grep). The build key excludes pm_build.h (build_key.py:324), so the key is clean, but every build output differs | AZT9c-1 (11-06) |
| R8 | Broken changes land | merge_row.sh runs no build and no test on the merged tree (steps 1-8, merge_row.sh:36-217). ASSETGIT (57b397cfe3) made wt_new.sh call game_local.sh. The PIPETEST fixture (merged 11:25, e976ac2160) copies a hand list (3ds/tests/pipetest/fixture.sh:22). ASSETGIT merged at 11:55 (71095b09c7) on top. Nothing tested the merged pair | Same gap. It showed only when the e2e fixtures came (12-21) |
| R9 | 134 of 165 units ran | The unit loop ran under `set -e` in the container (nd_host_test.sh:194): a failed unit skipped the rc write. Fixed by d2eb9a5886. The "ran N of M" gate is only on HOSTSPEED (50932bdff2) | Old loop had the same fault, unseen |
| R10 | LD_PRELOAD error lines | (a) 3ds/tests/pipeline/run.sh:206 runs hostd_unit.sh on the host shell. hostd_unit.sh:14 exports LD_PRELOAD for a container path: each host process prints the error (FACT 6 lines, host_run_postmerge_1299529.txt:3509). (b) In the container the loader expands `$PLATFORM` to empty for some process (FACT `/tmp/rt//rt.so`, 98 lines, HOSTSPEED host_run_run_1467253.txt). Which process: OPEN | (a) came with PIPETEST 031a93d9bf. (b) OPEN |
| R11 | Waiter stopped silently | run.py was untracked, had no heartbeat and no check | Fixed by MERGEQ (status.json, mergeq_check.sh) |

## 2. Target design

Commands (3ds/pm, sh). Each has `--help` with its flags and one example.

| Command | Does | Budget |
|---|---|---|
| `pm build [--cold] [--lite] [--o3ds] [--lane L]` | key, generators on a miss, docker ninja (build.sh logic). `--cold`: no cache | no change 20 s, one file 90 s |
| `pm test [--all] [--nocache] [--unit U]` | host units whose key missed (affected). `--all`: every unit runs | affected 5 s, all 30 s |
| `pm gate` | in a worktree: merge main into HEAD in a temp commit, then build, affected tests, c0gate. Nothing lands | 180 s |
| `pm gate <row>...` | main folder: per row the same gate on the merged tree, then main moves to that tree. `--open <row> [<from>]` makes the worktree | 180 s per row |
| `pm audit [--now]` | newest main only, once per day, async, nice 19: cold build byte-equal to the cached build, `pm test --all --nocache`, gen cachecheck | any. Never blocks |
| `pm status [--json]` | one line: queue state and heartbeat, jobs and cores, last gate stages vs budget, audit age and result, disk, worktree count | 1 s |

Cache: ONE module 3ds/tools/pm.d/cache.py (get, put, verify, trim). Every key is content only. No path list, no time, no commit, no BN.

| Store | Where | Key |
|---|---|---|
| gen | build3ds/cache/gen/<gen>/ (main folder) | cmd text, host image id, AHASH, readtrace id. Plus (path, blob id) of each traced read, the name list of each traced opendir, "absent" for each traced failed open |
| unit | build3ds/cache/unit/<unit>/ | unit file blob id, runner id (hostd_unit.sh + prep text), host image id, AHASH. Plus the same traced reads |
| ccache | volume pm3ds-ccache-<img12> (build.sh:398) | ccache's own hash (source, flags). Valid once BN leaves the compile |
| shape, assets | volumes pm3ds-shape, pm3ds-assets-<AHASH> | already content (keep) |
| basebin | build3ds/basebin | build key. Bench bases only. Never built by a merge |

Scheduler: ONE pool in pm.d/sched.sh. Size = nproc (16, FACT). Classes: gate > build > test > audit. A waiting higher class blocks new grants to a lower one (BUILDCACHE CPUPRIO). A job that holds N tokens runs with `--cpus N`, ninja -j N, GCONV_JOBS N, N unit workers. No nice for gate and build. Azahar takes 2 tokens per slot (FACT run_azahar.sh:47).

Status: ONE file build3ds/out/status.json (MERGEQ). `pm status` prints it.

Interim rule (from now until S2 lands): a merge never waits for the post-merge check or its FAIL file. A row merges main into its branch and passes build and host test before GATED. S1 removes the FAIL refusal.

## 3. Disposition of layers and scripts (scope: build, test, merge, cache, schedule, worktree)

| Part | Decision | Test that covers what remains |
|---|---|---|
| build.sh, build_key.py, src_sync.sh, readkey.sh, readtrace.c, inc_scan.py, gconv_objcache.py | KEEP inside `pm build` (move to pm.d in S7) | host.d buildkey.sh, srcsync, genkey (new, S3) |
| gencache.sh + build_key.py gc_*, hostsel.py, hostcache (nd_host_test.sh:91-96,360-365) | MERGE INTO pm.d/cache.py. The whole-run hostcache: DELETE (its key holds every file, so it never hits) | cache selftest (seeded stale entry) |
| GENKEY path list, HOSTSEL path list and self key | DELETE (R5, R6). Trace opendir and failed opens | genkey.sh, hostsel seeds |
| nd_host_test.sh, hostd_unit.sh, host_sched.py (HOSTSPEED), host ccache | KEEP inside `pm test`. Inline block becomes host.d units | hsched.sh, ran N of M |
| pipeline/run.sh, kit.sh, doctor.sh, kitguard/run.sh | KEEP as host units. They run only when their read set changes | themselves (seeds) |
| cpu_pool.sh, build_slot.sh, disk_guard.sh, PCLOAD pc_wrap | MERGE INTO pm.d/sched.sh. pc_wrap: audit only. build_slot_alive tasklist (build_slot.sh:20) and the Docker Desktop restart (:115-143, powershell): DELETE (Linux PC) | cpupool/run.sh (BUILDCACHE) |
| merge_row.sh, mergeq.py, wt_sync.sh, KITGUARD, PIPETEST kit update, BASEREUSE adopt | MERGE INTO `pm gate <row>` (pm.d/land.sh, pm.d/queue.py) | pipeline/run.sh seeds, mergeq.sh |
| wt_new.sh, wt_gc.sh, game_local.sh | KEEP inside `pm gate --open` and land | pipeline/run.sh wt, wtgc |
| post_merge.sh, postmerge_bg.sh, pm_smoke.sh, POSTASYNC, MAINBIN per-merge prebuild, FAIL refusal | MERGE INTO pm.d/audit.sh (daily, newest commit, report only). DELETE the per-merge queue, the smoke and the step seams | audit seed (S6) |
| pipe_doctor.sh, mergeq_check.sh | MERGE INTO `pm status` | doctor.sh |
| PIPEGUARD pipe_budget.py, pipeguard.sh | KEEP (gate records stages, OVER fails) | pipeguard.sh |
| PIPEGUARD pipe_layers.py | MERGE: it reads the Parts table of docs/pipeline.md. pipe_layers.txt: DELETE | pipeguard.sh |
| BUILDCACHE pm_queue_collapse.sh, "cache input id" audit trigger | DELETE (the tools tree changes on 54 of 73 merges, FACT) | none needed |
| TOOLDET CACHECHECK grep (nd_host_test.sh:358) | KEEP inside `pm test` | tooldet.sh |
| ROOTOWN chown traps | KEEP. fix_owner.sh (one-time repair): DELETE | dockeruser.sh |
| rowloop.sh, clean_cache.sh, mkrow.py, dedupe_runs.py, c01.sh | DELETE (no caller in code, FACT git grep) | none |

DELETE table, other kinds. S8 deletes each. The coder greps every reader first.

| Kind | Items |
|---|---|
| env vars | PM_HOSTSEL (now `--all`), PM_HOST_SLOTS, PM_BUILD_SLOTS, PM_JOB_CPUS, PM_CPU_LOW_CAP, PM_GEN_JOBS, PM_BUILD_JOBS, POSTMERGE_BG, POST_MERGE, PM_STEP_GEN, PM_STEP_PREBUILD, PM_STEP_CHECK, PM_STEP_HOST, PM_SMOKE_E2E, PM_SMOKE_FAIL, PM_POSTMERGE_FAIL (push_3ds.sh:174) |
| FAIL file readers | merge_row.sh:45-48, mergeq.py:118, push_3ds.sh:172-178, pipe_doctor.sh:10, postmerge_bg.sh:73-80, pipeline/run.sh stage failfile, 3ds/tests/postmerge |
| tests | 3ds/tests/postmerge, buildlock, volhost (if only the old paths), seeds failfile and smokefail of pipeline/run.sh |
| docs | docs/handoff/plan_buildspeed.md, build_pipeline.md, plan_pipe.md, plan_fastloop.md, ws_PIPE2.md: replaced by docs/pipeline.md |
| files | host_times.txt at the repo root (HOSTSPEED) moves to 3ds/logs/ |
| branches | 105 branches merged into main (FACT `git branch --merged`): delete. 36 unmerged: list to the user, default delete after 7 days |
| worktrees | 101 worktrees, 98 folders in build3ds/wt, build3ds 33 GB (FACT): wt_gc --apply for every merged branch |

## 4. Migration (each step: one coder, Sonnet: shell semantics over many files, per the brief)

| Step | Row (owner) | Files (disjoint) | Acceptance command and number |
|---|---|---|---|
| S0 | orchestrator | merge PIPEGUARD ddb4bdfa53 (5 new files) | `sh 3ds/tests/host.d/pipeguard.sh` passes |
| S1 | PIPE3A | merge_row.sh (drop :44-48 refusal and :196-204 queue), mergeq.py:118, push_3ds.sh:172-178 | `sh 3ds/tests/pipeline/run.sh all` passes. A 1-line row merges in 60 s or less (GUESS) |
| S2 | PIPE3A | merge_row.sh new step 4c, fixture.sh:22 (copy `git ls-files 3ds/tools 3ds/pm`), new seed brokenfixture | seed: a fixture without a called script gives exit 11, main unchanged. Gate 180 s or less |
| S3 | PIPE3B | build_key.py:277-296, readtrace.c, readkey.sh, build.sh:100-108,355-358,447,450 | new host.d genkey.sh: a new file in 3ds/tools hits both generators. No-change `pm build` 20 s or less |
| S4 | PIPE3C (HOSTSPEED tip) | nd_host_test.sh, hostsel.py, hostd_unit.sh, host_sched.py, Dockerfile.host, host.d inline units | affected run 5 s, `--all` 30 s with a free pool. Zero preload lines. Needs the S3 readtrace commit |
| S5 | PIPE3D (BUILDCACHE tip) | cpu_pool.sh, build_slot.sh, run_azahar.sh:20 (no edit to build.sh: the pool exports the jobs count) | 3 lanes build at once: core wait 30 s or less (pipe_times.jsonl) |
| S6 | PIPE3E | new pm.d/audit.sh. Delete post_merge.sh, postmerge_bg.sh, pm_smoke.sh, 3ds/tests/postmerge | audit runs once on main and writes audit.json. A seeded cold mismatch reports FAIL, the next merge still lands |
| S7 | PIPE3F | new 3ds/pm, docs/pipeline.md (under 100 lines), host.d pmdoc.sh, git mv of internal parts to 3ds/tools/pm.d (ws_PIPE3.patch for the caller edits) | pmdoc.sh: a flag in code and not in the doc fails, and the reverse (seeded both ways) |
| S8 | PIPE3G + orchestrator | the DELETE tables | `git grep` of each deleted name gives 0 hits. pipe_layers.py passes |
| S9 | orchestrator | none | ASSETS5 and ASSETS10 land with `pm gate`. Seconds from start to done: 180 s or less each, with 2 other lanes busy |

Order: S0, S1, S2 first (one day). Then S3, S5, S6 in parallel (3 coders). S4 after the S3 readtrace commit. S7 after S1-S6. S8, S9 last.
Pause: no feature coder pauses. Only the step owner edits a file of its step. BUILDCACHE and HOSTSPEED stop their own plans and continue as S5 and S4.
Feature rows that edit a pipeline file wait for S7 or merge before it.

## 5. Anti-deterioration in code (the gate runs all of it)

1. Budget: `pm gate` writes each stage to pipe_times.jsonl. pipe_budget.py prints OVER and the gate fails. The budget covers work time (stage minus core wait). A core wait over 30 s is a scheduler fault in `pm status`.
2. Fixtures copy every tracked pipeline file (`git ls-files`). A host test fails on a hand copy list (`cp .*3ds/tools/` in 3ds/tests).
3. Parts map: docs/pipeline.md has a Parts table (file, owner row, test). pipe_layers.py fails on a pm.d file without a row, a row without a test file, or more parts than the cap. The cap is the count at the end of S8. A new part must delete one.
4. Doc drift: pmdoc.sh compares `pm <cmd> --help` with docs/pipeline.md in both directions.
5. Owner: `pm gate <row>` refuses (exit 12) a row that edits a pipeline file that its page ws_<row>.md does not name.
6. Cache honesty: the daily audit. A FAIL makes `pm gate` use `--nocache` until a pass. It never blocks a merge.
