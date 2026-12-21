#!/bin/sh
# HOSTTIER: fast
# BUDGET3: reads 3ds/tests/resident/audio_class.tsv (the audio hot/cold list from the code read) and checks its shape.
set -e
F="-m32 -w -fno-pie -fsigned-char -fno-strict-aliasing -fno-builtin -I 3ds/src"
T=/tmp/resident_audio_$$
gcc $F -o $T 3ds/tests/resident/audio_class_test.c
$T 3ds/tests/resident/audio_class.tsv
rm -f $T
