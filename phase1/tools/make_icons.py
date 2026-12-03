#!/usr/bin/env python3
"""Generate the 48x48 CIA icons for the Phase 1 builds.

Deliberately abstract (two-tone diagonal glyph + build number block):
no game art, no logos — the ports ship no copyrighted material, icons
included. Requires Pillow. Output: probe/icon.png, skinbench/icon.png
next to each build's Makefile (build-all.sh picks them up via smdhtool).
"""
from PIL import Image, ImageDraw
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

for sub in ("probe", "skinbench"):
    img = Image.new("RGB", (48, 48), (10, 10, 24))
    d = ImageDraw.Draw(img)
    d.line([12, 36, 34, 12], fill=(120, 200, 255), width=4)   # blade
    d.line([12, 36, 16, 32], fill=(200, 200, 200), width=5)   # hilt
    d.rectangle([38, 38, 46, 46], fill=(230, 230, 240))
    out = os.path.join(ROOT, sub, "icon.png")
    img.save(out)
    print("wrote", out)
