#!/usr/bin/env python3
"""Konverterar simulatorns .rgb-filer (800x480, RGB888) till PNG. Kräver Pillow."""
import glob
import os
import sys

from PIL import Image

folder = sys.argv[1] if len(sys.argv) > 1 else "."
for path in sorted(glob.glob(os.path.join(folder, "*.rgb"))):
    with open(path, "rb") as f:
        Image.frombytes("RGB", (800, 480), f.read()).save(path[:-4] + ".png")
    os.remove(path)
    print("skrev", path[:-4] + ".png")
