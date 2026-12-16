#!/bin/sh
f="$1" # TOOLDET4: Azahar file operations end on emulated time, so a det run does not depend on the host load
sed -i -e 's/^async_fs_operations=.*/async_fs_operations=false/' -e 's/^async_fs_operations\\default=.*/async_fs_operations\\default=false/' \
  -e 's/^deterministic_async_operations=.*/deterministic_async_operations=true/' \
  -e 's/^deterministic_async_operations\\default=.*/deterministic_async_operations\\default=false/' "$f"
for l in 'async_fs_operations=false' 'async_fs_operations\\default=false' 'deterministic_async_operations=true' 'deterministic_async_operations\\default=false'; do
  grep -q "^$l\$" "$f" || { echo "azcfg_det: line $l missing in $f"; exit 8; }
done
