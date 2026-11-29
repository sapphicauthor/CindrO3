#!/usr/bin/env python3
"""The leftmost and rightmost dark pixel in rows Y0..Y1 of a test picture ("LEFT RIGHT"), e.g. to
check how close the text comes to the screen's edges.

    pgm_ink_extent.py PICTURE.pgm Y0 Y1
"""
import sys

path, y0, y1 = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
data = open(path, "rb").read()
parts = data.split(b"\n", 4)
w, h = map(int, parts[2].split())
px = parts[4]
left, right = w, -1
for y in range(max(0, y0), min(h, y1)):
    row = px[y * w:(y + 1) * w]
    for x in range(w):
        if row[x] < 128:
            left = min(left, x)
            break
    for x in range(w - 1, -1, -1):
        if row[x] < 128:
            right = max(right, x)
            break
print(left, right)
