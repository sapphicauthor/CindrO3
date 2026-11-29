#!/usr/bin/env python3
"""How bright part of a test picture is: 0 = all black, 255 = all white.

    pgm_brightness.py PICTURE.pgm X0 Y0 X1 Y1 [STEP]

STEP (default 2) samples every STEP-th pixel; use 1 for dithered pictures, whose pattern can line
up with a step of 2.

The host app draws each screen as a PGM picture (panel_file.cpp). build.sh uses this to check, for
example, that Night Mode turns the pull-down pane dark too.
"""
import sys


def read_pgm(path):
    with open(path, "rb") as f:
        data = f.read()
    fields, pos = [], 0
    while len(fields) < 4:  # P5, width, height, max value; "#" lines are comments
        while data[pos:pos + 1].isspace():
            pos += 1
        if data[pos:pos + 1] == b"#":
            pos = data.index(b"\n", pos) + 1
            continue
        end = pos
        while not data[end:end + 1].isspace():
            end += 1
        fields.append(data[pos:end])
        pos = end
    width, height = int(fields[1]), int(fields[2])
    return width, height, data[pos + 1:]


def main():
    path = sys.argv[1]
    x0, y0, x1, y1 = (int(v) for v in sys.argv[2:6])
    step = int(sys.argv[6]) if len(sys.argv) > 6 else 2
    width, height, pixels = read_pgm(path)
    total = count = 0
    for y in range(max(0, y0), min(height, y1), step):
        row = pixels[y * width:(y + 1) * width]
        for x in range(max(0, x0), min(width, x1), step):
            total += row[x]
            count += 1
    print(round(total / count) if count else -1)


main()
