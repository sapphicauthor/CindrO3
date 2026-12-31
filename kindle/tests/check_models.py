#!/usr/bin/env python3
"""Checks that every screen fits every Kindle CindrO3 is for, in the simulator (see build.sh).

    check_models.py [NAME OR SIZE]        e.g. "Scribe" or "600x800"; everything without it

Only the Paperwhite 2024 is here to look at, so this walks through the whole app (models_script.txt: it
presses buttons by their words) at the size of each Kindle's screen, with the smallest, default and
largest interface text, and reads what the simulator says about each screen it draws
(src/layout_check.h): text that's cut off, off the screen or over other text, and buttons that are too
small, across each other or off the screen. The reader's menu is walked again in landscape, and, where
AvesO3's fonts are (AVESO3_FONTS), everything with the widest font there is to choose, Open Dyslexic.

A book's own words (its title, its author, a bookmark's first line) may end in "..."; CindrO3's never.
It also measures Home: the menu must sit in the middle of the space under the covers, every cover in the
carousel must show whole at the same height, whatever its shape, and a small cover must fill the screen
as its background. Run it from kindle/, after build.sh has made out/cindro3-host.
"""
import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

# The screens (docs/DEVICES.md): what FBInk calls a Kindle that has it, and its size.
MODELS = [("Basic 3", "600x800@167"), ("PaperWhite 4", "1072x1448@300"), ("PaperWhite 5", "1236x1648@300"),
          ("Oasis 3", "1264x1680@300"), ("PaperWhite 6", "1272x1696@300"), ("Scribe", "1860x2480@300"),
          ("Scribe 3", "1980x2640@300")]
HIDDEN_ROWS = {(1272, 1696): 16}  # the Paperwhite 2024's lowest rows are under its frame (src/hardware.h)
WIDE = "Open Dyslexic"
BOOK_WORDS = ["A Map of Small Rains", "Ninety-Nine Lanterns", "Salt and Starlight", "Starfall Academy, Year Two",
              "The Clockmaker's Apprentice", "The Long Road Home", "Under the Clocktower", "Lantern Tide", "Paper Cranes",
              "Plain Book", "Paper Moths", "Harbour Lights", "The Quiet Orchard", "The Omnibus of a Thousand Chapters",
              "Broken", "Links", "Pictures", "wanderwren", "inkwell_finch", "orbitbird", "mothlight", "Gen Erator"]


SHAPES = [("A_Tall_Tale", 450, 900), ("Book_Shaped", 600, 900), ("Common_Ground", 800, 800), ("Drive_In", 1000, 750),
          ("Every_Horizon", 1500, 500)]  # as in make_cover_books.py: gray, with a black edge 8% of the shorter side


def make_books():
    shutil.rmtree("out/cm-books", ignore_errors=True)
    shutil.rmtree("out/cm-cover", ignore_errors=True)
    os.makedirs("out/cm-books/Longfic")
    os.makedirs("out/cm-books/Read")
    os.makedirs("out/cm-cover")
    for script, where in (("make_showcase_books", "out/cm-books"), ("make_ao3_books", "out/cm-books"),
                          ("make_cover_books", "out/cm-books"), ("make_link_book", "out/cm-books/Links.epub"),
                          ("make_picture_book", "out/cm-books/Pictures.epub")):
        subprocess.run([sys.executable, "-I", "tests/%s.py" % script, where], check=True, stdout=subprocess.DEVNULL)
    shutil.copy("out/books/omnibus.epub", "out/cm-books")
    shutil.rmtree("out/cm-shapes", ignore_errors=True)
    os.makedirs("out/cm-shapes")
    subprocess.run([sys.executable, "-I", "tests/make_cover_books.py", "out/cm-shapes", "shapes"], check=True)
    subprocess.run([sys.executable, "-I", "../tools/make_manual.py", "../HOWTO.md", "out/cm-manual.epub"], check=True,
                   stdout=subprocess.DEVNULL)
    os.rename("out/cm-books/The Long Road Home.epub", "out/cm-books/Longfic/The Long Road Home.epub")
    shutil.copy("out/cm-books/Paper_Moths.epub", "out/cm-cover")
    # Home shows the newest books: a minute apart, so it's the same five every time.
    paths = sorted(os.path.join(d, f) for d, _, files in os.walk("out/cm-books") for f in files)
    for i, path in enumerate(paths):
        os.utime(path, (1700000000 + 60 * i,) * 2)


