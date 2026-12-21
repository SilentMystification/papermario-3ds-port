#!/bin/sh
# HOSTTIER: fast
# HITCHTEST: transition counter budget (3ds/tools/xfer_budget_test.py). Counts only, no timing. The capture is one det run of xfer_map_shots.
python3 -I 3ds/tools/xfer_budget_test.py 3ds/tests/xfer_capture.txt 3ds/tests/xfer_budget.txt || exit 1
python3 -I 3ds/tools/xfer_budget_test.py --seed || exit 1
