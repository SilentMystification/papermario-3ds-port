#!/bin/sh
# HOSTTIER: fast
# LAG1W: palette batch winding. A triangle of the other cull side is emitted reversed in the open batch (no flush); one determinant per palette entry.
# nd_wind_batch_test.c replays a fixed input through the old rule (main) and the new one: the normalized stream is byte-equal at 0, 5 and 50 percent,
# the raw stream is byte-equal at 0 percent, and the costs stay under the bounds (0.1 determinant evaluations per triangle, 1.0 flush per 1000 triangles).
set -e
D=/tmp/nd_wind_batch_test
gcc -Wall -Wextra -Werror -I include -o $D 3ds/tools/nd_wind_batch_test.c -lm
$D
