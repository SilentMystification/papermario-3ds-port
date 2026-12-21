# Orchestrator hand-off: next session

Delete this file when section 3 is empty.

## 1. State (FACT, 2026-12-21 23:50 JST)

- The merge pipeline is fixed. Entry point: `sh 3ds/pm` (build, test, gate, audit, status; `--help` each). Docs: `docs/pipeline.md`.
- A merge is `sh 3ds/pm gate <ROW>` (= `3ds/tools/merge_row.sh`, 100 lines): throwaway worktree, `git merge --no-ff`, gate (build, c0gate, host FAST tier, pipeline and kitguard tests only when tools, tests, kit, build.sh or docker change), then fast-forward main. A failing gate leaves main unchanged.
- Measured gates on a quiet machine: one-line source change 58 s; tools change 65 s. Under load from 2 agents: 87 to 145 s. Start state of this session was 861 s.
- Host tests: FAST tier (every unit 1 s or less) in the gate; SLOW tier only with `--all` and in the daily audit (`3ds/tools/pm.d/audit.sh`, report only, never blocks).
- Bench data (`runs.jsonl`, `test_budget.csv`) lives in `build3ds/store/` outside git.
- Kit rule: a row never carries its own kit commit. Land the kit change on the kit main first, then move the gitlink. The gate refuses otherwise (exit 9).
- Exit codes of merge_row: 0 ok, 2 refused, 3 conflict, 9 kit commit not on kit main, 10 kit checkout, 11 gate failed.
- READ THE RESULT FILE right after you start a merge (`build3ds/out/merge_<ROW>.txt`, last line `rc=`). A conflict exits in seconds.

## 2. Done this session

PIPE3A-C,E (gate, content keys, host keys, audit), PIPE4 (simple merge), PIPE5 (host tiers), PIPE6 (pipeline tests 304 s to 14 s), PIPE7 (`3ds/pm`, docs), PIPE8 (deletes: 42 dead scripts, 53 branches, 9 worktrees, 2.5 GB), FORESTFX/FORESTFX2 (culling, winding sign), FLKRX/FLKRX2 (pairing by spawn serial: fire flower, HUD, effects), ASSETS5/10, REGION2.

## 3. Open

1. Console check of the fixes (needs the user's word for a push): Forever Forest culling and rotating square, shadows, HUD flicker, fire particles. Not proven on hardware.
2. Unmerged branches: `docs/handoff/unmerged_branches.md` lists 29. Default: delete after 2026-12-28 unless the user keeps them.
3. Pointer-key pairing (same class as FLKRX2) still in `src/entity.c`, `item_entity.c`, `sprite.c`, `imgfx.c`, `windows.c`.
4. O3DS RAM margin 38 KB (below the 256 KB safety line; memcheck warns, build still passes).
5. FAST host tier cold with cache off: 97 s (target 20 s). Fresh worktree: 12 s. gfx table is the cost.
6. Env vars still live: see `docs/handoff/pipeline_env.md`. Internal scripts not moved to `pm.d` yet.
7. REGION2: 50 Hz display cadence not wired; per-region `rom_remap` parked (`ws_REGION2.md`).

## 3b. RAM design and lag work (FACT, 2026-12-22 04:10 JST, main d817df3471 builds; binchk ok)

Merged: HOSTFAIL1 (failing unit now fails the run), LAG1M (map-change timing message, 256 KB shape reads, SD probe `sdprobe.txt`), LAG1W (winding cached per palette entry; host harness copies the batch rule, not the real GPU stream), ASSETS11 (x87 vs SSE fix, lite boot ROM path), BUDGET2-8 (hot class, map cache wired, runtime caps, scenario `mapcache_return`: returns hit), STREAM1-6 (resident plan, ROM block cache, hot ranges 636 KB, warm worker, no render-thread SD read).
In flight: SDPACK1 (one pack per map; row gate = spot_mac01_det byte compare), STREAM8 (song sample table from an emulator run, then host unit).
Next rows: UI joins (msg, pause, filemenu, logos, level_up, inspect_icon, charset; ROM start = ld __romPos sums); texture slots per map-to-area join; neighbour distance 2+ prefetch; console numbers (SD MB/s, map-change ms) decide the next lag step.
Not proven on a device: all ROM streaming code, the warm worker, the pack reader. First O3DS boot test needs the user.
O3DS memcheck margin now 198 KB (safety 256 KB).

## 4. Rules that cost time this session

- Never end a turn with idle agents and no next action. Max 3 agents, a waiting agent counts. Stop an agent only after a handoff.
- A user report is fact. Never blame the user's setup. Push only on the user's word.
