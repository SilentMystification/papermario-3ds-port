# Orchestrator hand-off: next session

Written 2026-12-21 11:15 JST by the orchestrator, on the user's order "stop work, write a handoff".
Delete this file in the commit that finishes the last item of section 4.

## 0. Why the last session failed (read first)

The user was angry for one reason: the orchestrator ENDED TURNS WITH WORK LEFT. It did this at least four times.
Each time it wrote a status report as the last message. No coder was running. The user had said
"GET THE ASSET SPLIT DONE. DO NOT STOP." and "just keep working".

Rules that prevent a repeat. They are hard rules, not advice:

1. A turn may end only in one of three ways:
   (a) a coder is running on every open item in section 4 that has no blocker, up to the agent cap of 3;
   (b) every open item waits on a named outside process (a post-merge pid, a build job, the user's word), and the last message names that process and the file where its result appears;
   (c) the user told you to stop. (This file exists because of (c).)
   A status report with no running coder is a failure.
2. The first tool calls of every turn are: `date`, ListAgents, `tail -5 build3ds/out/postmerge_runner.txt`, `cat build3ds/out/mergeq/result.txt`. Then dispatch before you write any text to the user.
3. A coder that ends with "waiting for <job>" is NOT running. Read its output file. If the job is dead or done, start a new Haiku coder on the same branch with the next step. Do this at once.
4. When a merge queue or waiter script stops, read `build3ds/out/mergeq/result.txt` in the same turn, fix the cause, restart it. The last session lost 8 hours because the waiter stopped at 02:40 (a merge conflict) and nobody read result.txt until 11:08.
5. Answer a user question in the first lines of the reply. Then do the work in the same turn. Never answer and stop.
6. When the user says stop, run no tool at all except the one thing asked.
7. Never use `pkill -f` or `ps | awk` patterns. They killed the orchestrator's own shell twice (exit 144). Store pids in a file and kill by pid.

Standing user rules (all still in force): AUTO PUSH to the N3DS (192.168.8.221) when a build is ready and tested, never ask; never blame the user's network or console; Haiku coders only (Sonnet only after a Haiku coder is stuck on the same cause; no Opus, no oracle unless the user asks); max 3 agents at once; commits end with `Co-Authored-By: Claude Sonnet 5.5 <noreply@anthropic.com>`; no git stash, no git push; main stays clean; ASD-STE100 style in replies.

## 1. State of main (FACT at 11:15)

- main = `d8ad5ce3a8`, clean. It has the footer `#<build>-<region>` (5e4231880a, not built or run yet) and my `postmerge_bg.sh` kit fix (acce96a012).
- The console still runs main `13ad335f18` (N3DS). Nothing new is on it.
- The orchestrator stopped the merge waiter at the end of this session (pid file `build3ds/out/mergeq/pid.txt`). See section 2 to restart it.

## 2. Merge queue (the first job of the next session)

Script: `build3ds/out/mergeq/run.py` (untracked, gitignored). Config at the top: `TIP = "d4547398c3"`, `ROWS = ["PIPETEST", "KITGUARD", "CONSOLEQ1D", "ASSETS10", "ASSETS9", "FSFRONT", "ASSETGIT"]`.
It waits for TIP in `build3ds/out/postmerge_runner.txt` (`<TIP> end ... rc 0`) and no `build3ds/out/postmerge_FAIL.txt`, then runs `sh 3ds/tools/merge_row.sh <row>` for each row, then `build3ds/out/build_push.sh` (build main, push CIA to the N3DS). It writes `build3ds/out/mergeq/result.txt`. For ASSETGIT it backs up and restores the 26 game-derived files (it deletes them from main's tree).

Facts:
- Post-merge of `a89bf5578f` (PIPETEST tip) PASSED at 02:39 (rc 0). The old FAIL file for `d2eb9a5886` is gone.
- Merge of PIPETEST into main then failed with a conflict in `3ds/tools/postmerge_bg.sh` (main had my kit-checkout block, PIPETEST had a superset). I merged main into PIPETEST in `build3ds/wt/PIPETEST`: commit `d4547398c3` (kept PIPETEST's block, deleted `ws_PIPETEST.md`).
- I queued the full post-merge of `d4547398c3` (`postmerge_bg.sh --queue --full d4547398c3`, about 12 min). Result: `build3ds/out/postmerge_runner.txt`. The waiter had `TIP` set to it.
- The waiter was started at 11:09 (pid 4128342) and stopped by the orchestrator when the user ordered the stop. Check: `cat build3ds/out/mergeq/pid.txt; kill -0 $(cat build3ds/out/mergeq/pid.txt)`.

Next session steps:
1. `tail -5 build3ds/out/postmerge_runner.txt`. If `d4547398c3 end ... rc 0`: go to 3. If it failed: read `build3ds/out/post_merge_d4547398c3.txt`, start a Haiku coder on branch PIPETEST at once. If the job is not in the queue, requeue it.
2. Restart the waiter: `cd /home/andrew/Documents/GitHub/papermario-3ds-port; nohup python3 build3ds/out/mergeq/run.py > build3ds/out/mergeq/run.out 2>&1 & echo $! > build3ds/out/mergeq/pid.txt`.
3. Read `build3ds/out/mergeq/result.txt` after each wait. On "STOP at <row>": read the reason, fix it in that row's worktree (merge main into it, resolve), requeue post-merge on the new tip, set `TIP`, restart.
4. After the merges: verify `git -C libs/ctr-devkit rev-parse ctrq-until` = `f90ab0c1c3` and branch `ASSETS10-kit` exists.

## 3. Branches and tips (FACT)

| Row | Worktree | Tip | State |
|---|---|---|---|
| PIPETEST | build3ds/wt/PIPETEST | d4547398c3 | merge-ready, awaiting post-merge |
| KITGUARD | build3ds/wt/KITGUARD | a2b437284f | in queue |
| CONSOLEQ1D | build3ds/wt/CONSOLEQ1D | 7ae84b0739 | in queue (kit commit f90ab0c1c3 only in its module store; KITGUARD merges first) |
| ASSETS10 | build3ds/wt/ASSETS10 | e14c2c559f | in queue (kit commit 953e359 on ASSETS10-kit) |
| ASSETS9 | build3ds/wt/ASSETS9 | ff848d7865 | in queue |
| FSFRONT | build3ds/wt/FSFRONT | aa34178ad0 | in queue |
| ASSETGIT | build3ds/wt/ASSETGIT | 57b397cfe3 | in queue (script backs up game files) |
| ASSETS5 | build3ds/wt/ASSETS5 | 190dd0d30a | NOT done (section 4, item 1) |
| REGION2 | build3ds/wt/REGION2 | 3a31040833 | stopped on a decision (section 4, item 3) |
| CACHEFAIL | build3ds/wt/CACHEFAIL | d2eb9a5886 | superseded; its commits come through PIPETEST. Do not merge it by itself. |
| HOSTD2 | build3ds/wt/HOSTD2 | f1554dc461 | redundant. Do not merge. |

## 4. Open work, in priority order (the asset split is priority 1)

1. **ASSETS5 (asset split, HIGH PRIORITY, no coder is running).** Its last coder ended with "waiting for beik9u6nl", a dead job. Start a new Haiku coder (subagent `coder`, description starting `[Haiku coder]`) in `build3ds/wt/ASSETS5` with this brief:
   - Read `docs/handoff/ws_ASSETS5.md` and CLAUDE.md. Do not start over.
   - Azahar gate run 1 (forcesetup, empty data folder) made 489 maps. All 489 `.nds` files equal. 99 maps differ in `.seam` and `.dlc` (same size, a few bytes off by 1, example `arn_10_shape.seam` offsets 533 and 543). That run used VK_BITS 17. O3DS setup RAM is about 1.3 MB against a 114 KB margin (GUESS, an estimate).
   - Fix float determinism: `-ffp-contract=off`, the same libm replacements, the same float flags in the PC tool and the 3DS build. Prove it with a host unit test on recorded input.
   - Cut VK_BITS 17 to 13 and free `s.seen` before the dlc pass. Host test: byte-equal at 17 and 13 on `sam_11_shape`.
   - Build the bottom-screen progress "First-time setup: map N of M" plus the region key.
   - Rerun the Azahar gate once (forcesetup, empty data, `diff -rq` against the PC tool). Budget 2 Azahar starts. Report the O3DS RAM figure.
   - Commit each piece. Delete `ws_ASSETS5.md` in the last commit. One hand-back message.
   After it hands back: tell the user; merge via `merge_row.sh ASSETS5`; then push lite and full variants (`push_variant.sh`) and the data files (`push_data.py`) to the N3DS.
2. **Merge the queue (section 2)** and let the waiter push.
3. **REGION2** (all regions compatible; PAL option 25/30 fps game and 50/60 fps display). Real stop: the per-region `rom_remap` (`gen_rom_remap.py` is US-only) needs a PAL/JP trace or a derive rule. Not wired: `pm_main.c` `PM_VBLANKS_PER_STEP`, the options item (keys game_fps 25|30, disp_fps 50|60; PAL defaults 25/50), the 50 Hz display cadence. CN cannot build: the iQue ROM does not match the decomp checksum. Open questions are in `docs/handoff/user_questions.md` (O1 one binary per region, default; O2 runtime switch). Pick the defaults written there and start a coder; do not wait for the user.
4. **Worktree cleanup (user order).** `build3ds/wt` holds 98 worktrees and 31 GB. Run `sh 3ds/tools/wt_gc.sh` (dry run), read the list, then `--apply`. It keeps `.wt_keep` worktrees, unmerged branches and dirty ones. Do it after the merges land.
5. **Fixes into active branches (user order).** After the merge, tell each active coder (ASSETS5, REGION2, and any new one) to `git merge main` in its worktree so the pipeline fixes reach it. New worktrees come from `sh 3ds/tools/wt_new.sh <id>` and already carry them.
6. Delete `docs/handoff/ws_PIPETEST.md` on main if the merge did not remove it (commit `d4547398c3` removes it).
7. User checks on the console after the push: footer last line `#<build>-<region>`; Fullscreen on every screen before the save loads (logos, title, demo reel, file select, intro) with the chapter card kmr_22 still wide; plus the earlier list (FLICKER, SEAM, KAMEK, ISK02, MENUMEM, STATELEAK, FORESTBLACK, QUIZMO, SEED, MERLIN, WIDE-CHAPTER, SELECTDIM, DIMBG/FADE).
8. Unanswered user decisions (do not block on them): merge on the fast checks and run post-merge as a report (a rule change, needs the user's word); rewrite git history for the 26 game-derived files (not done); `LaunchIcon.png` stays tracked; O1 vs O2 region build.

## 5. Pipeline facts (so the merge block does not come back)

- Post-merge: `3ds/tools/postmerge_bg.sh --queue --full <commit>` runs `post_merge.sh` in the detached worktree `build3ds/wt/postmerge`. A failure writes `build3ds/out/postmerge_FAIL.txt`; `merge_row.sh` then exits 8. The file is removed only by a full pass on a newer commit that descends from the failed one. Never edit it by hand.
- Before a long run: `sh 3ds/tools/post_merge.sh --smoke` (stubs, under 2 minutes) and `sh 3ds/tools/pipe_doctor.sh` (disk, stale folders, `--fix`). Tests: `sh 3ds/tests/pipeline/run.sh all` and `sh 3ds/tools/nd_host_test.sh`.
- Seven faults in this stretch were all stale-copy faults (kit checkout per worktree, cache key vs kit commit, shared `/tmp` folders, rc bookkeeping under `set -e`, one env-prefix edit by the orchestrator). PIPETEST covers each with a seeded test. Do not edit the host runner lines by hand: change `3ds/tools/hostd_unit.sh` and run the pipeline tests.

## 6. Tool traps

- A hook may rewrite a Bash call (`rtk ...`). If a call is denied with "hook changed this call's input", send the exact quoted input once.
- A SendMessage is denied if another call in the same response changed. Send it alone.
- The no-poll hook blocks any command text that contains "sleep". The no-guess hook blocks some phrases ("log line", "reproduce").
- A foreground command must finish within 10 s of hook budget; run builds as background jobs and end the turn only under rule 1 of section 0.
