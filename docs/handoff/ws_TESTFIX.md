Model: Haiku. Worktree build3ds/wt/TESTFIX, branch TESTFIX from main.
# TESTFIX: three host units fail in a cold run (PM_CACHE=off). A cold gate would fail. (FACT from TESTSPEED1, before and after its edits)
- host.d/buildkey.sh: rc 1, "python missed an entry the shell stored"
- host.d/gencache_gc.sh: rc 2, "cannot create .../gc/g/...: Directory nonexistent"
- host.d/genkey.sh: rc 1, "no hit after put"
Output of the cold run: build3ds/out/TESTSPEED1_all.txt (main folder). Warm runs pass because the cache answers first (also the daily audit passed warm).
Task: run `PM_CACHE=off sh 3ds/pm test --unit buildkey` (then gencache_gc, genkey) alone; read each unit and the tool it tests (key code of build.sh and the gen cache scripts under 3ds/tools). Find the real cause by code (a missing mkdir of the cache folder in a cold volume, a key computed by two implementations that differ, a put that writes after the check). Fix the tool or the unit's setup (never weaken the check), keep each seeded fault caught. Then `PM_CACHE=off sh 3ds/pm test` once (cold fast tier) and report its seconds and failures; any further cold failure is in scope. Also run `sh 3ds/tests/push/run.sh` (rc 1 on this PC: powershell absent, key-only output has an extra disk line, FACT from TESTSPEED1): make the test skip the powershell case when powershell is absent (print SKIP with the reason), not fail. Build, `sh 3ds/pm test`, c0gate, commit each piece. No Azahar.
Hand back: hash, cold fast tier seconds before (189 s, 3 failing) and after, remaining failures (OPEN).
