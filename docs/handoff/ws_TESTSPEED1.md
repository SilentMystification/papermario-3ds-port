Model: Haiku. Worktree build3ds/wt/TESTSPEED1, branch TESTSPEED1 from main.
# TESTSPEED1: make the slow host tier and the cold fast tier fast (user FACT: tests must run in seconds)
Known (FACT): 32 of 204 host units are `# HOSTTIER: slow`. host_times.txt (unit seconds): buildlock 23, azslot 15, captool 7, fltgt 6, conv2c 6, movetest 5, fxlt 4, rest <=3. Fast tier cold with the cache off: 97 s (target 20 s). `sh 3ds/pm audit --now` writes build3ds/out/audit_now.txt (run by the orchestrator; read it when it has content).
1. Measure: run `PM_CACHE=off sh 3ds/pm test --all` once into build3ds/out/TESTSPEED1_all.txt with the wall time per unit and the stage seconds of nd_host_test.sh (image start, compile, units, parallel width). Write a table: unit, seconds, why (compile, sleep or wait, docker start, converter run, serial).
2. Fix the biggest causes, one commit each: real sleeps and lock waits in buildlock and azslot (use a fake clock or a short poll, keep the seeded faults catching), repeated compile of the same C file by many units (share one object build in the host image), serial units that can run in the parallel pool, container start per unit. A fix keeps every seeded fault caught (the pipeline seed run stays 10 of 10).
3. A unit under 3 s moves to HOSTTIER: fast only when the gate stays under its current seconds; else leave it.
4. Report cold fast tier before and after, the slow tier before and after, in the hand-back and in docs/pipeline.md (one table, edited in place).
5. Build, `sh 3ds/pm test` (fast), c0gate, then `PM_HOSTSEL=all sh 3ds/pm test` once. Commit. No Azahar.
Hand back: hash, before and after seconds (FACT), what remains slow and why (OPEN).
