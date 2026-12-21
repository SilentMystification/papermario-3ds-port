#!/bin/sh
# du_path_test.sh: builds the kit's files.c name mapping with the host test du_path_test.c and runs it.
# Seeded fault: a copy of files.c with the data/ mapping removed must fail the test (exit 1 expected).
set -e
cd "$(dirname "$0")/../.." || exit 2
K=libs/ctr-devkit/devupdate
O=build3ds/out/du_path
mkdir -p "$O"
gcc -Wall -Werror -I libs/ctr-devkit/include -I "$K" -o "$O/du_path_test" "$K/files.c" 3ds/tools/du_path_test.c -lm 2>/dev/null \
  || gcc -Wall -I libs/ctr-devkit/include -I "$K" -o "$O/du_path_test" "$K/files.c" 3ds/tools/du_path_test.c
"$O/du_path_test" || { echo "FAIL du_path_test"; exit 1; }
# seeded fault: data_rel never matches; the test must fail
sed 's/if (strcmp(rel, "data") == 0) {/if (0) {/; s/if (strncmp(rel, "data\/", 5) == 0) {/if (0) {/' "$K/files.c" > "$O/files_fault.c"
gcc -w -I libs/ctr-devkit/include -I "$K" -o "$O/du_path_fault" "$O/files_fault.c" 3ds/tools/du_path_test.c
if "$O/du_path_fault" > /dev/null; then echo "FAIL du_path_test: seeded fault passed"; exit 1; fi
echo "du_path_test ok (seeded fault fails)"
