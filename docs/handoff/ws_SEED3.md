Model: none (no coder). The code read excludes 2 of the 3 candidates. The third needs one diagnosis run: a user decision.
# SEED3: Minh T first talk, the seed picture is not shown (mac_01, MSG_MAC_Plaza_0066)
## Facts (code read and an asset decode with the scan rules of spr_load_npc_extra_anims, 101b90_len_8f0.c:394-523)
- The picture is 4 AnimSprite codes, sprite 0x99 (Bubulb), rasters 0x22, 0x1E, 0x21, 0x1E (ws_SEED2.md facts).
- The NPC Bubulb is in NpcData_Townsfolk (mac_01 npc.c:2100, entry :2240-2249), which every mac_01 group list loads (npc.c:2407-2452).
  src/npc.c:194-198 loads its sprite at creation (spr_load_npc_sprite) with ExtraAnims Pink_Idle 0x990002, Pink_EmbedIdle 0x99000A, Pink_Talk 0x990003 (npc.c:2093-2097).
- Decode of ver/us/build/assets/us/sprite/npc/Bubulb.bin (16 anims, 38 rasters) with the exact scan:
  anim 0x02 uses rasters 0-4, anim 0x0A uses 0x1E-0x22, anim 0x03 uses 5-6. Kept: 0-6 and 0x1E-0x22 (12 rasters).
  So candidate (b) "scan drop" is out: 0x1E, 0x21, 0x22 are kept. The guards :410-411 and :420-421 do not end the scan for this sprite.
- Every one of the 38 raster entries lies right after its image (image + w*h/2 == entry, tools/build/sprite/npc_sprite.py:225-237 writes it so).
  :457-465 sets raster->image = dataPos before the bcopy, and the bcopy (size + 8) carries the entry with the new value.
  So candidate (c) "kept entry keeps the old image" is out. New image offsets: 0x1E 0x3a48, 0x21 0x4a20, 0x22 0x4f68 (48 x 56 each).
- The draw (msg_draw.c:990-1010) draws nothing only when spr_get_npc_raster_info returns 0, which is NpcSpriteData[0x99] == NULL (sprite.c:1401-1416).
  NULL comes from spr_load_sprite returning nullptr (101b90_len_8f0.c:193-248, seven `return nullptr` sites: size, decode or sprite heap failure, all silent at info level)
  or from a free of the sprite before the talk. SPRITE_HEAP_SIZE is 0x100000 (include/macros.h:137). Candidate (a) stays OPEN.
## Decision for the user (default: yes)
- Allow one diagnosis run: scenario seed_minht on branch SEED2 (893b487dcf). Its `msgspr` line prints the result of spr_get_npc_raster_info
  at the talk. A line with ok 0 proves (a) (sprite not loaded). A line with ok 1 and the right width 48 height 56 moves the cause to the draw
  (draw_ci_image_with_clipping on the 3DS path). The oracle then writes the fix page from that one line.
- Without the run: park SEED. No fix can be named from the code alone.
