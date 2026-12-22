# GENKEY: seeded faults of the read-set keys (3ds/tools/readkey.sh with gencache.sh gc_get/gc_put). Cases: first put and hit;
# HOSTTIER: fast
# a changed id of a read file misses; a changed id of a listed file that was not read hits; a changed stored output misses and
# its entry goes; PM_CACHE=off and check never hit; a file added to or removed from a listed folder, a created probe, and a file in a new subfolder miss (a file in an unlisted folder hits; sh and python agree);
# a trace without a must file stops (exit 1); rk_paths adds a GC_EXCL output.
# TESTFIX: the unit stores its own entries with gc_put, which writes nothing under PM_CACHE=off (a cold run): the unit runs with
# the cache on; the off and check cases set their own PM_CACHE.
PM_CACHE=on; export PM_CACHE
ROOT_TOOLS=$(pwd)/3ds/tools; T=/tmp/genkey; rm -rf $T; mkdir -p $T/gc $T/w/a $T/out
OUT=$T/out; MAIN_ROOT=$T; GENCACHE_DIR=$T/gc
. 3ds/tools/gencache.sh
. 3ds/tools/readkey.sh
GC_EXCL="a/gen.c"
fail() { echo "genkey FAIL: $1"; rm -rf $T; exit 1; }
printf 'a/r1.c\tb:1111\na/r2.h\tb:2222\na/u1.c\tb:3333\n' > $T/ids.txt
printf 'out1\n' > $T/w/o1.txt
cd $T/w || exit 1
printf 'gen\n' > a/gen.c
rk_paths $T/ids.txt a > $T/paths.txt
[ "$(cat $T/paths.txt | tr '\n' ' ')" = "a/gen.c a/r1.c a/r2.h a/u1.c " ] || fail "rk_paths: $(cat $T/paths.txt | tr '\n' ' ')"
printf 'cc1\ta/r1.c\nsh\ta/r2.h\nsh\tnew/made.o\npython3\ta/gen.c\n' > $T/log.txt
rk_reads $T/log.txt $T/paths.txt $T/reads.txt a/r1.c
[ "$(cat $T/reads.txt | tr '\n' ' ')" = "a/gen.c a/r1.c a/r2.h " ] || fail "rk_reads: $(cat $T/reads.txt | tr '\n' ' ')"
( rk_reads $T/log.txt $T/paths.txt $T/r2.txt a/u1.c ) 2>/dev/null && fail "a trace without a must file passed"
K0="t v1"
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt && fail "hit on an empty store"
gc_put "$RK_DIR" "$(rk_full "$K0" $T/ids.txt $T/reads.txt)" o.txt:$T/w/o1.txt reads.txt:$T/reads.txt || fail "put"
rm -f $T/w/o1.txt
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt || fail "no hit after put"
[ "$(cat $T/w/o1.txt)" = out1 ] || fail "hit gave other bytes"
printf 'a/r1.c\tb:1111\na/r2.h\tb:2222\na/u1.c\tb:9999\n' > $T/ids.txt
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt || fail "an unread file edit missed"
printf 'a/r1.c\tb:1112\na/r2.h\tb:2222\na/u1.c\tb:9999\n' > $T/ids.txt
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt && fail "a read file edit hit"
printf 'a/r1.c\tb:1111\na/r2.h\tb:2222\na/u1.c\tb:3333\n' > $T/ids.txt
printf 'gen2\n' > a/gen.c
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt && fail "a GC_EXCL output edit (hashed from the disk) hit"
printf 'gen\n' > a/gen.c
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt || fail "no hit after the revert"
rk_get tg "K0 other" $T/ids.txt o.txt:$T/w/o1.txt && fail "another K0 hit"
PM_CACHE=off rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt && fail "PM_CACHE=off hit"
PM_CACHE=check rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt && fail "PM_CACHE=check hit"
# PIPE3B folder and probe cases (no path list in K0). The read list holds a listed folder "a/" and a failed open "!a/probe.h"; RK_PATHS is
# the tar list. A file added to or removed from the listed folder, a created probe and a file in a new subfolder miss; a file in a
# folder nobody listed hits; the sh and python rk_ids give one text.
printf 'a/gen.c\na/r1.c\na/r2.h\na/\n!a/probe.h\n!x/none.h\n' | LC_ALL=C sort > $T/reads2.txt
K0D="t v7"
RK_PATHS=$T/paths.txt
tarlist() { rk_paths $T/ids.txt a b > $T/paths.txt; }
tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt && fail "folder case: hit on an empty store"
gc_put "$RK_DIR" "$(rk_full "$K0D" $T/ids.txt $T/reads2.txt)" o.txt:$T/w/o1.txt reads.txt:$T/reads2.txt || fail "folder put"
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt || fail "folder case: no hit after put"
rk_ids $T/ids.txt $T/reads2.txt | grep -q '^dirs ' || fail "no dirs line"
rk_ids $T/ids.txt $T/reads2.txt | grep -q '^created ' || fail "no created line"
cp $T/ids.txt $T/ids0.txt
printf 'a/new.c\tb:4444\n' >> $T/ids.txt; LC_ALL=C sort -o $T/ids.txt $T/ids.txt; tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt && fail "a file added to a listed folder hit"
grep -v '^a/u1.c' $T/ids0.txt > $T/ids.txt; tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt && fail "a file removed from a listed folder hit"
cp $T/ids0.txt $T/ids.txt; printf 'a/probe.h\tb:5555\n' >> $T/ids.txt; LC_ALL=C sort -o $T/ids.txt $T/ids.txt; tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt && fail "a created probed-missing file hit"
cp $T/ids0.txt $T/ids.txt; printf 'x/none.h\tb:6666\n' >> $T/ids.txt; LC_ALL=C sort -o $T/ids.txt $T/ids.txt
rk_paths $T/ids.txt a b x > $T/paths.txt
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt && fail "a created probe in an unlisted folder hit"
cp $T/ids0.txt $T/ids.txt; printf 'a/sub/z.c\tb:7777\n' >> $T/ids.txt; LC_ALL=C sort -o $T/ids.txt $T/ids.txt; tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt && fail "a file in a new subfolder of a listed folder hit"
cp $T/ids0.txt $T/ids.txt; printf 'b/other.c\tb:8888\n' >> $T/ids.txt; LC_ALL=C sort -o $T/ids.txt $T/ids.txt; tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt || fail "a file in a folder nobody listed missed"
cp $T/ids0.txt $T/ids.txt; tarlist
rk_get td "$K0D" $T/ids.txt o.txt:$T/w/o1.txt || fail "folder case: no hit after the revert"
# the python key text equals the shell key text (build_key.py finds the entries that build.sh stores)
printf 'b/other.c\tb:8888\n' >> $T/ids.txt; printf 'a/sub/z.c\tb:7777\n' >> $T/ids.txt; LC_ALL=C sort -o $T/ids.txt $T/ids.txt
tarlist
sh_txt=$(rk_ids $T/ids.txt $T/reads2.txt)
py_txt=$(OUT=$T/out python3 -c '
import sys
sys.path.insert(0, "'"$ROOT_TOOLS"'")
import build_key as b
idm = dict(l.split("\t", 1) for l in open("'$T'/ids.txt").read().split("\n") if l)
reads = [l for l in open("'$T'/reads2.txt").read().split("\n") if l]
paths = [l for l in open("'$T'/paths.txt").read().split("\n") if l]
print(b.rk_ids(idm, reads, paths))')
[ "$sh_txt" = "$py_txt" ] || fail "sh and python rk_ids differ: [$sh_txt] [$py_txt]"
cp $T/ids0.txt $T/ids.txt
unset RK_PATHS
e=$(ls -d $T/gc/tg/*/*/ | head -1); printf X >> $e/o.txt
rk_get tg "$K0" $T/ids.txt o.txt:$T/w/o1.txt 2>/dev/null && fail "a changed stored byte hit"
[ -d "$e" ] && fail "the failed entry stayed"
cd / && rm -rf $T
echo "genkey ok (paths, reads, must, hit, unread hit, read miss, excl miss, K0, off, check, file added, file removed, folder read, failed open, sh-py, byte)"
