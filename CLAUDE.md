# papermario-3ds-port rules

Orchestrator: read docs/handoff/orchestrator_rules.md at the start and after every compaction. Code agents: read your goal page
(docs/handoff/ws_<id>.md) first, then this file only. Update the rule that covers a topic first; add a new line only when no rule covers it. No dates, no incident stories: git is the log.

1. BUGS. A fault or a state the user reports (the game runs, the console is online, FTP or the netloader is open) is fact: never
   probe it to doubt it. When a tool cannot reach a reported state, read the tool and the game code for the cause. Read the code
   (producer, state, draw call, pixel) to a file, line and value. Fix each path that can cause it.
   CONSOLE LINK: the user's word that the console, the network, FTP or the netloader works is fact, and it stays fact for the whole task.
   NEVER name the user's setup (network, Wi-Fi, mesh, router, band, power save, console state) as the cause of a failed connect, and never
   tell the user to change it. A failed connect is a fault of the tool or the command: read the tool and the code (rule 1). Use
   `python3 3ds/tools/devlink.py <ip> <devupdate args>` (retries 60 s, then runs devupdate.py). Probe TCP 5050 (game) and 5000 (FTP or
   FBI) on the /24, never ping. FTP on 5000 reads debug3ds.txt and log.txt even when 5050 refuses. Next tool call after "it is up" hits the console.
2. NO VISUAL CHECKS. No agent looks at a shot, describes a picture or counts pixels. Proof is the code read, the host unit tests
   (nd_host) and the mechanical byte compare (`bench.py base <bench>`, then `bench.py cmp <bench> --row <id>`).
3. TESTS. Coders run all tests. The oracle runs none. The main proof is the host unit tests
   (`sh 3ds/pm test`, seconds; `--unit NAME` for one unit; `--all` slow tier; docs/pipeline.md). "Nothing else changed" (no regression, byte-equal draw state, other callers unchanged) is proven by a host unit or integration test that runs both paths on recorded input, never by an Azahar run; a bench compare stays only for a path no host test can reach. TIERS: every commit = build, host tests, c0gate; a row gate = only the 1-2 benches
   the page names for the changed path (a pure deletion: 1); a wave gate = all 4 benches once per about 5 merged rows (bisect a wave
   DIFF over its rows). Every compare stays byte-exact. The emulator runs once per group of files, never per file. A gate costs at most
   1 build and 2 Azahar runs. Budget: 8 Azahar starts per task. Every run uses
   `python 3ds/tools/bench.py run <bench> --row <id> --why "<text>"` with PM_ROW=<id> and PM_LANE=<id>. A scenario has an
   until-line (a log event of the subject), ends within 5 s of it, and has a cap of 10-25 s (45 s max). A new scenario and its
   bench go in one commit.
   CAPTURE: before the user spends console time, run the same launch line once in Azahar:
   `python 3ds/tools/capture_check.py --row <id> --proof "<lines>" <push game words>`. Push only after CAPTURE CHECK OK. State
   each link in the hand-back (switch, sink, tool, proof line). Read the real command in the code, never its echo line.
   PUSH (orchestrator, on the user's word only): docs/handoff/push_runbook.md is the one source. `powershell -NoProfile -File 3ds/go.ps1 push <o|n> -ip <addr> -NoBuild -Seconds 75`. No broadcast probe
   (it fails on this PC). The user's word that the console is ready is fact. A probe or send failure is not a console state: read the log. Coders never touch the console.
   CONSOLE DEBUG MODE: installing a build on the console (push) needs the user's word each time. While the user says the console is available for debugging, the orchestrator uses it freely
   through ctr-devkit (`python3 3ds/tools/devlink.py <ip> ...`: ping, queue, loop, files, log, report, debug, supervisor, luma-dumps, restart, launch) for tests and diagnosis, with no further ask. The mode ends when the user says so.
4. TOOL FAULTS STOP THE GATE: a base run that fails or hangs, an abnormal exit, a stale build, a shot copy failure, two runs
   that disagree. Hand back the exact output. Never skip a scene, change the base or reset the budget to pass. A base comes
   only from `bench.py base`: two equal runs, or a copy the tool makes (same inputs; or adopted at a merge from a byte-equal
   row cmp, one full base per bench after 4 adoptions). Never copy or edit a base by hand. A row out of budget continues as a new row id
   (fresh budget) from the old branch tip; nobody edits test_budget.csv. Every compare is exact: one differing bit fails the
   gate, no rounding exception.
5. STOP RULE. Fix a mechanical fault of the goal page or of a tool yourself and note it in the commit. Any other failed gate or
   unexpected fact: the coder does not diagnose. Hand back to the orchestrator with the output path (an oracle only if the user
   allowed one); the orchestrator decides or starts a fix coder. At most 3 rounds per cause. Go on with a next group that does not depend on
   the answer. Hand back only when the task is done, when only the user can decide, or after 90 minutes without a commit.
6. WORK. One command per step: write a script, not many small commands (every command re-reads your whole context). Grep and
   read line ranges. Write tool output to build3ds/out/ of your own worktree and read the last 20 lines. Run builds and benches
   in the foreground (timeout up to 600000 ms); a build or host test that takes over 10 minutes goes to a background job, and the coder ends the turn with the last line `waiting for <job>`. Never poll (loops and tail --pid are blocked by a hook). A job the harness moved to the
   background: end your turn with the last line `waiting for <job>`. The harness notice wakes you (FACT: waiting in a loop is blocked, so
   waiting inside a turn is not possible). Stop every background task you start. Hand back with ONE
   SubagentHandback message (commit hash, gate values, counter change) and one short last line. No hand-back file.
7. CODE. Commit each finished piece (changed files only). No feature toggles, no stubs, no git push, no git stash. Claude
   attribution lines in commits are allowed. Debug tools may stay. Untested code stays on a branch. Follow
   docs/handoff/hw_guidelines.md (ARM11: hot loops fit 16 KB L1, no division, no double, sequential access).
8. WORKTREES. One per agent: build3ds/wt/<id>, branch <id>, made by `sh 3ds/tools/wt_new.sh <id> [<from>]` (never by hand). The orchestrator merges and cleans up. Workstreams own disjoint
   directories, so merges do not conflict. Windows: repo-relative paths, the .ps1 tools, Git Bash for sh tools. build.sh
   generates map_restore_table.c and map_restore*.ld (never committed). Never edit a shared registry (gen_gfx_tab.sh GCONV_SRC
   lines, azt_scenarios.json, bench_defs.json) unless the goal page says so. Do not merge main into your branch unless told.
9. DOCS. State lives in a few files, edited in place. Git history is the log. The commit that completes a task deletes its goal
   page. Numbers go into the bench database (runs.jsonl is append-only), not into prose. Only the oracle and the orchestrator
   add a docs/handoff file. `ls docs/handoff` is the index.
10. CLEAN MAIN. The main folder has no uncommitted or untracked files. Every file is committed or listed in .gitignore.
