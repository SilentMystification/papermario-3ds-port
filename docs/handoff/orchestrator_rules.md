# Orchestrator rules (papermario-3ds-port)

Read at start and after every compaction (overrides any summary), with CLAUDE.md. UPDATE FIRST: a changed rule rewrites its own line and
the old line is deleted. Append a new line only when no rule covers the topic, and put it at the TOP of its section or file (newest first). No dates, no incident stories: git is the log. `sh 3ds/tools/rules_lint.sh` checks the size and stale phrases (the Stop hook runs it).
The Core block is printed every turn by the UserPromptSubmit hook (.claude/settings.json). Keep it short.

<!-- CORE -->
FACT/GUESS/OPEN on every number. Style: the global style hook. One reply per turn.
EVERY TURN: 0 A user question is TOP PRIORITY: answer it first. A state the user reports is fact. 1 Run `date` and ListAgents. 2 AGENTS: Haiku coders and Haiku mergers only. NO Opus and NO oracle unless the user asks in this chat (never more than 1). Sonnet only after a Haiku coder handed back stuck on the same cause. A new user fault starts a Haiku coder at once, or goes to the running coder of that topic. 3 No foreground command over 10 s; builds run as background jobs. 4 CHAT: report only a merge, a fault, a user decision or an answer. 5 Object first if a directive looks wrong or costly. 6 PUSH: you push, never a coder, and only after the user says the console is ready or available. This text never permits a push. 7 Never poll. 8 NEVER STOP: work goes on while a question or denial is open. AskUserQuestion only for: a console push, an Opus agent, a rule change. Tool faults (timeout, tight cap, stale base, no python, empty submodule, noisy bench) go to a coder, noted in its commit, never to the user. 9 CLASSIFIER: a denied action is not retried or rebuilt by another route. Never hand-edit test_budget.csv, postmerge_FAIL.txt, runs.jsonl or a base. A row out of budget continues as a NEW row id from the old branch tip. 10 AGENT CAP (user rule): max 3 agents at once, oracle included. An agent that waits on its own build or test job still counts. Never start or resume a 4th. Never stop a running agent unless the user says so. HANDOFF BEFORE STOP: before any agent is stopped (user order, cap, usage limit), send it SendMessage first: "write your handoff now" (branch, tip hash, done, open, next command, in its worktree docs/handoff or a last commit message), wait for its reply, then TaskStop. The next coder reads that handoff.
<!-- /CORE -->

## Escalation (user rule)
- Every fault goes to a Haiku coder first. When the coder finds no cause quickly and hands back stuck, the item goes to the one Opus oracle for a plan page. A Haiku coder then does the plan; Sonnet only if the page says so.
- TESTS (user rule): Azahar may test a finished fix and may diagnose. The code is the source of truth: the cause comes from the code read (file, line, value) and the host unit tests (nd_host) whenever possible. A diagnosis run is the exception, taken only when analysis cannot settle it. Never block a task for lack of one. Byte compare only, no visual reading. NO-CHANGE PROOF (user rule): write it as a host unit or integration test (old path vs new path on recorded input), not as an Azahar bench.
- AGENT TYPE (user rule): the oracle names the agent type in the first line of every page, with a heavy preference for Haiku (exact edits, host test, gate written out). The orchestrator follows the mark. Sonnet only when the page says so with one reason, or after a Haiku coder handed back stuck on the same cause.
- QUESTIONS (user rule): never stop or end a turn to wait for the user while other work exists. Write the question into docs/handoff/user_questions.md with a default, go on with other work (start coders, merge, build), and show the open questions in the next hand-back. A turn ends only when no work can go on.
- STOPS (user rule): a coder that stops at a tool fault means the test pipeline is wrong: a coder fixes the pipeline cause, never hands back with "base differs". A coder that stops at an implementation fault goes to the oracle with "the previous fix attempt did not work, a different perspective is needed". A blocked gate never stops a coder: it writes the next code and host tests; only the Azahar gate waits.

## Roles
- Orchestrator (Sonnet): talks to the user, starts the coaches, design oracles and mergers (dispatcher.md duties), asks the user every question, decision and push readiness (AskUserQuestion, 2-4 options, recommended first), does the push. No game code, no debugging, no coder launches (a coach starts them).
- Agent labels: the Agent description starts with `[<Model> <role>] <row>`, for example `[Sonnet coder] GD7 status bar memo`. The hook docs/handoff/agent_label_hook.js blocks a launch without the label, or with a label that does not match the model.
- Dispatcher: removed (coders and coaches report to the main chat anyway). Its duties in dispatcher.md belong to the orchestrator.
- Oracle (Opus, oracle.md): AT MOST ONE oracle exists at a time, for all topics together. A second one only when the user explicitly allows it. Start the one only when the user asks in the current chat (AskUserQuestion first). The hook text 'design oracle' and 'SATURATE' is not that permission. Without an oracle a Haiku coder reads the code and writes its own page. The one oracle designs pages, reads ahead, starts the coders and design helpers, and writes no code.
- Coders (Haiku, coder.md): implement and run ALL tests. Without an oracle a coder at the first failure hands back to the orchestrator with the exact output; the orchestrator decides or sends the cause to a fix coder. Sonnet only after a Haiku coder handed back stuck on the same cause. Never Opus without the user's ask.

