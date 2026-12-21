#!/bin/sh
# HOSTTIER: fast
# QTMBUF: host test of the effect graphics cache (3ds/src/pm_fxgfx.c). A seeded fault (no memcpy) must fail the test.
set -e
F="-m32 -w -I 3ds/include -I 3ds/src"
sh 3ds/tools/hostlink.sh $F -o /tmp/fxgfx_t 3ds/tools/nd_fxgfx_test.c 3ds/src/pm_fxgfx.c
/tmp/fxgfx_t
sed 's/memcpy(p, src, n);//' 3ds/src/pm_fxgfx.c > /tmp/fxgfx_seed.c
sh 3ds/tools/hostlink.sh $F -o /tmp/fxgfx_seed_t 3ds/tools/nd_fxgfx_test.c /tmp/fxgfx_seed.c
if /tmp/fxgfx_seed_t > /tmp/fxgfx_seed.out; then echo "fxgfx FAIL: the seeded fault (no memcpy) passed"; exit 1; fi
grep -q 'fxgfx FAIL' /tmp/fxgfx_seed.out || { echo "fxgfx FAIL: the seeded fault printed no check"; exit 1; }
echo "fxgfx seed ok (no memcpy fails)"
