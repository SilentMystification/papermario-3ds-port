# ws_BANNER: HOME banner with a transparent background (Haiku)
Worktree build3ds/wt/BANNER, branch BANNER (from QTMBUF). Read CLAUDE.md first.
## Fact
3ds/tools/make_banner.py draws the title logo (200x112 RGBA) on a dark blue gradient (lines "bg = Image.new", the loop over y). The user wants only the Paper Mario logo on a TRANSPARENT background.
## Task
1. In make_banner.py: remove the gradient. Start from a fully transparent RGBA image (0,0,0,0) and paste the scaled logo with its own alpha. Keep the scale and centering. Update the docstring (no gradient).
2. Check that build.sh still passes the png to bannertool (3ds/CMakeLists.txt:580): the png keeps its alpha. Do not change the fallback path.
3. Run `python3 3ds/tools/make_banner.py --logo <logo> --fallback libs/ctr-devkit/cmake/art/banner.png --out build3ds/out/banner_test.png` if the logo file exists (find it: ls assets/us/mapfs/title/logotype.png in the main tree /home/andrew/Documents/GitHub/papermario-3ds-port-ctrdk). Check by code that pixel (0,0) has alpha 0 (a script that prints it; no picture looking, CLAUDE.md rule 2).
4. Commit the changed files only. Hand back with the commit hash and the alpha value printed.
No build, no emulator, no console.
