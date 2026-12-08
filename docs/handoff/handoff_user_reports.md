# Handoff: user reports on the New 3DS, remaining work

Next session: read this page, then CLAUDE.md. Agent shape the user set: at most 3 (Haiku coder for simple work, Sonnet coder for complex
work, Opus planner). For a reported fault, read the code first.

## Trees
- Console build: `../papermario-3ds-port-ctrdk` (branch ctrdevkit). All fixes below are in its WIP commit, together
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
| SCREEN | 08d9eb73c1 7d546332df 36011af981 e9cb190317 | intro Fullscreen, demo loop 4:3, Dry Dry Ruins zoom 0.888, early intro load, pause dim |
| SFXLOSS | see item 1 | sound effect loss, not finished |
| ATTRACT | 997757b47f 63eea60788 | capture scenarios only |

Merge with `sh 3ds/tools/merge_row.sh <row>`. Then delete docs/handoff/ws_SHADE.md and capture_ATTRACT.md.

## Remaining work
1. Sound effects missing in several places (user: a general fault, find it by code analysis). Example: no hit sound at a first strike
   (src/encounter.c:779/865/913, SOUND_HIT_PLAYER_NORMAL). Not the cause by reading: the au2 command ring (it blocks), the order of
   stop records, voice steal and restart, the DSP restart on a new voice generation. Branch SFXLOSS holds the partial work.
   The ctrdk tree has a log probe "sfx e1:" in src/audio/sfx_control.c and sfx_player.c: remove it when the cause is fixed.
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
6. Open from the 2026-12-08 QTM handoff: CIA name, O3DS start with the QTM mapping, texture cache and the extra RAM. memcheck reports
   OVER on o3ds_xl (margin 234 KB, limit 256 KB).
7. Camera zoom, user rule: zoom only in Dry Dry Ruins and in other places the user marks, never in the whole game. Code now (SCREEN
   7d546332df): pm_isk_map (3ds/src/pm_map.c, area == AREA_ISK at the map load) gates pm_cam_isk_zoom (src/cam_main.c, 0.888, CAM_DEFAULT,
   not in demo or battle). When the user marks a new place, replace the area test with one list of areas or maps. Add nothing the user
   did not mark. Not yet checked on the console.

## To verify on the console (user)
Sprites in the attract loop (Dry Dry Ruins, Peach's Castle), battle star wipe, QTM row between MEM and VRAM, spirit cards, ruins rise
sky fade, music at scene changes, intro width, demo loop to title, ruins camera (zoom may need a larger value), pause dim, HOME.
