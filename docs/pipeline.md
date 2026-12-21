# Pipeline: `sh 3ds/pm`

One entry point: `sh 3ds/pm <command> [flags]`. Every command has `--help`. Run it from any folder of the repo.
The host unit `3ds/tests/host.d/pmdoc.sh` fails when this file, `sh 3ds/pm --help` and the code disagree on flags, exit codes or env vars.

## Commands

| Command | Runs | Flags |
|---|---|---|
| `build` | `sh 3ds/build.sh` with PM_ROW and PM_LANE set (defaults: the branch name; PM_LANE = PM_ROW) | `--row R`, `--lane L`; other args go to build.sh |
| `test` | `sh 3ds/tools/nd_host_test.sh` (host units in the host image) | `--all`, `--unit NAME` |
| `gate <row>` | `sh 3ds/tools/merge_row.sh <row>`: merge into main, then the gate on the merged tree | none (one row) |
| `audit` | `sh 3ds/tools/pm.d/audit.sh`: slow host tier, pipeline tests, kitguard on the newest main | `--now`, `--status`, `--nocache` |
| `status` | one screen: main commit, dirty files, running jobs, last gate stages, last audit, cache state | none |

- `build`: the lane output folder is `build3ds/lane-<PM_LANE>/`.
- `test --all`: every unit, the SLOW tier too. Without it the FAST tier runs (`# HOSTTIER:` line 2 of each host.d script).
- `test --unit NAME`: one unit. NAME is a host.d script name without `.sh` (for example `pmdoc`), or `inline`. It runs with no cache.
- `gate <row>`: run in the main folder with main clean. main moves (fast-forward) only when every stage passes.
- `audit` (no flag): runs once per day and skips when it ran today. `--now` runs at once. Report only: it never blocks a merge.
- `status` reads `build3ds/out/merge_time_<row>.txt` (last gate stage seconds), `build3ds/out/merge_fg_host_*.txt` (host cache line), `build3ds/out/audit.txt` (last audit) and `build3ds/out/gate_nocache`.

## Caches

| Cache | Where | Off switch |
|---|---|---|
| host unit results | `build3ds/hostsel/` (main folder) | `PM_CACHE=off` |
| host gfx table | `build3ds/hostgfx/` (main folder) | delete the folder |
| compiler cache | docker volume `pm3ds-ccache-<image id>` | none (new image: new volume) |
| shape outputs | docker volume `pm3ds-shape` (`pm3ds-shape-cold<pid>` with `PM_CACHE=off`) | `PM_CACHE=off` |
| assets | docker volume `pm3ds-assets-<AHASH>` | none (content key) |
| bench base | `build3ds/basebin/` (main folder) | `bench.py base` (bench bases only) |

## Env vars

| Variable | Meaning |
|---|---|
| `PM_ROW` | row id of the build and test lane (default: the branch name) |
| `PM_LANE` | lane id (default: PM_ROW) |
| `PM_CACHE` | `off`: no cache in build, test and gate (one cold run) |
| `PM_FG_BUILD` | gate build command (gate only, tests) |
| `PM_FG_C0` | gate c0gate command (gate only, tests) |
| `PM_FG_HOST` | gate host test command (gate only, tests) |
| `PM_FG_TESTS` | gate pipeline and kit command (gate only, tests) |
| `WT_GC` | wt_gc.sh replacement used by the gate (tests only) |
| `MR_GIT_TIMEOUT` | seconds per git call in the gate (default 120) |

## Exit codes

| Code | Meaning |
|---|---|
| 0 | ok (`gate`: merged; `audit`: ran or skipped) |
| 1 | a test failed (`test`) |
| 2 | usage error, or a gate refused: main dirty, branch missing, not on main, main moved during the gate |
| 3 | merge conflict: the conflict files are printed, main untouched |
| 9 | refused: a kit commit of the row is not on the kit main, main untouched |
| 10 | merged, but a kit folder of main is not at its gitlink (fix it with a submodule update) |
| 11 | refused: a gate stage failed, main untouched |

`build` and `test` return the exit code of the script they run (`build.sh`, `nd_host_test.sh`).

## A failed gate

- Exit 11 names the stage in the message: build, c0gate or host (tests: pipeline and kitguard).
- The stage output is `build3ds/out/merge_fg_<stage>_<row>.txt` (c0gate: `merge_fg_c0_<row>.txt`).
- main did not move. Fix the row on its branch, then run `sh 3ds/pm gate <row>` again.
- Exit 3: resolve the conflict in the row branch (merge main into it) and gate again.
- Exit 9 or 10: a kit commit must land on the kit main first. Then the gitlink moves in the row.

## Gate stages and time

`sh 3ds/pm gate <row>` runs: merge in a throwaway worktree, build (`build.sh`), c0gate (`c0gate.py`, must print `c0gate calls 0 interp 0 state 0`), host tests (`nd_host_test.sh`), and when a tool, test, kit, `build.sh` or docker file changed: pipeline and kitguard.
Stage seconds go to `build3ds/out/merge_time_<row>.txt` on a merged row. `sh 3ds/pm status` prints them.

## Audit

`sh 3ds/pm audit` runs the slow host tier, pipeline and kitguard on the newest main, once per day, at the lowest priority.
Result line: `build3ds/out/audit.txt` (`audit <day> <commit> PASS` or `FAIL <steps>`). A FAIL writes `build3ds/out/gate_nocache`: the next gate runs with `PM_CACHE=off` until a PASS removes it.
Step output: `build3ds/out/audit_<step>.txt`.
