# ws_ICON: HOME icon from the next chapter emblem (Haiku)
Worktree build3ds/wt/ICON, branch ICON. Read CLAUDE.md. The user's wish: the game icon looks like the TTYD port icon (it uses the next chapter emblem), with a lighter blue background than TTYD.
## Facts
- Icon source today: LaunchIcon.png (repo root), used at 3ds/CMakeLists.txt:533 and :540 (ICON). Size 48x48 for an smdh icon: check what the kit expects (libs/ctr-devkit is an empty submodule here: read /home/andrew/Documents/GitHub/ctr-devkit/cmake/ for the size).
- ROM-derived chapter graphics live in the main tree /home/andrew/Documents/GitHub/papermario-3ds-port/assets/us (git-ignored, never commit them): effects/gfx/world/chapter_rainbow.png, text_chapter.png (src/effects/gfx/chapter_change.c). Find the other chapter emblem graphics (grep "chapter" in assets/us and src/ for the next-chapter card: the card that shows between chapters).
- The TTYD port icon: /home/andrew/Documents/GitHub/ttyd-3ds/port3ds/probe/icon.png and tools/port3ds/make_tool_icons.py show how it was built.
## Task
1. Write 3ds/tools/make_icon.py in the style of 3ds/tools/make_banner.py: reads the emblem png from assets (--emblem, --out, --fallback), centres it on a light blue rounded or plain background (lighter than TTYD's), writes build3ds/out/disc_art/icon.png. It is local only: the output is never committed, and the package with no assets uses the old LaunchIcon.png (same rule as make_banner.py in build.sh lines 55-64).
2. Wire it in 3ds/build.sh and 3ds/CMakeLists.txt (:533, :540) like the banner: use the generated icon when it exists, else LaunchIcon.png.
3. Check by code: output size and mode print. No picture looking (CLAUDE.md rule 2): the user judges the picture. In the hand-back name the emblem file you chose and the colour used.
4. Build (`PM_ROW=ICON PM_LANE=ICON sh 3ds/build.sh > build3ds/out/b.log`, python -> python3 on PATH) and read the last 20 lines. Commit changed files. No console, no emulator.
