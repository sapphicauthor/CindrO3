#!/usr/bin/env python3
"""Makes the app's built-in User Manual (an EPUB) from HOWTO.md's "Use CindrO3" section.

    make_manual.py HOWTO.md OUT.epub

Run by kindle/build.sh when it packages the app, so the manual is always the HOWTO as it stands:
keep HOWTO.md up to date and the manual follows. Each top-level item of the section ("- **The
pane:** ...") becomes a chapter (so the reader's Contents lists them); nested items become lists;
**bold**, *italics* and `code` are kept.
"""
import html
import re
import sys
import zipfile

SECTION = "## Use CindrO3"


def inline(text):
    text = html.escape(text, quote=False)
    text = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", text)
    text = re.sub(r"(?<![*\w])\*(?!\s)(.+?)(?<!\s)\*(?![*\w])", r"<i>\1</i>", text)
    text = re.sub(r"`(.+?)`", r"<code>\1</code>", text)
    return text


def items(lines):
    """Bullet items as (depth, text), with continuation lines joined on."""
    out = []
    for line in lines:
        m = re.match(r"^(\s*)- (.*)$", line)
        if m:
            out.append([len(m.group(1)) // 2, m.group(2).strip()])
        elif line.strip() and out:
            out[-1][1] += " " + line.strip()
    return out


def chapter_html(title, body_items):
    """One chapter: its first item's text as paragraphs, then its sub-items as nested lists."""
    parts = []
    depth = 0
    for d, text in body_items:
        if d == 0:
            parts.append("<p>%s</p>" % inline(text))
            continue
        while depth < d:
            parts.append("<ul>")
            depth += 1
        while depth > d:
            parts.append("</ul>")
            depth -= 1
        parts.append("<li>%s</li>" % inline(text))
    while depth > 0:
        parts.append("</ul>")
        depth -= 1
    return ('<?xml version="1.0" encoding="utf-8"?>\n<html xmlns="http://www.w3.org/1999/xhtml"><head><title>%s</title>'
            "</head><body><h1>%s</h1>%s</body></html>" % (html.escape(title), html.escape(title), "".join(parts)))


def main():
    howto, out = sys.argv[1], sys.argv[2]
    text = open(howto, encoding="utf-8").read()
    start = text.index(SECTION) + len(SECTION)
    end = text.find("\n## ", start)
    lines = text[start:end if end >= 0 else len(text)].splitlines()

    # Chapters: each top-level item; its label (the bold start, "The pane") is the chapter title.
    chapters = []
    for depth, body in items(lines):
        if depth == 0:
            m = re.match(r"^\*\*(.+?):?\*\*:?\s*(.*)$", body)
            title = (m.group(1) if m else body.split(".")[0]).rstrip(":")
            rest = m.group(2) if m else body
            rest = rest[:1].upper() + rest[1:]  # "tap the top bar..." begins a sentence here
            chapters.append([title, [[0, rest]] if rest else []])
        elif chapters:
            chapters[-1][1].append([depth, body])

    intro = ('<?xml version="1.0" encoding="utf-8"?>\n<html xmlns="http://www.w3.org/1999/xhtml"><head><title>CindrO3 '
             "User Manual</title></head><body><h1>CindrO3 User Manual</h1><p>How to use CindrO3 on your Kindle. Tap a "
             "topic below to go to it, or open the reader menu's <b>Contents</b>.</p><ul>%s</ul><p><i>CindrO3 is an independent fork of "
             "AvesO3 (by SiliconAves) and sapphicauthor's port of it, and follows their designs."
             "</i></p></body></html>"
             % "".join('<li><a href="c%02d.xhtml">%s</a></li>' % (i, html.escape(c[0])) for i, c in enumerate(chapters)))
    files = [("intro.xhtml", "Contents", intro)]
    for i, (title, body) in enumerate(chapters):
        files.append(("c%02d.xhtml" % i, title, chapter_html(title, body)))

    manifest = "".join('<item id="f%d" href="%s" media-type="application/xhtml+xml"/>' % (i, f[0])
                       for i, f in enumerate(files))
    spine = "".join('<itemref idref="f%d"/>' % i for i in range(len(files)))
    nav_points = "".join('<navPoint id="n%d" playOrder="%d"><navLabel><text>%s</text></navLabel><content src="%s"/>'
                         "</navPoint>" % (i, i + 1, html.escape(f[1]), f[0]) for i, f in enumerate(files))
    opf = ('<?xml version="1.0" encoding="utf-8"?><package version="2.0" xmlns="http://www.idpf.org/2007/opf" '
           'unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>CindrO3 User Manual'
           '</dc:title><dc:creator>CindrO3</dc:creator><dc:language>en</dc:language><dc:identifier id="id">cindro3-manual'
           '</dc:identifier></metadata><manifest><item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/>'
           '%s</manifest><spine toc="ncx">%s</spine></package>' % (manifest, spine))
    ncx = ('<?xml version="1.0" encoding="utf-8"?><ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1">'
           '<head><meta name="dtb:uid" content="cindro3-manual"/></head><docTitle><text>CindrO3 User Manual</text>'
           "</docTitle><navMap>%s</navMap></ncx>" % nav_points)
    container = ('<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
                 '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
                 "</rootfiles></container>")
    with zipfile.ZipFile(out, "w") as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip")
        z.writestr("META-INF/container.xml", container, zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/content.opf", opf, zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/toc.ncx", ncx, zipfile.ZIP_DEFLATED)
        for name, _, body in files:
            z.writestr("OEBPS/" + name, body, zipfile.ZIP_DEFLATED)
    print("manual: %d topics -> %s" % (len(chapters), out))


if __name__ == "__main__":
    main()