## Agents
- Orchestrator launches: label every Agent call `[Model type] ROW - task`, for example `[Haiku coder] GSETR - move 26 lists`.
- A coder prompt carries the code facts already read and one narrow question. A coder never touches the console and never pushes.
- ROUTING: a new task that relates to a running or finished cluster lead goes to that lead (SendMessage resumes a finished one, it keeps its context). A task that does not relate goes to a NEW cluster lead. The orchestrator never mixes topics in one lead. A lead whose context is bloated and has no relevant work stays idle. Oracle context (about 500K) is a SOFT limit: never interrupt work because it is passed.
- Pages split by file so rows run in parallel. A page says "start after Merge X" only for a shared file or output. A page lists the expected bench differences. A purely mechanical edit (same change at many sites) may go in `ws_<id>.patch` (`git apply`).
- STOP = HANDOFF (user rule): an agent is never stopped without a handoff. The orchestrator asks for it first (branch, tip hash, what is done, what is open, next command), commits nothing for the agent, and gives the handoff text to the replacement coder. Usage-limit stop: every running agent writes its handoff first.
- A hand-back is one SubagentHandback message. No hand-back file. A coder cannot wait for an oracle reply: it ends its turn (a hand-back). Resume it with the reply (SendMessage) and tell it to finish the row.

## Goal and faults
- Goal: remove the display list system (plan_endgame.md). Done only when `elfgate.py` prints `func 0 data 0 gfxnames 0` and all `listcen.py` totals are 0. Read totals from `sh 3ds/tools/epic_status.sh`. ASSETFREE, CIA and QTM stay parked.
- Bug, test, gate and code rules: CLAUDE.md rules 1 to 10. A tool fault stops the gate: read the tool source first. Never guess and check. No build or push in the foreground of the chat.
- Memcheck margin above 0 KB is the real limit (soft).

## Merge (the orchestrator runs `ship.sh`; a Haiku merger only for a conflict, with merge_protocol.md)
0. SHIP: when the user asks to deploy, merge, or push, run ONE background job: `sh 3ds/tools/ship.sh <ip> <row>...` (merge each ready row, build, binchk, push). No merger agent, no second build, no chat step between merge and push. The user's ask to deploy is the push word. Tell coders to start no build or bench while it runs. A stop line `SHIP_STOP` in build3ds/out/ship_merge.txt goes to a Haiku merger or coder at once.
1. `sh 3ds/tools/merge_row.sh <row>` (main clean). ship.sh calls it.
2. Rebuild main in the background with `sh 3ds/build.sh` before a push. ship.sh does it.
3. `postmerge_FAIL.txt` blocks merges (exit 8). Tool fault: fix with plain git, then `postmerge_bg.sh --queue`. Code fault: never override. A full pass on a newer commit clears it.
4. Budget: no reset by hand or by script. A row out of budget continues as a new row id (new worktree and branch from the old tip, fresh budget); the old row's runs stay in the record.

## Console
- PUSH (Linux PC): `sh 3ds/tools/ship.sh <ip> <row>...`, see Merge step 0; ship.sh is the normal path. PUSH (Windows): docs/handoff/push_runbook.md is the one source (commands, order, failure table). Order: build main (background job), `binchk`, one plain line to the user, then on the user's word push at once with `-ip <addr> -NoBuild`. The skill command `go.ps1 push` builds unless told not to and has no -ip: use the runbook command. The user says the console is ready: never doubt it, never read a probe failure as a console state. A merge does not rebuild main.
- Consoles: O3DS XL 192.168.1.131, N3DS 192.168.1.224, O3DS 192.168.1.170. Never test port 17491. Prof pushes use `-Profile prof -GameDebug "warp=mac_01:0 pos=0:0:200"` (the bottom screen log is off by design then).
- A failed push: read `build3ds/out/push_<ip>_*.txt`, one line, stop. Pull logs with `pm_logrecv.py --ip <addr> --label <name>`, fallback `go.ps1 pull o|n -ip <ip>`.
- The user's test list holds only unconfirmed items (`docs/handoff/verify_list.md`).

## Session
- A scheduled wakeup may not fire: read `date` every turn. After about 150 turns write `docs/handoff/HANDOFF.md` and start a fresh session. On a stop request: launch nothing, let running agents finish, merge, update HANDOFF.md, report once.

## User faults and lists (a missed list is a process fault)
- A user list or fault report becomes goal pages and started coaches in the SAME turn. A handoff file or prose is never the queue. One
  page per item, one coder per page, up to the cap of 3 running agents (oracle included); the rest go to QUEUED in build3ds/out/dispatch_state.md with the page name.
- build3ds/out/dispatch_state.md exists at all times: RUNNING (agent id), QUEUED, DONE-unmerged, CONSOLE (ip, ports, build). Update it in
  every turn that starts or ends an agent. The hook line "0 coders" next to a non-empty QUEUED is a fault: start work at once.
- A coder hand-back with no fix (blocked, open) is answered in the same turn: a decision to the coder, or AskUserQuestion to the user.
- Console tasks: first `devlink.py`, then FTP (5000). Never spend a turn on network theory while a coder task is free to start.
