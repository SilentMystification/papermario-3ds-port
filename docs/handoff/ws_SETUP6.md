Model: Haiku. Worktree build3ds/wt/SETUP6, branch SETUP6 from main.
# SETUP6: a debug-menu entry that forces the first-time setup (user request)
The `forcesetup` file (pm_setup.c PM_FORCE_PATH, read in pm_shape_boot_run) stays. Add a second way: an entry in the select menu under the debug options (see 3ds/src/pm_dbg_game.c, grep "debug options").
1. Read the menu code. The entry "Run first-time setup on next boot" creates the file PM_FORCE_PATH (empty, sdmc:/3ds/PaperMario/forcesetup) and shows a one-line confirmation in the menu style used by its neighbours. Move the path define to a shared header if both files need it (one definition).
2. pm_shape_boot_run deletes the file after a setup that finished (remove after pm_setup_write_manifest succeeded), so the setup does not repeat each boot. Check the code first: if it already removes the file, say so and keep it.
3. Host unit: a pure helper (for example in include/pm_shape_pick.h or the menu code) is tested if the menu logic allows it; if the entry is only a file create, test the file create and the remove with a temp dir. Run `sh 3ds/pm build`, `sh 3ds/pm test`, c0gate. Commit. No Azahar visual checks.
Hand back: hash, the menu path of the entry (file:line), unit name. Label numbers FACT/GUESS/OPEN. Do not delete this page.
