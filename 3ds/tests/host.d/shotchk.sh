#!/bin/sh
# HOSTTIER: fast
# TOOLDET3: shot_lost (3ds/include/pm_shotchk.h) tells a lost DMA copy from a landed one. The buffer holds 0x5A before the copy.
# Cases: all 0x5A gives 1 (lost); all 0x5A with byte 37 = 0x00 gives 0 (landed); all 0x00 gives 0.
# Prints `shotchk ok` only when the real header passes the 3 cases and the seeded fault (SHOTCHK_FAULT, tests byte 0 only)
# gives the wrong answer on case 2. Also checks that dump_shot uses GX_RequestDma and no GX_TextureCopy.
N=/tmp/shotchk; rm -rf $N; mkdir -p $N
fail=0
cat > $N/t.c <<'EOT'
#include <stdio.h>
#include "pm_shotchk.h"
int main(void) {
    unsigned char a[64], b[64], c[64];
    int r1, r2, r3;
    int i;
    for (i = 0; i < 64; i++) { a[i] = 0x5A; b[i] = 0x5A; c[i] = 0x00; }
    b[37] = 0x00;
    r1 = shot_lost(a, 64, 0x5A);
    r2 = shot_lost(b, 64, 0x5A);
    r3 = shot_lost(c, 64, 0x5A);
    printf("%d %d %d\n", r1, r2, r3);
    return 0;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -w -I3ds/include -o $N/t $N/t.c || { echo "shotchk FAIL build"; exit 1; }
res=$($N/t) || { echo "shotchk FAIL run"; exit 1; }
[ "$res" = "1 0 0" ] || { echo "shotchk FAIL cases ($res)"; fail=1; }
sh 3ds/tools/hostlink.sh -m32 -w -DSHOTCHK_FAULT -I3ds/include -o $N/tf $N/t.c || { echo "shotchk FAIL build fault"; exit 1; }
resf=$($N/tf) || { echo "shotchk FAIL run fault"; exit 1; }
[ "$resf" != "1 0 0" ] || { echo "shotchk seed not caught"; fail=1; }
# dump_shot: the DMA copy, and no direct TextureCopy
s=$(awk '/^static void dump_shot\(void\)/ {on=1} on {print} on && /^}/ {exit}' 3ds/src/pm_gpu.c | tr -d '\r')
echo "$s" | grep -q "GX_RequestDma(" || { echo "shotchk FAIL no GX_RequestDma in dump_shot"; fail=1; }
echo "$s" | grep -q "GX_TextureCopy" && { echo "shotchk FAIL GX_TextureCopy in dump_shot"; fail=1; }
# case 4 (TOOLDET4): shot_fnv gives equal values for equal buffers and another value for a change in the last byte.
cat > $N/t4.c <<'EOT'
#include <stdio.h>
#include "pm_shotchk.h"
int main(void) {
    static unsigned char a[400], b[400], c[400];
    unsigned i;
    for (i = 0; i < 400; i++) { a[i] = (unsigned char)(i * 7); b[i] = a[i]; c[i] = a[i]; }
    c[399] ^= 0x01;
    printf("%d %d\n", shot_fnv(a, 400) == shot_fnv(b, 400), shot_fnv(a, 400) != shot_fnv(c, 400));
    return 0;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -w -I3ds/include -o $N/t4 $N/t4.c || { echo "shotchk FAIL build t4"; exit 1; }
res4=$($N/t4) || { echo "shotchk FAIL run t4"; exit 1; }
[ "$res4" = "1 1" ] || { echo "shotchk FAIL case 4 ($res4)"; fail=1; }
sh 3ds/tools/hostlink.sh -m32 -w -DSHOTCHK_FAULT2 -I3ds/include -o $N/t4f $N/t4.c || { echo "shotchk FAIL build t4 fault"; exit 1; }
res4f=$($N/t4f) || { echo "shotchk FAIL run t4 fault"; exit 1; }
[ "$res4f" != "1 1" ] || { echo "shotchk seed FAULT2 not caught"; fail=1; }
# case 5 (TOOLDET7): shot_zero gives 1 for an all-zero buffer, 0 for one byte 0x01 at the last place; SHOTCHK_FAULT3 tests byte 0 only.
cat > $N/t5.c <<'EOT'
#include <stdio.h>
#include "pm_shotchk.h"
int main(void) {
    static unsigned char a[400], b[400];
    b[399] = 0x01;
    printf("%d %d\n", shot_zero(a, 400), shot_zero(b, 400));
    return 0;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -w -I3ds/include -o $N/t5 $N/t5.c || { echo "shotchk FAIL build t5"; exit 1; }
res5=$($N/t5) || { echo "shotchk FAIL run t5"; exit 1; }
[ "$res5" = "1 0" ] || { echo "shotchk FAIL case 5 ($res5)"; fail=1; }
sh 3ds/tools/hostlink.sh -m32 -w -DSHOTCHK_FAULT3 -I3ds/include -o $N/t5f $N/t5.c || { echo "shotchk FAIL build t5 fault"; exit 1; }
res5f=$($N/t5f) || { echo "shotchk FAIL run t5 fault"; exit 1; }
[ "$res5f" != "1 0" ] || { echo "shotchk seed FAULT3 not caught"; fail=1; }
# case 6 (TOOLDET7): bench.py frozen() returns a zero text for a `zero 1 ... draws 87` line, None for `zero 0`.
cat > $N/t6.py <<'EOT'
import importlib.util, sys
spec = importlib.util.spec_from_file_location("bench", "3ds/tools/bench.py")
b = importlib.util.module_from_spec(spec)
spec.loader.exec_module(b)
def run(zero):
    p = sys.argv[1] + "_%s.log" % zero
    open(p, "w").write("shot read dma q 0 retry 0 lost 0 draws 87 seq 21 h 53b94dc5 zero %s\n" % zero)
    return b.frozen({"log_path": p})
t, f = run(1), run(0)
print("ok" if t and t.startswith("zero: shot 1 seq 21 draws 87") and f is None else "bad %r %r" % (t, f))
EOT
res6=$(python3 -I $N/t6.py $N/t6) || { echo "shotchk FAIL run t6"; exit 1; }
[ "$res6" = "ok" ] || { echo "shotchk FAIL case 6 ($res6)"; fail=1; }
# case 7 (TOOLDET7): bench.py retry_needed retries only a new log_pass run whose shots are frozen or zero. The seed: a stale record
# (the same shot folder as the previous run) is frozen too, so a naive frozen() check would retry it: the rule must not.
cat > $N/t7.py <<'EOT'
import importlib.util, sys
spec = importlib.util.spec_from_file_location("bench", "3ds/tools/bench.py")
b = importlib.util.module_from_spec(spec)
spec.loader.exec_module(b)
base = sys.argv[1]
def rec(name, zero, result="log_pass", shot="sp_%s" % 1):
    p = base + "_%s_%s.log" % (name, zero)
    open(p, "w").write("shot read dma q 0 retry 0 lost 0 draws 87 seq 21 h 53b94dc5 zero %s\n" % zero)
    return {"log_path": p, "shot_path": shot, "result": result}
new = rec("new", 1)
stale = rec("stale", 1, shot="sp_old")
ok = (b.retry_needed(new, None)
      and not b.retry_needed(stale, stale)
      and not b.retry_needed(rec("fail", 1, result="fail:6"), None)
      and not b.retry_needed(rec("clean", 0), None))
naive_stale = bool(b.frozen(stale))
print("ok" if ok and naive_stale else "bad %r %r %r" % (ok, naive_stale, b.retry_needed(stale, stale)))
EOT
res7=$(python3 -I $N/t7.py $N/t7) || { echo "shotchk FAIL run t7"; exit 1; }
[ "$res7" = "ok" ] || { echo "shotchk FAIL case 7 ($res7)"; fail=1; }
# case 8 (TOOLDET11): shot_stale gives 1 for an equal hash with draws, 0 for a new hash, 0 with no draws, 0 with no previous shot.
# SHOTCHK_FAULT5 drops the draws test: the no-draw case then gives 1.
cat > $N/t8.c <<'EOT'
#include <stdio.h>
#include "pm_shotchk.h"
int main(void) {
    printf("%d %d %d %d\n", shot_stale(5, 5, 1, 87), shot_stale(6, 5, 1, 87), shot_stale(5, 5, 1, 0), shot_stale(5, 5, 0, 87));
    return 0;
}
EOT
sh 3ds/tools/hostlink.sh -m32 -w -I3ds/include -o $N/t8 $N/t8.c || { echo "shotchk FAIL build t8"; exit 1; }
res8=$($N/t8) || { echo "shotchk FAIL run t8"; exit 1; }
[ "$res8" = "1 0 0 0" ] || { echo "shotchk FAIL case 8 ($res8)"; fail=1; }
sh 3ds/tools/hostlink.sh -m32 -w -DSHOTCHK_FAULT5 -I3ds/include -o $N/t8f $N/t8.c || { echo "shotchk FAIL build t8 fault"; exit 1; }
res8f=$($N/t8f) || { echo "shotchk FAIL run t8 fault"; exit 1; }
[ "$res8f" != "1 0 0 0" ] || { echo "shotchk seed FAULT5 not caught"; fail=1; }
[ "$fail" = 0 ] || exit 1
echo "shotchk ok"
