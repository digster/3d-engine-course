#!/usr/bin/env python3
"""scratch/pin.py N — copy every file build_N.py lists into its pin (README §15).

Run it when a lesson's listings are final, and again if one of them changes before the
lesson is committed. After that the pin is the page's, and nobody runs this for it again.
"""
import importlib.util
import os
import shutil
import sys

name = sys.argv[1]
spec = importlib.util.spec_from_file_location("b", f"scratch/build_{name}.py")
b = importlib.util.module_from_spec(spec)
spec.loader.exec_module(b)
changed = 0
for path in b.LISTING_META:
    pin = b.LISTING_SOURCE[path]
    old = open(pin, "rb").read() if os.path.exists(pin) else None
    if old != open(path, "rb").read():
        shutil.copyfile(path, pin)
        changed += 1
print(f"{name}: {len(b.LISTING_META)} pins, {changed} written")
