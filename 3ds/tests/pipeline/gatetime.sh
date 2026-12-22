#!/bin/sh
# GATETIME (PIPE12): the gate time budget. Reads build3ds/out/merge_time_<row>.txt of the main folder (GT_DIR overrides it: the self test
# and a manual check). Only the code merges count: a line with code=1 (merge_row.sh writes it when the row changes a file outside docs/).
# The newest 10 code merges (current) against the 10 before (base). FAIL when the median total of current is more than 25 percent above
# the base median, or when one stage (build c0 host tests) doubles and grows by 10 s or more (the stage is printed). SKIP (exit 0)
# when fewer than 10 code rows exist, or when no base row exists (10 rows: the base needs 11 or more).
#   sh 3ds/tests/pipeline/gatetime.sh             the check of the main folder (exit 1 on FAIL)
#   sh 3ds/tests/pipeline/gatetime.sh --selftest  seeded folders: a stable run passes, a total +40 percent fails, a doubled stage fails,
#                                                 a 2 s c0 (1 s base) passes (the 10 s floor), 9 rows skip.
set -u
gt_vals() { # <file list> <key>: one value per file (0 when the key is absent)
    for f in $1; do awk -v k="$2" '{ for (i = 1; i <= NF; i++) { split($i, a, "="); if (a[1] == k) { print a[2]; found = 1 } } } END { if (!found) print 0 }' "$f"; done
}
gt_med() { # median of the numbers on stdin (even count: the integer mean of the two middle values)
    sort -n | awk '{ v[NR] = $1 } END { if (NR == 0) { print 0; exit } if (NR % 2) print v[(NR + 1) / 2]; else print int((v[NR / 2] + v[NR / 2 + 1]) / 2) }'
}
gt_check() { # <folder>: 0 pass, 1 FAIL (named lines printed), 2 SKIP
    d=$1
    rows=$(ls -t "$d"/merge_time_*.txt 2>/dev/null | while read -r f; do grep -q ' code=1' "$f" && echo "$f"; done)
    n=$(printf '%s\n' "$rows" | grep -c .)
    if [ "$n" -lt 10 ]; then echo "SKIP gatetime: $n code rows (10 needed)"; return 2; fi
    cur=$(printf '%s\n' "$rows" | head -n 10); base=$(printf '%s\n' "$rows" | sed -n '11,20p')
    if [ -z "$base" ]; then echo "SKIP gatetime: no base row (11 code rows needed for a base)"; return 2; fi
    tc=$(gt_vals "$cur" total | gt_med); tb=$(gt_vals "$base" total | gt_med)
    echo "gatetime: $n code rows; total median $tc s (newest 10) against $tb s (10 before)"
    rc=0
    if [ "$((tc * 100))" -gt "$((tb * 125))" ]; then echo "FAIL gatetime: total median $tc s is more than 25 percent above $tb s"; rc=1; fi
    for k in build c0 host tests; do
        sc=$(gt_vals "$cur" "$k" | gt_med); sb=$(gt_vals "$base" "$k" | gt_med)
        if [ "$sb" -gt 0 ] && [ "$sc" -ge "$((sb * 2))" ] && [ "$((sc - sb))" -ge 10 ]; then echo "FAIL gatetime: stage $k doubled: $sb s -> $sc s"; rc=1; fi
    done
    [ "$rc" = 0 ] && echo "gatetime PASS"
    return $rc
}
gt_row() { # <file> <total> <build> <c0> <host> <tests> <code>: one merge_time line
    printf 'build=%s c0=%s host=%s tests=%s total=%s code=%s\n' "$3" "$4" "$5" "$6" "$2" "$7" > "$1"
}
if [ "${1:-}" = --selftest ]; then
    T=$(mktemp -d) || exit 2
    trap 'rm -rf "$T"' EXIT
    mk() { # <case> <count>: rows r1 (newest) .. r<count>, base values (total 100, build 50, c0 1, host 30, tests 19, code 1)
        mkdir -p "$T/$1"; i=1
        while [ "$i" -le "$2" ]; do gt_row "$T/$1/merge_time_r$i.txt" 100 50 1 30 19 1; touch -d "@$((2000000000 - i * 100))" "$T/$1/merge_time_r$i.txt"; i=$((i + 1)); done
    }
    setrow() { gt_row "$T/$1/merge_time_r$2.txt" "$3" "$4" "$5" "$6" "$7" 1; touch -d "@$((2000000000 - $2 * 100))" "$T/$1/merge_time_r$2.txt"; }
    fail() { echo "FAIL gatetime selftest: $*"; exit 1; }
    mk stable 20; gt_check "$T/stable" > /dev/null; [ $? = 0 ] || fail "a stable run did not pass"
    mk total 20; i=1; while [ $i -le 10 ]; do setrow total $i 140 50 1 30 19; i=$((i + 1)); done
    gt_check "$T/total" > "$T/o_total"; [ $? = 1 ] || fail "a total 40 percent above the base passed"
    grep -q "FAIL gatetime: total median" "$T/o_total" || fail "the total FAIL line is missing"
    mk stage 20; i=1; while [ $i -le 10 ]; do setrow stage $i 100 100 1 30 19; i=$((i + 1)); done
    gt_check "$T/stage" > "$T/o_stage"; [ $? = 1 ] || fail "a doubled build stage passed"
    grep -q "FAIL gatetime: stage build doubled" "$T/o_stage" || fail "the stage name is not printed"
    mk floor 20; i=1; while [ $i -le 10 ]; do setrow floor $i 100 50 2 30 19; i=$((i + 1)); done
    gt_check "$T/floor" > /dev/null; [ $? = 0 ] || fail "a c0 of 1 to 2 s failed (the 10 s floor)"
    mk nine 9; gt_check "$T/nine" > "$T/o_nine"; [ $? = 2 ] || fail "9 rows did not skip"
    grep -q "^SKIP gatetime" "$T/o_nine" || fail "9 rows: no SKIP line"
    mk ten 10; gt_check "$T/ten" > /dev/null; [ $? = 2 ] || fail "10 rows (no base) did not skip"
    echo "gatetime selftest ok (stable pass, total +40 percent fail, doubled stage fail named, 10 s floor, 9 and 10 rows skip)"
    exit 0
fi
MAIN=$(cd "$(git rev-parse --git-common-dir)/.." && pwd) || exit 2
GT_DIR=${GT_DIR:-$MAIN/build3ds/out}
sh "$0" --selftest || exit 1
gt_check "$GT_DIR"; rc=$?
[ "$rc" = 1 ] && exit 1
exit 0
