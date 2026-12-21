#!/bin/sh
# HOSTTIER: fast
# BASEKEEP2: self-test of bench.py base --check --shots (base_check_shots). Prints "basecheck ok", exit 1 on a failure.
python3 3ds/tests/basebin/test_basecheck.py
