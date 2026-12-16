#!/bin/sh
f="$1" # TOOLDET4 E1a: synchronous Azahar file operations (emulated time); deterministic async stays off (it froze the game, base_det2.txt)
sed -i -e 's/^async_fs_operations=.*/async_fs_operations=false/' -e 's/^async_fs_operations\\default=.*/async_fs_operations\\default=false/' \
  -e 's/^deterministic_async_operations=.*/deterministic_async_operations=false/' \
  -e 's/^deterministic_async_operations\\default=.*/deterministic_async_operations\\default=false/' "$f"
for l in 'async_fs_operations=false' 'async_fs_operations\\default=false' 'deterministic_async_operations=false' 'deterministic_async_operations\\default=false'; do
  grep -q "^$l\$" "$f" || { echo "azcfg_det: line $l missing in $f"; exit 8; }
done
