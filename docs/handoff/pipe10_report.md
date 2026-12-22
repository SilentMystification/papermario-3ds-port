# PIPE10 pipeline audit

Source of seconds: build3ds/out/merge_time_<row>.txt (38 files, FACT). Host unit cache: build3ds/out/merge_fg_host_*.txt (48 files, FACT). No host_times.txt exists (FACT). Other seconds: OPEN.

Gate stage order (merge_row.sh): merge, KIT check, gate build, c0gate, host, tests. Each stage waits for the one before it.

| Rank | Change | file:line | Seconds saved | Fix | Size |
|---|---|---|---|---|---|
| 1 | Run host and tests in parallel with build | merge_row.sh:80-89 | FACT: min(build, host+tests) per gate; CULL3 build 62, host 34, tests 19 (118 total) | Start host and tests in background, wait, then c0gate | M |
| 2 | "main moved" refusal re-runs the whole gate | merge_row.sh:91-93 | FACT: a merged gate takes 67 to 234 s total (merge_time files) | Land docs/handoff-only main commits without a re-gate; else ff and re-run c0gate only | S |
| 3 | Conflicts found only after worktree and merge | merge_row.sh:52-57 | FACT: a conflict costs the worktree setup; a gate run after a conflict is OPEN | git merge-tree pre-check before the gate; print files at once | S |
| 4 | memcheck OVER prints on every build, gates nothing | build.sh:338-339, 355, 538 | OPEN (print only, no time) | Print one line; fail gate only when margin drops below parent margin | S |
| 5 | Console build rebuilds the gate tree | build3ds/out/build_only.sh:4-7 (untracked) | FACT build 44 to 127 s per build (merge_time); repeat cost OPEN | PIPE9 artifact cache keyed by tree hash | L |
| 6 | Test sleeps | tests/cpupool/run.sh:15-67, azslot/run.sh:50,76-77, buildlock/run.sh:16, host.d/mergeq.sh:84, tests/push/run.sh:84 | OPEN per run | TESTSPEED1 (fixed timers to events) | S |
| 7 | Docker starts per build | build.sh:143 (one per generator), 173 (shape), 273 (asset check), 400 (workspace) | OPEN per start; FACT 18 docker calls in build.sh | Merge generator runs into one container | M |
| 8 | Dead rows | git worktree list: 108 entries (FACT); branches merged into main: 72 (FACT); branch tip older than 7 days: 34 (FACT) | OPEN (disk and listing time) | wt_gc on merged rows and rows older than 7 days | S |
| 9 | Hook rewrites Bash | ~/.claude/settings.json PreToolUse "rtk hook claude" (FACT); .claude/settings.json no_poll_hook.js on Bash (FACT) | OPEN per call | Exclude pipeline commands from rewrite; read hook rule text | S |
| 10 | Host cache | build3ds/hostsel: 7260 hit, 0 miss across 48 gate host files (FACT) | 0 (already cached) | none | - |

Other facts:
- ccache hit rate: OPEN (no stored counter read).
- Shape and asset cache hit rate: OPEN.
- Scripts outside git in build3ds/out/*.sh (FACT, 21): accept1.sh build_only.sh build_push.sh build_push_fx.sh build_ready.sh deploy_main.sh gate_main.sh handoff_row.sh merge_all.sh merge_and_push.sh merge_assets.sh merge_batch.sh merge_batch2.sh merge_row_pipe3a.sh merge_row_pipe4.sh merge_seed6.sh merge_tooldet3.sh push_after_build.sh push_fx2.sh rj.sh.
- Daily audit: build3ds/out/audit.txt reads "audit 2026-12-22 21bcdc1a53 PASS" (FACT). Runs before today: OPEN.
- Fixed timers: devlink.py:29 sleep 1 per retry, 60 s total (FACT). go.ps1: no sleep found (FACT).
- Docker start per run: OPEN in seconds.
- Tests run serially under one host script (nd_host_test.sh): no fixed timer found (FACT).
