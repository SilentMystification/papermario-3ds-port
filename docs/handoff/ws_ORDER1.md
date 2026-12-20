# ws_ORDER1: order-independence host test for draw state

Goal: catch the state-leak class (a value moved onto the record while its consumer still reads a walker global, as the forest black fault) by a host test.

Your work:
1. Read the STATELEAK diff `git show 4faff556c5` and the FOGMIX1 test `3ds/tests/host.d/fogmix1.sh` and `3ds/tools/nd_fogmix_test.c`.
2. Build a host test: take recorded draws (reuse the existing host-test record inputs; do not run Azahar), replay each draw through the param builders (`nd_gv_params`, `pm_gbi_gv_at`, template key, decision pick) in many shuffled orders with a fixed seed (at least 200 orders), and assert that the params of each draw (fog factor, mix kind, lights, dblend, combine) are equal in every order.
3. Seeded fault: a switch that makes one consumer read a walker global (like old `fogmix_on`); the test must fail on it. List which values it covers and which it cannot reach (lights `lt`, `lt_n` and tile bounds `nd_bo` still read walker state: report whether the test shows that).
4. Wire it into `nd_host_test.sh` as a new host.d test. Commit. Hand back with pass and seeded-fail output.
No Azahar run. No edits to shared registries.
