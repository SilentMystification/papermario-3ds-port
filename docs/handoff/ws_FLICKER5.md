# ws_FLICKER5: battle stage wall flicker
User (2026-12-20): the battle stage walls flicker. Brick block textures (tik_01) are NOT the cause (FLICKER4: texture keys stable).
Read ws_FLICKER4.md. Read the code for the battle stage wall draw: depth, decal bias, draw order, texture pan wrap, record/replay state (STATELEAK-class: a walker global read in replay). Find the cause to file, line, value. Fix each path. Host test with a seeded fault on recorded draw input. Worktree FLICKER5. No Azahar run unless a host test cannot reach the path (budget 2 starts). Delete this page in the final commit.
