#!/usr/bin/env python3
"""Thin wrapper of the kit dump tool (libs/ctr-devkit/tools/ctrdk_dump.py): the hang and fault dump decoder.

Usage: hangdump.py <dir> [--elf E]          the report of a dump folder (the same as `report`)
       hangdump.py report <dir> [--elf E]
       hangdump.py grab <ip> <part> [<part> ...] [--out DIR] [--max N] [--sd]
"""
import os
import runpy
import sys

KIT_TOOL = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "libs", "ctr-devkit", "tools", "ctrdk_dump.py")


def main(argv):
    if not os.path.exists(KIT_TOOL):
        print("hangdump: kit tool missing at %s (git submodule update --init libs/ctr-devkit)" % KIT_TOOL)
        return 2
    sys.argv = [KIT_TOOL] + list(argv)
    tools = os.path.dirname(os.path.abspath(KIT_TOOL))
    if tools not in sys.path:
        sys.path.insert(0, tools)
    import ctrdk_dump
    return ctrdk_dump.main(list(argv))


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
