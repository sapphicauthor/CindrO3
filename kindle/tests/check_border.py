#!/usr/bin/env python3
"""Checks the wake slider keeps a white border over a dark sleep picture.

    check_border.py PLAIN.pgm DARK.pgm RADIUS

PLAIN is the wake screen over a blank (white) sleep background, DARK the same screen over a solid
black one. Every black pixel of PLAIN is the slider's ink; every pixel within RADIUS of that ink
(that isn't ink itself) must be white in DARK. Prints how many ink pixels were checked and exits 1
if any border pixel is dark.
"""
import sys

def read_pgm(path):
    data = open(path, "rb").read()
    fields, pos = [], 0
    while len(fields) < 4:
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos) + 1
            continue
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[pos:end]); pos = end
    w, h = int(fields[1]), int(fields[2])
    return w, h, data[pos + 1:pos + 1 + w * h]

w, h, plain = read_pgm(sys.argv[1])
w2, h2, dark = read_pgm(sys.argv[2])
r = int(sys.argv[3])
assert (w, h) == (w2, h2)
brush = [(dx, dy) for dy in range(-r, r + 1) for dx in range(-r, r + 1) if dx * dx + dy * dy <= r * r]
ink = 0
bad = 0
for y in range(h):
    row = y * w
    for x in range(w):
        if plain[row + x] >= 128:
            continue
        ink += 1
        # only edge pixels can have non-ink neighbours
        if 0 < x < w - 1 and 0 < y < h - 1 and plain[row + x - 1] < 128 and plain[row + x + 1] < 128 and \
           plain[row - w + x] < 128 and plain[row + w + x] < 128:
            continue
        for dx, dy in brush:
            nx, ny = x + dx, y + dy
            if 0 <= nx < w and 0 <= ny < h and plain[ny * w + nx] >= 128 and dark[ny * w + nx] < 128:
                bad += 1
print(f"{ink} ink pixels, {bad} dark pixels inside the {r}px border")
sys.exit(1 if bad or ink == 0 else 0)
