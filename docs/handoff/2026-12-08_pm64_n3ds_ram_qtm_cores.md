# Handoff 2026-12-08: pm64 on N3DS (RAM, QTM, cores, devkit test)

Repo: papermario-3ds-port-ctrdk, branch `ctrdevkit`. This file is for pm64 only. Another session works on the TTYD port
(ttyd-3ds, worktree build/p3wt). Do not edit the TTYD repo from this work. TTYD is the reference for ideas only.

## State of the working tree (uncommitted, built, partly tested)
Build: `sh 3ds/build.sh` (docker, about 6 min, run in background) writes `build3ds/pm_3ds.cia` and `.3dsx`.
The last build contains all edits below. It was NOT pushed to the console (the owner said "wait").

| File | Change | Tested on console |
|---|---|---|
| `3ds/src/pm_mem.c` | the `avail > PM_FCRAM` (64 MB) cap is gone; the whole commit is the heap on N3DS. O3DS commit is <= 64 MB, so no change there | yes: heap 90348 KB (was 51200), commit 126976 KB |
| `3ds/rsf/pm64.rsf` | memory mapping `1e800000-1e9fffff` (N3DS QTM RAM, 2 MiB, same as TTYD) | not yet. O3DS start with this mapping is UNVERIFIED |
| `3ds/src/pm_qtm.c` (new) | `pm_qtm_available()`, `pm_qtm_alloc()` bump allocator over the 2 MiB, runtime check by svcQueryMemory; NULL on O3DS. No consumer yet | no |
| `3ds/src/pm_main.c` | log line `MODE = N3DS (console region ..), QTM RAM mapped 2 MiB / absent` | no (new build) |
| `3ds/src/pm_log.c` | O3DS: 30% APT limit applies at once at HOME press (hook start). N3DS: never calls APT_SetAppCpuTimeLimit (system default stays), hooks do not change it | no |
| `3ds/src/pm_thread.c` | N3DS: a thread request for core 1 goes to core 2 (full cores are 0 and 2). O3DS keeps core 1 | no |

Core 2 now also holds log writer, audio, flash, prefetch, watchdog, crash-save, logic. Core 2 limits are a known issue
(TTYD notes). Check frame time. If core 2 is too busy, spread them (core 3 is N3DS-only, owner stretch goal).

## Owner requests, status
1. More RAM on N3DS: heap done. Texture cache `tex_cap` (pm_tex.c ~579-612, 1035) does NOT use the extra memory yet.
   Linear pool PM_OURS stays 14 MB. Decide what uses the extra ~38 MB.
2. Use TTYD "special headers" without breaking O3DS: only the QTM mapping line differed. Added. Verify O3DS start (Azahar O3DS mode or real).
3. Use QTM as a buffer ahead of memory in high-contention areas: module exists, no consumer. TTYD facts (port3ds/plat/memplace.c,
   docs/PORT_3DS_QTM.md in ttyd-3ds): only the first 2 MiB is ours; the rest belongs to the qtm service (writing there crashed it).
   PICA reads QTM correctly (console 2026-11-30), CPU-written GPU-read data needs a cache store (svcStoreProcessDataCache, SVCs 0x52-0x54
   in the rsf; check pm64.rsf has them). Never give QTM to DSP buffers. Candidate consumer: the vertex ring `nb.gring`
   (`pm_gpu.c` ~2021, now `pm_linear_alloc`). Needs a profile first.
4. HOME: 30% limit at the press (O3DS done). On N3DS the owner wants the APT limit to stay default and no thread on core 1 (done, untested).
5. Visual bug A: attract loop, Mario sometimes invisible, only the shadow shows, or a glitched texture. Owner: it happens when Mario is in
   Dry Dry Ruins, and Bombette is invisible too. No cause yet. The draw skip on a failed texture is in `pm_gpu.c:1882` (`pm_tex_failed`);
   the warning text is `tex cache full`. Capture the live log (below) in the ruins and look for tex fail, texstat, texmap lines.
   Both actors are player/party models: also check model, animation and vertex-data paths, not only textures.
6. Visual bug B: the battle-entry animation does not play. Not started. First check whether the PC build plays it. The effect uses
   the framebuffer grab path (`grab_bind`, `pm_gpu.c` ~281). A scripted Azahar run (< 1 min) to the first encounter is an option; ask the owner.
7. CIA name on HOME shows the build number (SMDH `Paper Mario 64` exists in the CIA; HOME cache or TMD version suspected). Unresolved.

## Console setup (verified 2026-12-08)
- Console 192.168.8.221. `/3ds/PaperMario/debug3ds.txt` now holds the word `devupdate` (created over FTP). Queue folder exists.
- ctr-devkit devupdate works on pm64: server on TCP 5050, `ping` ok, `push` installed a changed CIA (30.7 MB in 121 s) and relaunched.
- Push: `python3 libs/ctr-devkit/devupdate/devupdate.py --ip 192.168.8.221 --transport dev push build3ds/pm_3ds.cia --switches "devupdate livelog"`
  (use a PATH shim with a `python` -> python3 link if a script needs `python`).
- Live log without reading the SD card: launch with the switch `livelog`, then read TCP 17492 (plain text). Grep it tight; it is large.
  `devupdate.py files get` reads only the app files folder, not `log.txt`.
- First install of a CIA or no running server: FBI "Receive URLs over the network". Format: 4-byte big-endian length, then the URL
  list (newline separated), to port 5000; serve the CIA with `python3 -m http.server`. A raw URL without the length gives "payload too large".
- Needs an FTP app (ftpd, port 5000) to edit SD files. Port 5000 is closed when pm64 or FBI is not running.
- Size gate: `memcheck` reports OVER on o3ds_xl, margin 238 KB (< 256 KB safety); pushes need `--mem-ok`. This existed before these edits.

## Next steps
1. Owner go, then push the last build (command above). Read the live log: `MODE =` line (QTM mapped/absent), thread core placement,
   frame time (core 2 load), HOME press behaviour (N3DS: no limit change).
2. Reproduce the Dry Dry Ruins invisibility with the live log running. Fix from the evidence.
3. Battle-entry animation: find cause.
4. QTM consumer (gring) behind a measured profile; O3DS fallback is linear memory.
5. Commit when the owner asks. The ctrdevkit branch is not merged to main (owner decides).
