#!/usr/bin/env python3
"""Verify build_skins.py file order matches enum Skins in control.h.

The skin image order in the build scripts must match the enum order in
the controller code, or skins break silently on full-UI platforms.
"""
import re
import sys
import pathlib

REPO = pathlib.Path(__file__).resolve().parent.parent
CONTROL_H = REPO / "source" / "main" / "control.h"
BUILD_SCRIPTS = [
    REPO / "source" / "skin_images" / "16bit" / "build_skins.py",
    REPO / "source" / "skin_images" / "16bitswapped" / "build_skins.py",
]


def parse_enum_order(path):
    text = path.read_text()
    match = re.search(r"enum Skins\s*\{(.*?)\}", text, re.S)
    if not match:
        raise RuntimeError("enum Skins not found in %s" % path)
    return re.findall(r"\b([A-Z][A-Z0-9_]+)\s*,", match.group(1))


def parse_build_script_order(path):
    text = path.read_text()
    match = re.search(r"files\s*=\s*\[(.*?)\]", text, re.S)
    if not match:
        raise RuntimeError("files list not found in %s" % path)
    entries = re.findall(r'"[^"]+"\s*,?\s*#\s*([A-Z][A-Z0-9_]+)', match.group(1))
    return entries


def main():
    enum_order = parse_enum_order(CONTROL_H)
    failures = []
    for script in BUILD_SCRIPTS:
        script_order = parse_build_script_order(script)
        if script_order != enum_order:
            failures.append((script, script_order, enum_order))

    for script, script_order, enum_order in failures:
        print("MISMATCH: %s" % script)
        for i in range(max(len(script_order), len(enum_order))):
            s = script_order[i] if i < len(script_order) else "<missing>"
            e = enum_order[i] if i < len(enum_order) else "<missing>"
            marker = "  " if s == e else "!!"
            print("  %s pos %d: script=%s  enum=%s" % (marker, i, s, e))

    if failures:
        sys.exit(1)
    print("OK: %d build script(s) match enum Skins (%d entries)"
          % (len(BUILD_SCRIPTS), len(enum_order)))


if __name__ == "__main__":
    main()