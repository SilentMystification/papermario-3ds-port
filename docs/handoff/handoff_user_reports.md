# Handoff: user reports on the New 3DS, remaining work

Next session: read this page, then CLAUDE.md. Agent shape the user set: at most 3 (Haiku coder for simple work, Sonnet coder for complex
work, Opus planner). For a reported fault, read the code first.

## Trees
- Console build: `../papermario-3ds-port-ctrdk` (branch ctrdevkit). All fixes below are in its WIP commits (last: 7825825dd9, installed on the console), together
  with the QTM work of docs/handoff/2026-12-08_pm64_n3ds_ram_qtm_cores.md (in that tree). Not pushed to a git remote.
- Push (New 3DS at 192.168.8.221, game open):
  `python3 libs/ctr-devkit/devupdate/devupdate.py --ip 192.168.8.221 --transport dev push build3ds/pm_3ds.cia --force-install --switches "devupdate livelog audiostat" --version-text "<new text>" --wait 60`
- This PC: no `python` (put a python -> python3 link on PATH), no powershell (bench.py run does not work).
  `3ds/run_azahar.sh` runs Azahar hidden; it aborted 5 of 5 starts with Vulkan ErrorOutOfHostMemory (cause OPEN).

## Branches not merged into main (build, host tests, c0gate pass; Azahar and bench gates not run)
| Branch (build3ds/wt/) | Commits | Content |
|---|---|---|
| SHADE | 962039aad1 4a32696e0c 7cf9650f6a 33cc8b0ae2 | shaded sprites, battle star wipe, sky tint on the GPU, audio ticks during loads |
| CARD | 3e7691edc6 bfc53c22fd | Star Spirit card portraits |
| SCREEN | 08d9eb73c1 7d546332df 36011af981 e9cb190317 b1ee12fd6f | intro Fullscreen, demo loop 4:3, early intro load, pause dim, black ruins background (reverts the zoom) |
| SFXLOSS | 04462e2b62 | sound effect envelope data and SEF command 17 byte order |
| ATTRACT | 997757b47f 63eea60788 | capture scenarios only |

Merge with `sh 3ds/tools/merge_row.sh <row>`. Then delete docs/handoff/ws_SHADE.md and capture_ATTRACT.md.

## Remaining work
1. Sound effects (SFXLOSS): on the console, not yet confirmed. If a sound is still missing, read the code from the request to the
   voice. That the first strike sound uses the repaired envelopes is not verified.
2. Demo loop: Mario's path differs from the N64 and he enters battles at the wrong time.
   - Cause: 3ds/src/pm_os.c:54 salts osGetCount each boot (pm_options.c:17 fixedseed 0), so gRandSeed and enemy movement differ. Fix:
     set gRandSeed in src/state_demo.c:145-148 to the N64 value at state_init_demo (value OPEN: read it in an N64 emulator).
   - Cause: Widescreen changed the off screen freeze of enemies (src/encounter.c:604). The 4:3 demo loop (SCREEN) removes it in the demo.
     Normal Widescreen play keeps the difference (design OPEN).
   - Also open: rand_int in draw code under frame skip (messages, demo battles); endian and out of bounds reads not checked.
3. Long black wait at scene and map changes. SCREEN adds early decode for the intro only. The slow stage is OPEN: door and map changes
   print `xfer` lines in the live log; record while the user goes through doors. Possible stages without an audio tick are listed in
   commit 33cc8b0ae2's task: walker wait at the first frame, mapConfig init, map data restore.
4. The push does not show the ctr-devkit updater screen on the bottom screen (user). The user expects it during a push. Fix after the
   pushes.
5. HOME menu: the user saw a slow resume on the old build. Not checked on a build with the HOMECPU change.
6. QTM: branch QTMBUF in the console tree (head: see git log) puts the GPU command list (1536 KB) and the vertex area (512 KB)
   in QTM; the index buffers stay in FCRAM. Azahar 3dsx (no QTM): 6 tour shots byte-equal to the build before QTM. The QTM path
   with the command list runs only on the console and is not on it yet; the switch noqtm keeps FCRAM. Open: a 1024 KB command
   buffer changed the Azahar shots (cause not found, size kept at 1536 KB).
   The title is now "Paper Mario 64 3D"; if HOME still shows a build number, check the HOME Menu cache.
   Open from the 2026-12-08 QTM handoff: O3DS start with the QTM mapping, texture cache and the extra RAM. memcheck reports
   OVER on o3ds_xl (margin 234 KB, limit 256 KB).
7. No camera zoom (user). Dry Dry Ruins draws a black background (area test at the 3 world set_background calls). This hides the
   desert picture; why the picture is visible is not found. Sides: Widescreen is wider than the N64 view. Bottom: open. The rooms
   set no fog, shroud or remap tint. Next: compare with an accurate N64 emulator (ares); if the N64 shows black there, trace the
   model draw the port misses and remove the area test.
8. Movement unit tests (row MOVETEST): demo desync, seed, display mode independence.

## To verify on the console (user)
Sprites in the attract loop (Dry Dry Ruins, Peach's Castle), battle star wipe, QTM row between MEM and VRAM, spirit cards, ruins rise
sky fade, music at scene changes, intro width, demo loop to title, ruins black background, sound effects, title name, pause dim, HOME.
