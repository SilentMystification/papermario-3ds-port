# ws_CONSOLEQ1: prove ctr-devkit queue and loop with this game

Goal: run an unattended scenario on the N3DS through ctr-devkit and read its result by script.
Console debug mode is on for the orchestrator only. You (coder) NEVER touch the console.

Your work (host side only):
1. Read `3ds/tools/devlink.py` and `libs/ctr-devkit/devupdate/devupdate.py` (the main checkout submodule is empty; devlink falls back to a worktree copy). List what `queue` and `loop` need: manifest JSON fields (switches, padfile, until-regex, frames, timeout, shots, collect).
2. Write `3ds/tools/consoleq.py`: build a queue manifest for the mim_01 ring scenario from `azt_scenarios.json` (read only; do not edit it), run it through devlink (`--dry-run` mode that prints the exact command and manifest), and parse the collected log into a result line (until-line seen, frame-time stats from the PG0 line, flush count "calls N").
3. Host test `3ds/tests/host.d/consoleq.sh`: runs consoleq.py on a recorded sample log (put the sample under 3ds/tests/) and checks the parsed values; a seeded fault must fail it.
4. Commit. Hand back with the exact command the orchestrator runs on the console.
No Azahar run. No edits to shared registries.
