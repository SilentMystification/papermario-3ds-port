#!/bin/sh
# GENKEY: read-set keys for a traced step (a generator of 3ds/build.sh, the gfx table of nd_host_test.sh). Sourced after
# src_sync.sh (in_manifest) and gencache.sh (gc_get, gc_put, GC_EXCL). Cache safety (docs/handoff/plan_buildspeed.md):
# - the step runs in the host image on a tar of exactly its path list (rk_paths) and logs every file it reads, every folder it
#   lists and every failed open below /work (3ds/tools/readtrace.c, LD_PRELOAD, RT_KINDS=1, RK_TRACE below);
# - K0 = the step text, the image id, the assets and the trace tool. No path list: a key holds content only;
# - the full key = K0 plus "path id" of every traced file read (in_manifest content id; a generator output of GC_EXCL is hashed
#   from the disk), the name lists of the traced folders and the failed opens that exist now (rk_ids); an entry stores its read
#   list (reads.txt) with the outputs, all under out.sha1. A lookup recomputes the full key of each stored read list of K0 and
#   needs key.txt and every file hash to match (gc_get). A changed read, a changed listing or a created probe misses; a file
#   that the step did not read, list or probe changes nothing.
# Self-tests: 3ds/tests/host.d/readtrace.sh (the trace), 3ds/tests/host.d/genkey.sh (key: a read file misses, an unread hits).

# RK_SO: container text that builds the trace shim for 32 and 64 bit programs (cwd /work, 3ds/tools/readtrace.c in the tar).
RK_SO='mkdir -p /tmp/rt; for p in x86_64 i386 i486 i586 i686; do mkdir -p /tmp/rt/$p; done; gcc -m64 -O2 -shared -fPIC -o /tmp/rt/x86_64/rt.so 3ds/tools/readtrace.c -ldl; gcc -m32 -O2 -shared -fPIC -o /tmp/rt/i386/rt.so 3ds/tools/readtrace.c -ldl; for p in i486 i586 i686; do cp /tmp/rt/i386/rt.so /tmp/rt/$p/rt.so; done; rm -f /tmp/rt/log'
# RK_TRACE: the prefix of a traced command (log /tmp/rt/log: "<exe><TAB><path below /work>").
RK_TRACE='PYTHONSAFEPATH=1 RT_KINDS=1 RT_LOG=/tmp/rt/log RT_ROOT=/work/ LD_PRELOAD=/tmp/rt/\$PLATFORM/rt.so'
# RKID: the trace tool is part of every K0 (it is compiled before the trace starts, so no trace names it).
rk_id() { cat 3ds/tools/readtrace.c 3ds/tools/readkey.sh | sha1sum | cut -c1-40; }

# rk_pathsum <paths file>: the sha1 of a path list. Only nd_host_test.sh (its whole-run key) still calls it; no generator key does.
rk_pathsum() { sha1sum < "$1" | cut -c1-40; }

