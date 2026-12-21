# PIPE2: the build pipeline, one design (spec for BUILDCACHE, HOSTSPEED, MERGEQ)

Owner order: no workarounds. A standard CI shape: incremental cached build, cached tests, tiers, one scheduler, one status view.
Delete this file in the commit that completes the last item.

## Gates (what runs when)

| Tier | Runs | Content | Budget |
|---|---|---|---|
| FAST (every commit, every merge) | the coder, merge_row.sh | incremental build + the host units whose inputs changed (result cache keyed by input hash) + c0gate | build under 90 s, tests under 30 s, no cold build, no full test set |
| ROW (a row gate) | the coder | the 1-2 benches the goal page names | unchanged |
| AUDIT (async, report only, once per day or when a cache-key input changed) | postmerge_bg.sh on the newest main commit only | cold build with no cache, byte-equal to the cached build; ALL host units (PM_HOSTSEL=all); one shots bench | any time, never blocks a merge or a build |

An AUDIT failure writes postmerge_FAIL.txt (unchanged rule: nobody edits it) and opens a fix task. Only a failed audit blocks merges.

## Cache rules (one cache, every lane)

1. One shared ccache volume and one shared generator cache for all worktrees and the audit. Keys hold input CONTENT only: no path, no time, no commit hash, no build number.
2. The build number time tag (boot-line proof) is written AFTER the link into the final binary, or into one tiny object. It is never part of build_key. A no-change rebuild relinks nothing and finishes under 20 s.
3. The CIA is cached by the hash of its inputs. Equal inputs copy the stored CIA.
4. Host test result cache (hostsel): a unit is skipped when the hash of its read set (trace, verified by shim) is unchanged. A trace with a preload error is invalid: the unit fails.
5. The audit proves the caches honest: cold build equals cached build, all units pass with the cache off.

## Scheduler (one queue, priorities, no starvation)

- One pool sized from nproc. Priority: build and merge gate, then row gate, then host tests, then audit. A waiting higher job blocks new grants to a lower one.
- A coder runs only the affected units (FAST), never the full set. The full set is the audit's job.
- Host test run: one scheduler with a token pool, shared objects compiled once per flag set, longest unit first, every unit always writes rc and seconds, gate "ran N of M" fails when N < M.

## Merge queue (a tracked tool, not an untracked script)

3ds/tools/mergeq.py replaces build3ds/out/mergeq/run.py: reads a rows list, merges each row with merge_row.sh, merges main into a conflicting row, stops with a reason, and writes ONE status file build3ds/out/status.json (state, row, last result, time of last heartbeat, pid). A stale heartbeat (over 2 min) is a fault the orchestrator reads on every wake. The queue does not wait on the audit.

## Work split

- BUILDCACHE (branch BUILDCACHE): cache rules 1-3, scheduler priority and pool size, merge_row.sh and post_merge*.sh to the tier table (FAST gate at merge, async daily AUDIT, newest-commit only).
- HOSTSPEED (branch HOSTSPEED): cache rule 4, the host test scheduler, 30 s full set, the LD_PRELOAD fault.
- MERGEQ (new branch): mergeq.py and status.json, the heartbeat check, a seeded test per stop reason (conflict, kit conflict, post-merge FAIL, killed process).

## Done when (numbers go in runs.jsonl, not here)

A merge of a one-line change runs: incremental build, affected tests, merge, in under 3 minutes while two other lanes run. The audit runs once and passes. The status file shows each step. No step waits on a held core while another job idles.

## The one goal (owner order, 2026-12-21)

A change lands on main only if the merged result passes a gate that finishes in 3 minutes or less. Nothing slow sits in front of a merge. Nothing broken lands.

Acceptance (all measured on this PC with two other lanes running; numbers go to runs.jsonl):
1. A seeded broken change (a fixture that lacks a script a tool calls) is refused by merge_row.sh, main is reset, exit 11. Result: main never held the break.
2. A one-line change merges end to end in 3 minutes or less: incremental build, affected host units, pipeline and kit tests, c0gate.
3. A no-change rebuild is under 20 s. A first build in a new worktree hits every cache (generators, gconv, ccache) and is under 2 minutes of compile.
4. The full host set (audit) is 30 s or less with a free pool; the default affected run is 5 s or less.
5. Builds and the merge gate get cores before host tests and audits; no build waits more than 30 s for cores.
6. The audit runs once per day on the newest commit and reports; the merge queue never waits for it.
7. mergeq_check.sh prints OK on every wake; a dead waiter or a stale heartbeat prints FAULT.

## PIPEGUARD: the build system prevents its own deterioration (owner order)

The pipeline must refuse to get slower or more fragile, in code, not by promise.
1. Timing budget in code: every gate stage writes its seconds to build3ds/out/pipe_times.jsonl (stage, seconds, commit, load average, cores waited). A tracked file 3ds/logs/pipe_budget.csv holds one budget per stage (fast gate total 180 s, build 90 s, host affected 30 s, full host set 30 s, no-change rebuild 20 s, core wait 30 s). 3ds/tools/pipe_budget.py compares the last run with the budget and prints OVER <stage> <seconds> <budget>. The merge gate fails on OVER: the change that made the pipeline slower does not land. A budget rises only in a commit that edits the csv with the reason in the message.
2. Fragility guard in code: any commit that touches 3ds/tools, 3ds/tests, docker or build.sh must pass pipeline e2e (run.sh all) and kitguard in the gate. A tool that calls a script no fixture copies fails the fixture-completeness test (fixtures copy every tracked tool).
3. Layer guard in code: 3ds/tools/pipe_layers.py counts the pipeline components (named layers, caches, audits, pools) from one tracked list 3ds/logs/pipe_layers.txt; a commit that adds a layer must add its line with owner, purpose and the test that proves it; a layer with no test, or a cache with no cachecheck, fails the gate. The list is the map of the system.
4. Health line: pipe_budget.py --status prints one line (gate seconds, load, queue, FAIL file, waiter OK) that the orchestrator runs on every wake and the status.json carries.
Host tests for each rule: a seeded slow stage must give OVER; a seeded fixture missing a tool script must fail; a layer without a test must fail.

## Parallel work is a requirement (owner order)

Parallel agents (up to the cap of 3 working at once, more waiting on their own jobs) worked before and must work now. Acceptance 8: with 3 agents each running their own build and affected tests, every gate keeps its budget (fast gate under 180 s, core wait under 30 s). The pipeline absorbs the parallel load by design: priority for builds, affected-only tests, shared caches. It never asks agents to stop working.
