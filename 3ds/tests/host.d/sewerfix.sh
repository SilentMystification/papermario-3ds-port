#!/bin/sh
# HOSTTIER: fast
# SEWERFIX: a native model draw takes its TEXEL1 rename (c.t1only) from its own combine words (nd_cw_t1only), not from plan_k[3]
# (the walker's last plan). The seeded fault puts the old line back in a copy: the check must fail.
chk() {
awk '
  /c\.t1only = \(int\)plan_k\[3\]/ { bad++ }
  /c\.comb_w0 = combw/ { if (!cw) cw = NR }
  /c\.t1only = nd_cw_t1only\(/ { ok_n++; if (cw && NR > cw) okline = 1 }
  END { if (bad == 0 && ok_n == 1 && okline) print "ok"; else print "fail" }
' "$1"
}
N=build3ds/out; mkdir -p $N
[ "$(chk 3ds/src/pm_gpu.c)" = ok ] || { echo "sewerfix FAIL: the edit"; exit 1; }
sed -e 's/memcpy(c\.uvx, t1_s, 16);/c.t1only = (int)plan_k[3]; memcpy(c.uvx, t1_s, 16);/' 3ds/src/pm_gpu.c > $N/sewerfix_seed.c
[ "$(chk $N/sewerfix_seed.c)" = fail ] || { echo "sewerfix FAIL: the seeded fault passed"; exit 1; }
echo "sewerfix ok"