def simulate(run, model, script, settings, books="out/cm-books", fonts="src/fonts", frames=False):
    name, screen = model
    with open(run + "-settings.cfg", "w") as f:
        f.write(settings)
    env = dict(os.environ, CINDRO3_CHECK_LAYOUT="1", CINDRO3_FONTS=fonts, CINDRO3_BOOKS=books, CINDRO3_INDEX_ROOT=books,
               CINDRO3_MANUAL="out/cm-manual.epub", CINDRO3_PICTURES="out/pics", CINDRO3_HYPHENATION="out/hyph-en-us.fibh",
               CINDRO3_SCREEN=screen, CINDRO3_DEVICE=name)
    if not frames:
        env["CINDRO3_NO_FRAMES"] = "1"
    with open(run + ".txt", "w") as out, open(run + ".log", "w") as log:
        code = subprocess.run(["out/cindro3-host", "--host", run, script], stdout=out, stderr=log, env=env).returncode
    with open(run + ".txt") as out:
        said = [line[len("  layout: "):] for line in out.read().split("\n") if line.startswith("  layout: ")]
    if code:
        with open(run + ".log") as log:
            said.append("stopped (%d): %s" % (code, log.read().strip().split("\n")[-1]))
    return said


def allowed(problem):
    m = re.match(r'([^:]+): (cut|sticks out of its button): "(.*)" at ', problem)
    if not m:
        return False
    screen, what, text = m.groups()
    text = text.replace("…", "")
    if what == "cut" and "“" in text:  # a bookmark's first line
        return True
    if screen == "PIN" and text == "Back":  # wider than its key at the largest text, in the empty gaps beside it
        return True
    author = text.split("  •  ")[0]
    return any(text in words or author == words for words in BOOK_WORDS)


def load(path):
    with open(path, "rb") as f:
        _p5, _comment, size, _depth, pixels = f.read().split(b"\n", 4)
    w, h = map(int, size.split())
    return w, h, pixels


def menu_gaps(path):
    """Home's space above the menu (from the covers) and under it (to the last row you can see)."""
    w, h, px = load(path)
    ink = [any(v < 128 for v in px[y * w:(y + 1) * w]) for y in range(h)]
    y = h * 45 // 100
    while ink[y]:
        y += 1
    covers = y
    while not ink[y]:
        y += 1
    last = max(i for i in range(h) if ink[i])
    return y - covers, h - HIDDEN_ROWS.get((w, h), 0) - 1 - last


def walk(job):
    kind, model, text = job
    w, h, dpi = map(int, re.split("[x@]", model[1]))
    run = "out/cm-%s-%d-%d" % (kind, w, text)
    script = "tests/models_landscape_script.txt" if kind == "turned" else "tests/models_script.txt"
    with open(script) as f:  # {0.7in}: a place inside a book's page, whose text is sized in inches
        lines = re.sub(r"\{([\d.]+)in\}", lambda m: str(round(float(m[1]) * dpi)), f.read())
    with open(run + ".script", "w") as f:
        f.write(lines)
    settings = "ui_text_size=%d\n" % text
    if kind == "turned":
        settings += "screen=settings\nreader_orientation=1\n"
    if kind == "wide":
        settings += "ui_font=%s\n" % WIDE
    said = simulate(run, model, run + ".script", settings, fonts="out/cm-fonts" if kind == "wide" else "src/fonts")
    problems = sorted({re.sub(r"(\" at) .*", r"\1", p): p for p in said if not allowed(p)}.values())
    if kind == "text":
        said = simulate(run, model, "/dev/null", "ui_text_size=%d\nscreen=home\nhome_background=3\n" % text, frames=True)
        above, below = menu_gaps(run + "-001.pgm")
        if abs(above - below) > h // 150:
            problems.append("Home: the menu isn't in the middle: %d px above it, %d below" % (above, below))
    return "%s, %s, text size %d%s" % (model[0], model[1], text, {"text": "", "turned": ", landscape", "wide": ", " + WIDE}[kind]), problems


