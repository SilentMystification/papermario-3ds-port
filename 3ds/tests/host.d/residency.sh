#!/bin/sh
# HOSTTIER: fast
# RESIDENT1: self-test of the residency census (3ds/tools/residency_census.py) on a synthetic fixture. Prints "residency ok", exit 1 on a failure.
python3 3ds/tools/residency_census.py --selftest