# rk_paths <idfile> <path>...: the tar list of a step: the files of <idfile> (in_manifest lines) under the paths, plus the
# generator outputs of GC_EXCL under the paths that exist on the disk now (their idfile lines can be older).
rk_paths() {
    rf=$1; shift
    { awk -F'\t' -v L="$*" 'BEGIN { n = split(L, a, " ") } { for (i = 1; i <= n; i++) if ($1 == a[i] || index($1, a[i] "/") == 1) { print $1; next } }' "$rf"
      for x in $GC_EXCL; do for p in "$@"; do case $x in "$p"|"$p"/*) [ -f "$x" ] && echo "$x" ;; esac; done; done; } | LC_ALL=C sort -u
}

# rk_ids <idfile> <reads file>: the key lines of a read list. The tar list of the step is $RK_PATHS (a file of paths, C sorted;
# default: the paths of <idfile>). A read line is a file "path", a folder "path/" ("./" the root) or a failed open "!path"
# (readtrace.c with RT_KINDS=1):
# - a file: "path<TAB>id" (the idfile id, else (GC_EXCL or not listed) d:<sha1 of the disk file>, or "-" when it is gone);
# - the folders: one line "dirs <sha1>" of the text "<folder><TAB><names of its entries in the tar list, blank separated>" per
#   folder (a subfolder name ends in "/"): a file added to or removed from a folder the step listed changes it;
# - the failed opens: one line "created <sha1>" of the paths that are in the tar list now (a file or a folder): a probed file
#   that now exists changes it. A file added that the step neither read nor listed nor probed changes nothing.
# Both lines are there only when the read list holds a folder or a failed open.
rk_ids() {
    # BUILDO: awk joins the lists (a shell read loop cost about 1 s per 1000 reads in Git Bash); only the "?" paths (few) are hashed.
    rq=${OUT:-.}/.rkq.$$
    rp=${RK_PATHS:-$rq.p}
    [ -n "$RK_PATHS" ] || cut -f1 "$1" > $rq.p
    awk -v F=$rq -F'	' '{ if ($0 ~ /\/$/) { d = substr($0, 1, length($0) - 1); print (d == "." ? "." : d) > (F ".d") } else if (substr($0, 1, 1) == "!") print substr($0, 2) > (F ".a"); else print > (F ".f") }' "$2"
    for e in d a f; do [ -f $rq.$e ] || : > $rq.$e; done
    awk -F'	' -v X="$GC_EXCL" 'BEGIN { m = split(X, x, " "); for (i = 1; i <= m; i++) ex[x[i]] = 1 }
        FILENAME == ARGV[1] { if (!($1 in ex)) id[$1] = $2; next } !($1 in id) { print $1 }' "$1" $rq.f > $rq.q
    : > $rq.u
    while IFS= read -r p; do
        if [ -f "$p" ]; then i="d:$(sha1sum < "$p" | cut -c1-40)"; else i=-; fi
        printf '%s\t%s\n' "$p" "$i" >> $rq.u
    done < $rq.q
    awk -F'	' -v X="$GC_EXCL" 'BEGIN { m = split(X, x, " "); for (i = 1; i <= m; i++) ex[x[i]] = 1 }
        FILENAME == ARGV[1] { u[$1] = $2; next } FILENAME == ARGV[2] { if (!($1 in ex)) id[$1] = $2; next }
        { print $1 "	" (($1 in id) ? id[$1] : u[$1]) }' $rq.u "$1" $rq.f
    if [ -s $rq.d ] || [ -s $rq.a ]; then
        LC_ALL=C sort -u $rq.d > $rq.d2; LC_ALL=C sort -u $rq.a > $rq.a2
        awk -F'	' 'FILENAME == ARGV[1] { want[$1] = 1; ord[++n] = $1; next }
            { k = split($0, c, "/"); par = "."
              for (i = 1; i <= k; i++) { nm = c[i] (i < k ? "/" : "")
                  if (par in want && last[par] != nm) { last[par] = nm; kids[par] = kids[par] (kids[par] == "" ? "" : " ") nm }
                  par = (par == "." ? c[i] : par "/" c[i]) } }
            END { for (i = 1; i <= n; i++) print ord[i] "	" kids[ord[i]] }' $rq.d2 $rp > $rq.dt
        printf 'dirs %s\n' "$(sha1sum < $rq.dt | cut -c1-40)"
        awk 'FILENAME == ARGV[1] { k = split($0, c, "/"); par = ""
                 for (i = 1; i <= k; i++) { par = (par == "" ? c[i] : par "/" c[i]); have[par] = 1 } next }
             ($0 in have) { print }' $rp $rq.a2 > $rq.ct
        printf 'created %s\n' "$(sha1sum < $rq.ct | cut -c1-40)"
    fi
    rm -f $rq.q $rq.u $rq.p $rq.d $rq.a $rq.f $rq.d2 $rq.a2 $rq.dt $rq.ct
}

# rk_full <K0> <idfile> <reads file>: the full key text.
rk_full() { printf '%s\nreads\n%s' "$1" "$(rk_ids "$2" "$3")"; }

# rk_get <gen> <K0> <idfile> <name:path>...: a hit (0) copies the outputs of the entry whose read list gives a full key that
# matches its key.txt and out.sha1 (gc_get). RK_DIR is the K0 folder (gen/<16 hex>).
rk_get() {
    rg=$1; rk0=$2; rid=$3; shift 3
    RK_DIR="$rg/$(printf '%s' "$rk0" | sha1sum | cut -c1-16)"
    case "${PM_CACHE:-on}" in off|check) return 1 ;; esac
    for c in "$GC_ROOT/$RK_DIR"/*/; do
        case $c in *.tmp.*) continue ;; esac
        [ -f "$c/reads.txt" ] || continue
        gc_get "$RK_DIR" "$(rk_full "$rk0" "$rid" "$c/reads.txt")" "$@" && return 0
    done
    return 1
}

# rk_reads <trace log> <paths file> <out reads file> <must>...: the sorted reads: a file only when it is in the tar list (a file
# the step made itself is no input), every folder ("path/") and every failed open ("!path"). Each <must> path must be in the
# reads, else the trace is broken: exit 1, nothing is stored.
rk_reads() {
    cut -f2 "$1" | LC_ALL=C sort -u | awk 'FILENAME == ARGV[1] { p[$0] = 1; next } /\/$/ || substr($0, 1, 1) == "!" || ($0 in p)' "$2" - | LC_ALL=C sort -u > "$3"
    l=$1; ro=$3; shift 3
    for m in "$@"; do grep -qxF "$m" "$ro" || { echo "GENKEY FAULT: the read trace $l lacks $m (readtrace.c). Nothing stored." >&2; exit 1; }; done
}
