#!/bin/sh
# HOSTTIER: fast
# BASEREUSE: self-test of bench.py base_alias, base_adopt and cmppass_put (test_baseadopt.py). Prints "baseadopt ok", exit 1 on a failure.
python3 3ds/tests/basebin/test_baseadopt.py
