# Questions for the user (queued; work never waits on them; delete an item when answered)
Rule: the orchestrator writes a question here and goes on with other work. It asks in chat only in a hand-back summary, never as a stop.
1 FLICKER (tik_01 bricks, nok_02 flowers and cube): which model flickers and how often (every frame, every 12 frames, once per few seconds)? FLICKER is parked until answered. Default: stay parked.
2 WINDOWS: vanilla house windows are black; a window that shows the sky must be a model. Name a map where windows must show the sky. Default: accept the vanilla look after FADE2 merges.
3 PUSH: a build of main is made in the background and binchk-checked (state in build3ds/out/build_ready.txt, files build3ds/pm_3ds.cia and .3dsx; rebuilt after later merges). It is NOT pushed. On your word that the console is ready: `python3 3ds/tools/devlink.py 192.168.8.221 push build3ds/pm_3ds.cia` (N3DS, game running; last push was main 4f18820a7d).
4 FIREFX3 branch and worktree (probes only, stale): delete? Default: delete at the next cleanup.
5 Eye checks on the next console build (merged, no console test yet): door and level fades, house backgrounds black, cutscene dims reach the background (FADE2); Quizmo circle/X in widescreen (QUIZMO2); pipe curl at 60 fps (INTERP2/5); Parakarry reticle and aim line, HUD and number anchors (INTERP3); widescreen seed picture in the flower girl dialog (SEED6); candle flames kkj_27; wide crystal ball. Open without fix: sewer dim (cause search running), Tayce T house seam, brick and bush flicker (item 1), 3D start menu lag (item 7), house windows (item 2).
6 ORCHCLEAN: core block of orchestrator_rules.md and hook text in .claude/settings.json still say "no oracle, Sonnet only after stuck"; they differ from the user's current rules (Haiku first, oracle names the agent type, Azahar tests a fix only, questions queued). May the orchestrator rewrite the core block and the hook text to match? Default: leave them until answered. The tool and doc cleanup (ws_ORCHCLEAN.md) starts at the next free slot.
7 MENULAG (3D start menu lag): the code read cannot name the cause. MENULAG3 is safe (byte-equal, skip count 0 in the bench) but shows no gain, so it stays on its branch. To find the cause we need timing on the console: allow one console timing capture of the pause page switch with 3D on? Default: no console use; MENULAG stays open.
8 PUSH READY: dropped (the user said no more console).

## isk_02 dim and window (asked 2026-12-17, default: treat as unverified)
The user saw the isk_02 dim and window fault on an OLDER build. The console now has main adeed674b7 (FADE2, sewer combine fix). Question: does isk_02 still fail on that build? Default: keep isk_02 as a case in WINDOWS2 and the state-leak audit; no extra agent.

## 2026-12-20 push of the CONSOLEQ1B build (asked 20:3x, default: do NOT push)
Main fd2a268eea holds the game queue hooks (pm_log.c drain, pm_main.c frame hook) that the console harness needs. The console runs main 83587ab093. Question: may I push the new build now? Pushing needs your word each time. Default: no push; the console harness waits.

## 2026-12-20 regions for the lite build (asked, default: option decided after the REGION1 census)
Lite must discover a US, PAL or JP ROM by itself. The source has 976 VERSION_ sites, and a CIA holds one ELF. Question 1: do you have PAL and JP ROMs on the PC for tests (path)? Default: the census reads only splat.yaml of ver/pal and ver/jp; no ROM test. Question 2: is it acceptable that lite ships as three region CIAs (US, PAL, JP) if a single binary costs too much memory? Default: wait for the census cost table.

## REGION build shape (queued 2026-12-21, default applies, work continues)
Q: one binary per region (O1: US, PAL, JP, CN each its own CIA; the lite build of a region finds its ROM in the ROM folder and rejects another region with a clear message) or one lite binary for all regions (O2: needs a runtime switch for 976 VERSION_ uses in decomp code; high cost)?
Default in use: O1. Your earlier line "lite boots with any ROM and finds the region by itself" is not met by O1 (the binary knows its region); say if you want O2.
Q: PAL speed option: the 3DS panel is 60 Hz, so "50 fps display" is paced by a fractional step accumulator (uneven frames), not a real 50 Hz panel. Default in use: PAL game speed 25 or 30 fps, display 50 or 60 as an interpolation target on a 60 Hz panel.
