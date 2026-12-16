Model: none (no coder). The design needs one map name from the user. It waits for the FADE2 merge.
# WINDOWS: in a house the background goes black, but the windows show the sky
## Facts (code read)
- The sky is one layer per frame. background.c:240-280 picks one state (bgMix, bg_fill, palette lerp or bgRemap) for the whole frame.
  background.c:326-333 loads one palette (or one fill colour) and bg_sky_rows (:354-355) draws every sky row with it.
  So the bg layer cannot be black in one screen region and clear in another region of the same frame.
- Vanilla (first commit 7a9df943ad rooms.c, RoomVisibilityToggleImpl) calls set_background_color_blend(0, 0, 0, alpha), the shroud setter.
  Vanilla background.c reads it (same flags switch). So in vanilla the bg sky is black in the whole frame inside a house, the windows too.
  The camera fill colour also goes to 0 (rooms.c:278-283).
- FADE2 (branch FADE2 5203f0ebf0, rooms.c:277) restores this vanilla call. With FADE2 the windows show black, as vanilla does.
- The outside models (group script->varTable[15], rooms.c:264) get ENV_TINT_SHROUD. At amount 255 they do not draw (model.c:950).
- So a window that shows the sky in a house must draw the sky as a model (a window texture or a sky model in the inside group).
  That model is not shroud class, so FADE2 does not blacken it.
## What only the user can give (OPEN)
- The map and the house where a window shows black after FADE2 and must show the sky.
- With the map, the oracle reads its model tree (inside group, window models, their render class) and names the cause:
  1. The window model is in the outside group (varTable[15]) and goes black or hidden. That is vanilla data.
  2. The window model is in the inside group and still draws wrong. That is a port fault, and the oracle writes the fix page.
## Not allowed as a design
- Keep the sky clear and black out the rest by screen region. No per-pixel data names the region "outside the house but not a window"
  (the hidden outside models leave the depth buffer clear in both regions). A stencil design needs the house mesh per map. That is new
  behaviour, not vanilla. It needs the user's yes and a Sonnet coder.
## Order
- Merge FADE2 first. WINDOWS touches the same files (rooms.c, model.c, background.c). Do not run it in parallel with FADE2.
## Decision for the user (default)
- Default: accept FADE2 as the vanilla look (black windows) and park WINDOWS until the user names a map where vanilla shows the sky.
