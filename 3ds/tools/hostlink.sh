#!/bin/sh
# HOSTLINK: gcc for the host.d units, same arguments as gcc. A call that compiles .c sources and links them in one step is never
# cached by ccache (a link is uncacheable), so every unit recompiled its LIBS set on each link (PIPE5, measured: ccache 46% uncacheable).
# Here each .c source compiles alone with gcc -c (ccache keeps the object, keyed by content and flags), then the objects link.
# Flags of the call go to every compile and to the link. Object files are removed after the link. Words must not contain spaces.
set -e
set -f
D=/tmp/hl; mkdir -p "$D"
out=a.out; cf=""; lk=""; srcs=""; n=0
while [ $# -gt 0 ]; do
    case "$1" in
        -o) out=$2; shift ;;
        -I|-D|-U|-include|-isystem) cf="$cf $1 $2"; shift ;;
        -l*|-L*|-Wl,*|-static|-shared|-pthread) lk="$lk $1" ;;
        -*) cf="$cf $1"; lk="$lk $1" ;;
        *.c) srcs="$srcs $1" ;;
        *) lk="$lk $1" ;;
    esac
    shift
done
objs=""
for s in $srcs; do
    n=$((n + 1)); o="$D/hl$$_$n.o"
    gcc -c $cf -o "$o" "$s"
    objs="$objs $o"
done
gcc -o "$out" $objs $lk
rm -f $objs
