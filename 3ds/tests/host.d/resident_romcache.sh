#!/bin/sh
# HOSTTIER: fast
# STREAM2: block cache of the streamed ROM (3ds/src/pm_romcache.c): random and sequential walks equal the file, pinned slots stay.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_romcache_$$
gcc $F -o $T 3ds/tests/resident/romcache_test.c 3ds/src/pm_romcache.c
$T
rm -f $T
