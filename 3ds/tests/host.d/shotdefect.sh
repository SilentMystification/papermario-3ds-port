#!/bin/sh
# HOSTTIER: fast
# TOOLDET9: self-test of bench.py shot_defect (store-time refusal of zero or repeated base shots). Prints "shotdefect ok", exit 1 on a failure.
python3 3ds/tests/basebin/test_shotdefect.py
