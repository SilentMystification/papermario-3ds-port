# Oracle handoff (edit in place; a fresh oracle reads this, then CLAUDE.md and .claude/agents/oracle.md)
State: main 10de5e0cfd. Queue: build3ds/out/dispatch_state.md (rewritten by the oracle at 9d5f91f8ef).
## Goal
- Display list epic: DONE. epic_status.sh at 9d5f91f8ef: listcen totals 0, elfgate func 0 data 0 gfxnames 0 (FACT).
- Now: user faults (verify_list.md section f), static RAM margin, then perf (better frame time on the O3DS, work spread over the cores).
- plan_perf.md, plan_60fps.md numbers are from build 7680 (20 Nov, before the walker removal): stale. A perf row needs plan_60fps Capture 1
  on the console first (user word). Azahar prof timers read 0.00 for c1g (plan_60fps.md 5).
## Tools on main
- `python3 3ds/tools/c0gate.py <elf>`; `sh 3ds/tools/epic_status.sh`; `sh 3ds/tools/nd_host_test.sh` (timeout 600000).
- `bench.py base <bench> --commit $(git merge-base HEAD main) --row <id>` (base reads the bench speed of the current tree: bench.py:2222, :1400),
  `bench.py run a,b --row <id> --why "<t>"` (a list shares one speed), `bench.py cmp <bench> --row <id>`. Linux runs go through run_azahar.sh (BENCHLX).
- Base store: build3ds/basecache/<commit>/<bench>. Build lane output: build3ds/lane-<LANE>/ (pm_3ds.elf, memcheck_line.txt).
- memcheck: `memcheck: static <KB> margin <KB> device o3ds_xl` in the build output; formula 3ds/tools/mem_budget.json.
## Open work
1. Rows queued (Haiku, pages on main): BTLDET (xfer_bexit_det speed turbo, base), MEMCUT (pm_log.c:22 RING 128 KB), BTLCEN (battle xfer census).
2. After BTLCEN: next battle page from its xfer lines. Rule: the longest step names the cost (xfer6 rom/yay/tex/mdl/dlc). tex high: battle
   texture warm (nd_warm.c, COINTEX2 table 64 entries); rom/yay high: a file BTLSTG does not stage (pm_prefetch.c BS_N 8, BS_TOTAL 0x60000).
3. Static RAM: after MEMCUT, the next largest static buffers (ship_build.txt): heaps3.o 3010 KB, heaps.o 468, texture_memory.o 416,
   nd_model.o mc_keyw 368 (hot cache), D_80164000 257 (DisplayContext[2], matrixStack 0x800 x 64 B, no overflow check: never shrink blind),
   pm_log slots 256 (lap shift 10 = SLOTS 1024, pm_log.c:500-514), gBackgroundImage 256, gMapShapeData 256, D_80200000 224 (pm_map.c:37).
4. Unmerged: AZQ (AZSLOT, ready), WAKE60 and SBK1old (superseded), lane-c (parked SWEEP). ws_GD7 waits for the user's Sonnet yes.
5. QTM (user goal: every FCRAM contention source to QTM): the 2 MiB is full: 1983488 of 2097152 bytes (pm_gpu.c:296-298). A new QTM move needs
   a swap with a smaller user of the QTM.
## Design facts (FACT code read)
- Shots: shotwin=<first>:<count>:<step> counts pm_frame_count (pm_gpu.c:2323-2356); shot frames wait for the previous frame (BENCHRACE).
- det runs serial (pm_main.c:599 lp_serial): a det scene takes longer than its plain twin. Use speed turbo for long det benches.
- pm_log ring feeds only the live socket (pm_log.c:98-125); log.txt is fb. Log slots: 1024 x 256 B, the state word holds lap = pos >> 10.
- Battle staging: pm_btl_prefetch_files (pm_map.c) at the encounter start; pm_prefetch.c slots with claim; spr_load_sprite takes a slot.
## Facts that cost time
- Sources are CRLF in most files (pm_log.c is LF). Git Bash `sed -i` turns CRLF into LF: pages say `sed -b -i` or the Edit tool.
- The Bash default timeout is 120 s. Builds and host tests need `timeout: 600000`. bench.py run does not build: build first.
- Worktrees: `git submodule update --init libs/ctr-devkit` before a build (the submodule is empty in a new worktree).
- Every test_budget.csv end line holds the run result (timeout, matched): read it before guessing a bench fault.
- runs.jsonl records keep log_path, wall_s and metrics; a deleted worktree takes its run logs with it.
- The main checkout moves while an oracle reads (merges): grep line numbers again before a page is released.
- Oracles cannot start coders unless the prompt says COACH: the orchestrator starts them.
## What to do first
1. `git log --oneline -15`; read dispatch_state.md. Answer coder questions (SendMessage, 10 lines).
2. When BTLCEN hands back: write the next battle page by rule 2 above.
