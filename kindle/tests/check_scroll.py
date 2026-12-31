#!/usr/bin/env python3
"""Checks the AO3 Library's scrolling on simulator frames (see build.sh, "the library scrolls").

    check_scroll.py DPI FRAME.pgm...

The frames: the top of the list; a swipe down (it loops to the end); a swipe up (the top again); then
one swipe up after another. Checks that those reach the end and then the top again, and that every
frame is full: no gap of more than about a line of text between the last fic and the Menu line.
"""
import sys


def load(path):
    head, _comment, size, _depth, pixels = open(path, "rb").read().split(b"\n", 4)
    assert head == b"P5"
    w, h = map(int, size.split())
    return w, h, pixels


def gap(frame):
    w, h, px = frame
    rows = [px[y * w:(y + 1) * w] for y in range(h)]
    lines = [y for y in range(h) if rows[y].count(0) > w * 0.8]  # lines across the screen: the Menu's is the lowest
    menu = lines[-1]
    while rows[menu - 1].count(0) > w * 0.8 and rows[menu - 1] == rows[menu]:
        menu -= 1
    last = max(y for y in range(menu) if 0 in rows[y])
    return menu - last


dpi, frames = int(sys.argv[1]), [load(p) for p in sys.argv[2:]]
pics = [f[2] for f in frames]
top, end = pics[0], pics[1]
problems = []
if top == end:
    problems.append("a swipe down from the top didn't go to the end")
if pics[2] != top:
    problems.append("a swipe up from the end didn't go back to the top")
way = pics[3:]
if end not in way:
    problems.append("swiping up never reached the end")
elif way.index(end) + 1 >= len(way) or way[way.index(end) + 1] != top:
    problems.append("a swipe up at the end didn't go back to the top")
elif len(set(way[:way.index(end) + 1])) != way.index(end) + 1:
    problems.append("a swipe up didn't move the list")
widest = max(gap(f) for f in frames)
if widest > dpi * 0.2:
    problems.append("a gap of %d px above the Menu line" % widest)
if problems:
    sys.exit("; ".join(problems))
print("%d x %d: %d swipes from top to end, widest gap %d px" % (frames[0][0], frames[0][1], way.index(end) + 1, widest))
