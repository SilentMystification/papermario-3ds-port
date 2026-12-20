# ws_ASSETS10: push stale or missing unpacked assets to the console over ctr-devkit

Worktree: `sh 3ds/tools/wt_new.sh ASSETS10 main`. Haiku coder. User rule (2026-12-21): if the console has stale assets, the PC pushes them through ctrdev. Read docs/handoff/ws_ASSETS.md first (S3, S5, S7, rules).
FACT: `python3 3ds/tools/devlink.py <ip> files put <file>... [--dest dir]`, `files get`, `files ls`, `files rm` exist (devupdate.py in libs/ctr-devkit). The console data folder is sdmc:/3ds/PaperMario/data/ with data/manifest.txt (S7: item format numbers plus the ROM header FNV; 3ds/include/pm_assetfmt.h; pure function that names the items to redo).
Task: new tool 3ds/tools/push_data.py `<ip> [--rom PATH] [--only item]`:
1. Make the data folder on the PC from the ROM (use the PC converters: nd_shape_conv / rom_pack / the S4 romfill generators; read build.sh and package.sh for the existing commands; output under build3ds/out/data/, never committed).
2. `files get @/... data/manifest.txt` from the console (missing = every item stale), compare with the PC manifest using the same pure function as S7 (reuse the C function through a small host binary or port the rule to Python with a test that both agree on the S7 host test seeds).
3. `files put` only the stale items (per-item dir, --dest) then put the new manifest last. Print one line per item (pushed or current).
4. Host test with a fake devlink (a stub command recorded to a file): stale item pushed alone, current items skipped, manifest sent last, missing manifest pushes all. Seeded fault fails.
Do not touch the console (the orchestrator runs it). Hand back with the commit, host line and the exact command line for the console.
Also: coordinate with ASSETS5 (S5 pm_setup writes the same folder on the console; same layout and manifest) and ASSETS9 (lite). Read their branches' pm_setup layout if present; keep one layout.
Delete this page in the final commit.