def cover_shapes(model):
    """The carousel's middle card has its cover's own shape, all of it, and is as tall as ever."""
    w, h, dpi = map(int, re.split("[x@]", model[1]))
    run = "out/cm-shapes-%d" % w
    with open(run + ".script", "w") as f:
        f.write("swipe left 50% 33%\n" * (len(SHAPES) - 1) + "up\n")
    recent = "".join("recent_%d=out/cm-shapes/%s.epub\n" % (i, s[0]) for i, s in enumerate(SHAPES))
    problems = simulate(run, model, run + ".script", "screen=home\nhome_background=3\n" + recent, books="out/cm-shapes", frames=True)
    for i, (book, cw, ch) in enumerate(SHAPES):
        _w, _h, px = load("%s-%03d.pgm" % (run, i + 1))

        def black(y, x, step):  # how far the black goes from here
            n = 0
            while 0 <= x + n * step < w and px[y * w + x + n * step] == 0:
                n += 1
            return n

        middle, inside = w // 2, h * 33 // 100
        def edge(y, step):  # the card's last row: a gap comes after it (more than the pale rim a JPEG has)
            while any(min(px[(y + k * step) * w + middle - 8:(y + k * step) * w + middle + 8]) < 128 for k in range(1, h // 120)):
                y += step
            return y
        top, bottom = edge(inside, -1), edge(inside, 1)
        tall = bottom - top + 1
        widths = [black(y, middle, -1) + black(y, middle, 1) - 1 for y in (top + h // 200, bottom - h // 200)]
        left = middle - black(top + h // 200, middle, -1) + 1
        right = left + widths[0] - 1
        sides = [black((top + bottom) // 2, left, 1), black((top + bottom) // 2, right, -1)]
        name = "Home: the %d x %d cover: " % (cw, ch)
        if cw <= ch * 4 // 3 and abs(tall - h * 40 // 100) > 3:
            problems.append(name + "%d px tall, not %d" % (tall, h * 40 // 100))
        # (The card has a frame as thick on every side, so it isn't quite the cover's shape.)
        if any(abs(x - tall * cw / ch) > 4 + 9 * dpi / 300 * abs(cw / ch - 1) for x in widths):
            problems.append(name + "%d x %d px on the screen: not its shape" % (widths[0], tall))
        elif min(sides) < 0.06 * min(cw, ch) * tall / ch:
            problems.append(name + "its left or right edge is missing")
    return "%s, %s" % model, problems


def small_cover():
    """A cover smaller than the screen still fills it as Home's background."""
    model = MODELS[-1]
    simulate("out/cm-cover-run", model, "/dev/null", "screen=home\n", books="out/cm-cover", frames=True)
    w, h, px = load("out/cm-cover-run-001.pgm")
    for y0 in (0, h * 7 // 8):
        for x0 in (0, w * 7 // 8):
            if not any(min(px[y * w + x0:y * w + x0 + w // 8]) < 64 for y in range(y0, y0 + h // 8)):
                return ["Home: a small cover doesn't fill the screen's corner at %d,%d" % (x0, y0)]
    return []


def main():
    only = sys.argv[1] if len(sys.argv) > 1 else ""
    for f in os.listdir("out"):
        if f.startswith("cm-"):
            path = os.path.join("out", f)
            shutil.rmtree(path) if os.path.isdir(path) else os.remove(path)
    make_books()
    jobs = [("text", m, t) for m in MODELS for t in (0, 3, 4)] + [("turned", m, t) for m in MODELS for t in (3, 4)]
    wide = os.path.join(os.environ.get("AVESO3_FONTS", ""), "OpenDyslexic")
    if os.path.isdir(wide):
        shutil.copytree("src/fonts", "out/cm-fonts")
        for f in os.listdir(wide):
            if f.endswith((".otf", ".ttf")):
                shutil.copy(os.path.join(wide, f), "out/cm-fonts")
        jobs += [("wide", m, 4) for m in MODELS]
    jobs = [j for j in jobs if only in j[1][0] + " " + j[1][1]]
    bad = 0
    with ThreadPoolExecutor(min(6, os.cpu_count() or 1)) as pool:
        models = [m for m in MODELS if only in m[0] + " " + m[1]]
        for name, problems in list(pool.map(walk, jobs)) + list(pool.map(cover_shapes, models)) + [("Home's background", small_cover())]:
            for p in problems:
                print("%s: %s" % (name, p))
            bad += len(problems)
    if bad:
        sys.exit(1)
    print("every screen fits %d Kindles' screens (%d walks through the app%s)" %
          (len({j[1][1] for j in jobs}), len(jobs), ", also in " + WIDE if os.path.isdir(wide) else ""))


main()
