#!/bin/sh
# HOSTTIER: fast
# STREAM8/9: replay of the sound start rule per song (3ds/tests/resident/song_samples_test.c) on the committed song table
# (3ds/tests/resident/song_samples.tsv, from the songscan log by 3ds/tools/song_samples_from_log.py): 48 MB and 64 MB caches.
set -e
T=/tmp/resident_songsamp_$$
gcc -w -O1 -o $T 3ds/tests/resident/song_samples_test.c
$T 3ds/tests/resident/song_samples.tsv 48 64
rm -f $T
