#!/usr/bin/env python3
"""Draws every pixel-art icon in kindle/src/icons.h onto one sheet, 8x, to check them by eye.

    python3 -I tools/preview_icons.py kindle/src/icons.h OUT.png

Grey shows what's clear; '+' (grey) is drawn as the checkerboard the app draws. Edit the pictures
in icons.h (16 rows of 16: '#' ink, 'o' paper, '+' grey, '.' clear) and look again.
"""
import re
import struct
import sys
import zlib

text = open(sys.argv[1], encoding="utf-8").read()
icons = [(m.group(1), re.findall(r'"([.#o+]{16})"', m.group(2)))
         for m in re.finditer(r"k(\w+)\[kSize\] = \{(.*?)\};", text, re.S)]
scale, cols = 8, 6
cell = 18 * scale
rows_n = (len(icons) + cols - 1) // cols
w, h = cols * cell, rows_n * cell
img = bytearray([170] * (w * h))
for i, (name, rows) in enumerate(icons):
    ox, oy = (i % cols) * cell + scale, (i // cols) * cell + scale
    for y, row in enumerate(rows):
        for x, c in enumerate(row):
            if c == ".":
                continue
            v = 0 if c == "#" or (c == "+" and (x + y) % 2 == 0) else 255
            for dy in range(scale):
                base = (oy + y * scale + dy) * w + ox + x * scale
                img[base:base + scale] = bytes([v]) * scale
raw = b"".join(b"\0" + bytes(img[y * w:(y + 1) * w]) for y in range(h))
chunk = lambda t, b: struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b))
open(sys.argv[2], "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)) +
                              chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
print("%d icons -> %s" % (len(icons), sys.argv[2]))
