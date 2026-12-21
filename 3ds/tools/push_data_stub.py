#!/usr/bin/env python3
"""Fake devlink for push_data_test.py: logs each call to $PD_LOG (one line: the devupdate args), copies $PD_MANIFEST
to the -o path for `files get`, and exits 1 for a `files put` whose file name is in $PD_FAIL_PUT (a space-separated list)."""
import os, shutil, sys
args = sys.argv[2:]  # sys.argv[1] is the ip
with open(os.environ["PD_LOG"], "a") as f:
    f.write(" ".join(args) + "\n")
if args[:2] == ["files", "get"]:
    src = os.environ.get("PD_MANIFEST", "")
    if not src or not os.path.isfile(src):
        print("error 2 no such file")
        sys.exit(1)
    shutil.copyfile(src, args[args.index("-o") + 1])
    sys.exit(0)
if args[:2] == ["files", "put"]:
    if os.path.basename(args[2]) in os.environ.get("PD_FAIL_PUT", "").split():
        print("error 5 put refused")
        sys.exit(1)
    sys.exit(0)
sys.exit(3)
