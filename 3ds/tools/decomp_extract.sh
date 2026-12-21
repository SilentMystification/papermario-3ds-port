#!/bin/sh
# decomp_extract.sh REGION...: run the decomp extraction (configure splits the baserom, ninja makes the asset targets)
# for each region that has ver/<region>/baserom.z64. Writes assets/<region> and ver/<region>/build/assets/<region> (git-ignored).
# Needs, all outside the repo tree (build3ds/ is git-ignored):
#   build3ds/decomp_venv   python env: tools/configure/requirements.txt, splat64==0.31.0, crunch64 (uv venv + uv pip install)
#   build3ds/cargo_root/bin  pigment64 0.4.2 and crunch64-cli 0.3.1 (cargo install --root build3ds/cargo_root)
#   mips-linux-gnu-objcopy and -ld: on PATH, or a docker image PM_MIPS_IMAGE (default pm3ds-mipsbin:1, built from
#   build3ds/mipsbin/Dockerfile.mips: debian bookworm + binutils-mips-linux-gnu). The shims are written to build3ds/mipsbin/bin.
# The compilers under tools/build/cc (ido5.3, gcc2.7.2, egcs, gcc) are not in the repo: a C object of the asset list fails (cc_272 rule).
# Output: build3ds/out/extract_<region>_cfg.txt (configure), extract_<region>_ninja.txt (ninja), one summary line per region.
cd "$(dirname "$0")/../.." || exit 2
ROOT=$(pwd)
MIPS_IMG=${PM_MIPS_IMAGE:-pm3ds-mipsbin:1}
if ! command -v mips-linux-gnu-objcopy >/dev/null 2>&1; then
    mkdir -p "$ROOT/build3ds/mipsbin/bin"
    for t in objcopy ld; do
        printf '#!/bin/sh\nexec docker run --rm -i -v "$PWD":"$PWD" -w "$PWD" %s mips-linux-gnu-%s "$@"\n' "$MIPS_IMG" "$t" > "$ROOT/build3ds/mipsbin/bin/mips-linux-gnu-$t"
        chmod +x "$ROOT/build3ds/mipsbin/bin/mips-linux-gnu-$t"
    done
    PATH="$ROOT/build3ds/mipsbin/bin:$PATH"
fi
PATH="$ROOT/build3ds/cargo_root/bin:$ROOT/build3ds/decomp_venv/bin:$PATH"
export PATH
for r in "$@"; do
    if [ ! -f "ver/$r/baserom.z64" ]; then echo "$r: no ver/$r/baserom.z64"; continue; fi
    python3 tools/configure/src/configure/main.py "$r" > "build3ds/out/extract_${r}_cfg.txt" 2>&1 || { echo "$r: configure failed (build3ds/out/extract_${r}_cfg.txt)"; continue; }
    ninja -t targets all | cut -d: -f1 | grep -E "^assets/$r/|^ver/$r/build/assets/$r/" > "build3ds/out/extract_${r}_targets.txt"
    ninja -k 0 -j16 $(cat "build3ds/out/extract_${r}_targets.txt") > "build3ds/out/extract_${r}_ninja.txt" 2>&1
    rc=$?
    echo "$r: ninja rc=$rc targets=$(wc -l < build3ds/out/extract_${r}_targets.txt) failed=$(grep -c '^FAILED' build3ds/out/extract_${r}_ninja.txt) assets_files=$(find "assets/$r" -type f 2>/dev/null | wc -l) build_asset_files=$(find "ver/$r/build/assets/$r" -type f 2>/dev/null | wc -l)"
done
