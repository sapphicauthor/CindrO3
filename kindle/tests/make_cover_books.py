#!/usr/bin/env python3
"""Makes small test books with picture covers, for the carousel (never real books).

    make_cover_books.py OUT_DIR [shapes]

Each cover is a different pattern (written as a PGM, then turned into a JPEG by macOS's sips),
and each book has three short chapters. With "shapes", the covers have five different shapes instead (SHAPES),
gray with a black edge all round, so a test can see that none of it is missing.
"""
import os
import subprocess
import sys
import zipfile

TITLES = [
    ("The Lantern Market", "R. Ellery"),
    ("Salt and Starlight", "M. Okafor"),
    ("A Map of Small Rains", "J. Tanaka"),
    ("The Quiet Orchard", "L. Moreau"),
    ("Paper Moths", "S. Lindqvist"),
    ("Harbour Lights", "A. Novak"),
]
W, H = 600, 900
SHAPES = [("A Tall Tale", 450, 900), ("Book Shaped", 600, 900), ("Common Ground", 800, 800), ("Drive In", 1000, 750),
          ("Every Horizon", 1500, 500)]
EDGE = 0.08  # of the cover's shorter side


def framed_pixels(w, h):
    e = int(min(w, h) * EDGE)
    side = b"\0" * w
    return side * e + (b"\0" * e + b"\xb0" * (w - 2 * e) + b"\0" * e) * (h - 2 * e) + side * e


def cover_pixels(n):
    rows = []
    for y in range(H):
        row = bytearray(W)
        for x in range(W):
            if n == 0:
                v = 40 + (y * 180) // H
            elif n == 1:
                v = 230 if ((x // 60) + (y // 60)) % 2 else 70
            elif n == 2:
                v = 200 if (x + y) // 40 % 2 else 90
            elif n == 3:
                cx, cy = W // 2, H // 2
                v = 60 + (((x - cx) ** 2 + (y - cy) ** 2) ** 0.5 % 90) * 2
            elif n == 4:
                v = 220 if (y // 30) % 2 else 50
            else:
                v = 30 + (x * 200) // W
            if 60 <= x < W - 60 and 120 <= y < 300:
                v = 245  # a light band where a title would be
            row[x] = int(v) & 255
        rows.append(bytes(row))
    return b"".join(rows)


def chapter(title, n):
    words = "the lanterns swayed over the water while the rain made small maps on the stones".split()
    paras = "".join(
        "<p>" + " ".join(words[(i * 3 + j) % len(words)] for j in range(70)).capitalize() + ".</p>"
        for i in range(12)
    )
    return (f'<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml"><head>'
            f"<title>{title}</title></head><body><h1>Chapter {n}</h1>{paras}</body></html>")


def make(out_dir, n, title, author, tmp, size=(W, H), pixels=None):
    pgm = os.path.join(tmp, f"cover{n}.pgm")
    jpg = os.path.join(tmp, f"cover{n}.jpg")
    with open(pgm, "wb") as f:
        f.write(b"P5\n%d %d\n255\n" % size + (pixels or cover_pixels(n)))
    subprocess.run(["sips", "-s", "format", "jpeg", pgm, "--out", jpg], check=True, capture_output=True)
    cover = open(jpg, "rb").read()
    path = os.path.join(out_dir, title.replace(" ", "_") + ".epub")
    with zipfile.ZipFile(path, "w") as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip", compress_type=zipfile.ZIP_STORED)
        z.writestr("META-INF/container.xml",
                   '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
                   '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
                   "</rootfiles></container>", compress_type=zipfile.ZIP_DEFLATED)
        items = "".join(f'<item id="c{i}" href="c{i}.xhtml" media-type="application/xhtml+xml"/>' for i in range(1, 4))
        spine = "".join(f'<itemref idref="c{i}"/>' for i in range(1, 4))
        navpoints = "".join(f'<li><a href="c{i}.xhtml">Chapter {i}</a></li>' for i in range(1, 4))
        z.writestr("OEBPS/content.opf",
                   '<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" '
                   'unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
                   f'<dc:identifier id="id">test-{n}</dc:identifier><dc:title>{title}</dc:title>'
                   f"<dc:creator>{author}</dc:creator><dc:language>en</dc:language></metadata><manifest>"
                   '<item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>'
                   '<item id="cover" href="cover.jpg" media-type="image/jpeg" properties="cover-image"/>'
                   f"{items}</manifest><spine>{spine}</spine></package>", compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/nav.xhtml",
                   '<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml" '
                   'xmlns:epub="http://www.idpf.org/2007/ops"><body><nav epub:type="toc"><ol>'
                   f"{navpoints}</ol></nav></body></html>", compress_type=zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/cover.jpg", cover, compress_type=zipfile.ZIP_STORED)
        for i in range(1, 4):
            z.writestr(f"OEBPS/c{i}.xhtml", chapter(title, i), compress_type=zipfile.ZIP_DEFLATED)


def main():
    out_dir = sys.argv[1]
    tmp = os.path.join(out_dir, ".covers-tmp")
    os.makedirs(tmp, exist_ok=True)
    if sys.argv[2:] == ["shapes"]:
        for n, (title, w, h) in enumerate(SHAPES):
            make(out_dir, n, title, "S. Lindqvist", tmp, (w, h), framed_pixels(w, h))
    else:
        for n, (title, author) in enumerate(TITLES):
            make(out_dir, n, title, author, tmp)
    for f in os.listdir(tmp):
        os.remove(os.path.join(tmp, f))
    os.rmdir(tmp)


main()
