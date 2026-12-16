# Oracle handoff (edit in place; a fresh oracle reads this, then CLAUDE.md and .claude/agents/oracle.md)
State: main 1a42a544d2. Queue: the orchestrator holds it (playtest list commits). Pages: `ls docs/handoff/ws_*.md`.
## Goal
- User faults from the playtest list (verify_list.md), then static RAM margin, then perf.
- User rules: the proof is the code read plus host unit tests (nd_host) with a seeded fault. Azahar only gates a finished fix, never diagnoses.
  The oracle picks the model per page (Haiku default, Sonnet only when exact edits are not enough).
## Tools on main
- `python3 3ds/tools/c0gate.py <elf>`; `sh 3ds/tools/nd_host_test.sh` (timeout 600000). Host test pattern: 3ds/tests/host.d/geounit.sh,
  flamesize.sh, decide.sh (gcc -m32, LIBS at geounit.sh:4-7, a seeded fault by sed or -D).
- `bench.py base <bench> --commit $(git merge-base HEAD main) --row <id>`, `bench.py run a,b --row <id> --why "<t>"`, `bench.py cmp <bench> --row <id>`.
## Open work (pages on disk, uncommitted until the main folder is clean)
1. Coder pages: FIREFX5 (Haiku: nd_r11_op takes TEXTURE and GEOM, mo[24]), INTERP5 (Haiku: add det to pipe_curl_interp), INTERP3 (Sonnet:
   anchored texrects), MENULAG2 (Sonnet: off pass split and no stereo replay of off lists), QUIZMO2, MERLIN2 (Haiku), INTERP2 (Sonnet, done on its branch).
2. SEED6 fix page (Haiku, from SEED2 tip 65a783ab55): Widescreen clipX -20 passed as u16 hides message images (draw_img_util.c:86).
   Diagnosis rows (Azahar may diagnose now, code first): SEWERDIM (tik_01 item pair), TOOLDET2 (TOOLDET merged 61fc1b97e4;
   fps60_det run a read 12 equal shots: shot read by GX_RequestDma with a 0x5A lost-copy check, buffer at boot), MENULAG3 (eye-independent off pass skip).
   User decisions: FLICKER3 (model and rate), WINDOWS (map name).
3. Merge FADE2 (5203f0ebf0) first: DIMBG and WINDOWS depend on it. Delete branch FIREFX3 (probes only). Do not merge FLICKER2 (void benches)
   or INTERP (5dc3b091cf).
## Design facts (FACT code read)
- A model record that model_draw refuses (why codes, nd_model.c:344-346) draws nothing: nd_recs.c:254-271 has no walker geometry fallback.
- ndmcheck is void: with it on, nd_recs.c:254 only builds (emit 0). No draw, no ndm_cmp. Never gate with it.
- 60 fps: pm_main.c:793 sets iskip unless `det`, and pm_nusys.c:171 then skips pm_interp_lerp. A 60 fps scenario needs `det`.
- Sky: background.c:190-280 picks one tint state per frame from ShroudTintAmt, the bg tint mode, remap params and backgroundDarkness.
  The flags switch (cases 0-4, no 5) is vanilla (7a9df943ad). Vanilla room ramp writes the shroud (set_background_color_blend).
- The N64 combiner wraps 9-bit (0x100..0x17F = 255, 0x180..0x1FF = 0). pm_comb.c:151-168 clamps. The candle alpha error 1110 comes from it.
- Stereo: sr_replay (pm_gpu.c:2783-2790) re-queues every non-main list. An off pass (pm_gpu.c:2513) has no split.
## Facts that cost time
- Sources are CRLF in most files. Git Bash `sed -i` turns CRLF into LF: pages say `sed -b -i` or the Edit tool.
- The Bash default timeout is 120 s. Builds and host tests need `timeout: 600000`. bench.py run does not build.
- Worktrees: `git submodule update --init libs/ctr-devkit` before a build.
- A run file may hold only the log tail: a missing line there is not evidence. Read log_path in runs.jsonl.
- The main checkout moves while an oracle reads (merges): grep line numbers again before a page is released.
- Oracles cannot start coders unless the prompt says COACH.
## What to do first
1. `git log --oneline -15`. Read the pages named in Open work 2 and ask the orchestrator for the user's answers.
2. Answer coder questions (SendMessage, 10 lines).
