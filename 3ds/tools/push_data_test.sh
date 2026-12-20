#!/bin/sh
# push_data_test.sh: host test of push_data.py (fake devlink). Then the seeded fault: push_data.py without the manifest put must fail.
cd "$(dirname "$0")/../.." || exit 2
O=build3ds/out/push_data_test
mkdir -p "$O"
python3 3ds/tools/push_data_test.py || { echo "FAIL push_data_test"; exit 1; }
sed 's/if a.only is None and (pushed or not same):/if False:/' 3ds/tools/push_data.py > "$O/push_data_fault.py"
cmp -s 3ds/tools/push_data.py "$O/push_data_fault.py" && { echo "FAIL seed not applied"; exit 1; }
if PD_PUSH="$O/push_data_fault.py" python3 3ds/tools/push_data_test.py > /dev/null 2>&1; then echo "FAIL push_data_test: seeded fault passed"; exit 1; fi
echo "push_data_test ok (seeded fault fails)"
