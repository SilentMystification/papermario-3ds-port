# Pipeline and kitguard test costs (PIPE6)

Numbers: FACT = measured on this PC (load 2 to 5 of 16). GUESS = estimate. Commands: `sh 3ds/tests/pipeline/run.sh all`, `sh 3ds/tests/kitguard/run.sh`.

## Cause

FACT: each fixture copied every tracked file of 3ds/tools with one `mkdir` and one `cp` per file (868 files).
`fx_copy_tools` took 6.6 s per call. A full pipeline run calls it 3 times (setup 1, brokenfixture 2 for fixcheck.sh). Kitguard calls it 5 times (one mkrepo per case).
The fix is one `xargs -0 cp --parents` for the whole list: 0.056 s per call.

## Table: cases and stages

Before = one real run, stage times from `PT_TIMES` (FACT, before the fix). After = same run after the fix (FACT).

| case | before s | after s | why |
|---|---|---|---|
| setup (kit repo, main fixture) | 6.22 | 0.32 | pt_main copied 868 tool files one by one. Fixed by the cp list. |
| dirty | 0.25 | 0.25 | one merge_row refusal, no copy |
| lostkit | 0.04 | 0.04 | refusal before any worktree |
| merge | 0.18 | 0.17 | one merge_row (git worktree, merge, ff) |
| gatefail | 0.37 | 0.37 | merge_row with a stub gate that fails |
| brokenfixture | 12.75 | 0.28 | two merge_row calls, each ran fixcheck.sh, which copied 868 files (6.3 s each). Fixed by the cp list. |
| gatescope | 0.80 | 0.80 | two merge_row calls (src scope, tools scope), stub gates |
| failfile | 0.68 | 0.68 | wt_new and merge_row |
| runner | 0.52 | 0.52 | postmerge_bg.sh runner with stub post_merge steps |
| cache | 0.48 | 0.48 | gencache.sh put and get |
| key | 0.05 | 0.05 | build_key.py one call |
| wtgc | 0.10 | 0.10 | wt_gc.sh dry run and apply |
| hostrun | 0.74 | 0.74 | hostd_unit.sh: one unit killed by a 1 s cap (sleep 5), two runs in parallel |
| preload | 1.16 | 1.16 | host_sched.py with a stub runner; python start is most of it |
| seeds (12, each a full run) | 4 to 6 each (after) | | Each seed stops at its stage. Seed cost = real run up to the seed. |

Real run total: about 24 s before, 7.1 s after (sequential, FACT).

## Table: suites

| suite | before s | after s | note |
|---|---|---|---|
| `pipeline/run.sh all` (real run + 9 seeds, after main e373824058) | 271 s (merge gate, FACT, from the task) | 6.1 s with 13 workers (FACT, one run after the merge; 11.2 s before the merge with 12 seeds); 9 of 9 seeds caught | Seeds run in parallel (xargs -P 13). A cpu pool grant would wait behind build jobs of class build, so the pool is not used here. |
| `kitguard/run.sh` (5 cases) | 32.7 s (FACT, one run) | 3.0 to 3.3 s (FACT) | mkrepo called fx_copy_tools per case. Per case after: a 0.7 to 1.2 s (trace, GUESS on overhead). |
| `pipeline/kit.sh` (not in the merge gate; host all tier only) | 57 s (comment in nd_host_test.sh:250) | 5.1 s (FACT) | not in the gate scope |
| `pipeline/doctor.sh`, `pipeline/fixtools.sh` (not in the gate) | - | 0.72 s, 0.46 s (FACT) | not in the gate scope |
| `mergerow/run.sh` (10 cases, not in the gate scope) | - | 1.2 s (FACT) | 10/10 PASS |

## Over 10 s

FACT: `pipeline/run.sh all` takes 6.1 s with 13 workers after the merge (11.2 s with 12 seeds before it). No suite is over 10 s now.
Its critical path is the longest run, about 5 to 6 s alone (seeds setE, norc, nopre), plus the load of the other runs.
The per-run cost is process and git start-up (about 60 git and python calls per run). GUESS: a further cut needs a shared template repo per run. Not done here.

## Seeds

Every seed on main still fails at its stage: 9 of 9 (dirty, brokenfixture, nokitmain, stale, otherkit, wtgc, setE, norc, nopre).
Main removed the post-merge routes and the sharedtmp seed, so no run uses the fixed /tmp folder.
