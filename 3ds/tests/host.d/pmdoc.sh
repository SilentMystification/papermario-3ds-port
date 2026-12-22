#!/bin/sh
# HOSTTIER: fast
# PMDOC (PIPE3 S7): docs/pipeline.md agrees with `sh 3ds/pm --help`, `sh 3ds/pm <cmd> --help` and the code, both ways.
#   flags: every --flag of the help (all commands) is in the doc, and every --flag of the doc is in the help.
#   exits: the exit codes of the help are the doc rows "| N |"; each `exit N` of 3ds/pm, merge_row.sh and audit.sh is a help code.
#   env:   the env vars of the help are the doc rows "| `NAME` |"; each one is read in the code (word match).
# Seeded: five broken copies of the doc (a row removed, a row added, a flag renamed, a flag added) must fail.
# Prints "pmdoc ok", exit 1 on a failure. Run from the repo root: HOSTTMP is the container /tmp.
LC_ALL=C; export LC_ALL
DOC=${PMDOC_DOC:-docs/pipeline.md}
T=/tmp/pmdoc_unit # FAST1 HSFIX: a fixed folder (mktemp names differ on every run: the unit never hit)
rm -rf "$T"; mkdir -p "$T" || exit 2
trap 'rm -rf "$T"' EXIT
fail=0
bad() { echo "pmdoc FAIL: $1"; fail=1; }

for c in "" build test gate audit status push-build; do
    if [ -z "$c" ]; then sh 3ds/pm --help > $T/h_top.txt 2>&1 || { bad "sh 3ds/pm --help exits non-zero"; }
    else sh 3ds/pm "$c" --help > $T/h_$c.txt 2>&1 || bad "sh 3ds/pm $c --help exits non-zero"; fi
done
cat $T/h_*.txt | grep -o -- '--[a-z][a-z-]*' | sort -u > $T/hflags
awk '/^exit codes:/{f=1;next} /^[a-z ]+:$/{f=0} f && /^  [0-9]+ /{print $1}' $T/h_top.txt | sort -u > $T/hexit
awk '/^env vars:/{f=1;next} /^[a-z ]+:$/{f=0} f && /^  [A-Z_]+ /{print $1}' $T/h_top.txt | sort -u > $T/henv
grep -h -o -E 'exit [0-9]+' 3ds/pm 3ds/tools/merge_row.sh 3ds/tools/pm.d/audit.sh | awk '{print $2}' | sort -u > $T/cexit
for f in hflags hexit henv cexit; do [ -s $T/$f ] || bad "empty help or code list: $f"; done

# check <doc>: returns 1 (and prints the differences) when the doc disagrees with the help or the code
check() {
    d=$1; r=0
    grep -o -- '--[a-z][a-z-]*' "$d" | sort -u > $T/dflags
    x=$(comm -3 $T/hflags $T/dflags | tr -s '\t\n' '  ')
    [ -z "$x" ] || { echo "pmdoc FAIL: flags differ (help, doc): $x"; r=1; }
    grep -E '^\| [0-9]+ \|' "$d" | awk -F'|' '{gsub(/ /, "", $2); print $2}' | sort -u > $T/dexit
    x=$(comm -3 $T/hexit $T/dexit | tr -s '\t\n' '  ')
    [ -z "$x" ] || { echo "pmdoc FAIL: exit codes differ (help, doc): $x"; r=1; }
    x=$(comm -23 $T/cexit $T/hexit | tr '\n' ' ')
    [ -z "$x" ] || { echo "pmdoc FAIL: exit codes in the code not in the help: $x"; r=1; }
    grep -E '^\| `[A-Z_]+` \|' "$d" | awk -F'`' '{print $2}' | sort -u > $T/denv
    x=$(comm -3 $T/henv $T/denv | tr -s '\t\n' '  ')
    [ -z "$x" ] || { echo "pmdoc FAIL: env vars differ (help, doc): $x"; r=1; }
    return $r
}

check "$DOC" || fail=1
for v in $(cat $T/henv); do
    grep -q -w -- "$v" 3ds/pm 3ds/tools/merge_row.sh 3ds/tools/nd_host_test.sh 3ds/build.sh 3ds/tools/pm.d/audit.sh || bad "env var $v is in the help but no code reads it"
done

# seeded: each broken copy must fail the check
S=$T/seed; mkdir -p $S
sed '/^| 11 |/d' "$DOC" > $S/s1.md
{ cat "$DOC"; echo '| 12 | seeded row'; } > $S/s2.md
sed '/^| `PM_CACHE` |/d' "$DOC" > $S/s3.md
sed 's/--unit/--onlyunit/g' "$DOC" > $S/s4.md
{ cat "$DOC"; echo '`--bogus`'; } > $S/s5.md
for s in 1 2 3 4 5; do
    check $S/s$s.md > /dev/null 2>&1 && bad "seeded doc s$s passed the check (a broken copy must fail)"
done

[ "$fail" = 0 ] && echo "pmdoc ok"
exit $fail
