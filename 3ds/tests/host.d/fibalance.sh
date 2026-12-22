#!/bin/sh
# HOSTTIER: fast
# FLKRX8b: every per-loop FI_OPEN closes on each exit path (3ds/tools/fi_balance.py). The seeded fixtures (bare continue, unclosed) must be flagged.
python3 3ds/tools/fi_balance.py --selftest || { echo "fibalance FAIL selftest"; exit 1; }
python3 3ds/tools/fi_balance.py || { echo "fibalance FAIL scan"; exit 1; }
echo "fibalance ok"
