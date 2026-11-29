#!/usr/bin/env python3
"""Makes the made-up AO3 fics shown in the project's screenshots (./build.sh screenshots).

    make_showcase_books.py OUT_DIR

Every title, author, fandom, character, tag and summary here is invented: none is a real work,
person or fandom. The fics look like AO3 downloads (a preface page with <dt>Label:</dt><dd>value</dd>),
with a spread of ratings, warnings, fandoms, lengths and complete / in-progress works.
"""
import os
import sys
import zipfile

CONTAINER = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>"""

# title, author, rating, warning, fandom, relationship, tags, words, chapters, summary, series
FICS = [
    ("The Clockmaker's Apprentice", "inkwell_finch", "General Audiences", "No Archive Warnings Apply",
     "Clockwork Saga", "Ines/Tamsin", ["Fluff", "Slow Burn", "Workplace Romance"], 18240, "6/6",
     "Ines fixes clocks. Tamsin keeps breaking them on purpose.", ("Gears Series", 1)),
    ("Under the Clocktower", "mothlight", "Teen And Up Audiences", "No Archive Warnings Apply",
     "Clockwork Saga", "Ines/Tamsin", ["Found Family", "Rooftops", "Pining"], 23456, "5/?",
     "Midnight, a broken bell, and one very stubborn apprentice.", ("Gears Series", 2)),
    ("Salt and Starlight", "tidewrit", "General Audiences", "No Archive Warnings Apply",
     "Moonwater Chronicles", "Rowan & Juniper", ["Friendship", "Sea Voyages", "Hurt/Comfort"], 9870, "3/3",
     "Two lighthouse keepers, one storm, and a lot of tea.", None),
    ("Ninety-Nine Lanterns", "quillfeather", "Mature", "Creator Chose Not To Use Archive Warnings",
     "The Lantern Courts", "Sable/Wren", ["Enemies to Lovers", "Court Intrigue", "Masquerade"], 64012, "14/20",
     "The queen's spymaster has ninety-nine lanterns to light and one rival to outwit.", None),
    ("A Map of Small Rains", "wanderwren", "Not Rated", "No Archive Warnings Apply",
     "Original Work", "Character A/Character B", ["Cottagecore", "Gardening", "Soft"], 3120, "1/1",
     "A cartographer charts every puddle in a very small village.", None),
    ("Starfall Academy, Year Two", "orbitbird", "Teen And Up Audiences", "No Archive Warnings Apply",
     "Starfall Academy", "Nova/Ilse", ["Magic School", "Rivals", "Study Group"], 41500, "11/?",
     "The second year of astral navigation is harder than anyone warned them.", None),
    ("The Long Road Home", "wanderwren", "Explicit", "No Archive Warnings Apply",
     "Clockwork Saga", "Ines/Tamsin", ["Road Trip", "Established Relationship"], 120000, "30/30",
     "After the clocktower, the long way home.", None),
]


def epub(path, opf, pages):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with zipfile.ZipFile(path, "w") as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip")  # stored, first
        z.writestr("META-INF/container.xml", CONTAINER, zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/content.opf", opf, zipfile.ZIP_DEFLATED)
        for name, html in pages:
            z.writestr("OEBPS/" + name, html, zipfile.ZIP_DEFLATED)


def fic(path, work_id, title, author, rating, warning, fandom, rel, tags, words, chapters, summary, series):
    opf = f"""<?xml version="1.0"?>
<package xmlns="http://www.idpf.org/2007/opf" version="2.0"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:title>{title}</dc:title><dc:creator>{author}</dc:creator>
<dc:identifier>https://archiveofourown.org/works/{work_id}</dc:identifier></metadata>
<manifest><item id="preface" href="preface.xhtml" media-type="application/xhtml+xml"/>
<item id="ch1" href="chapter1.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="preface"/><itemref idref="ch1"/></spine></package>"""
    series_row = f"<dt>Series:</dt><dd>Part {series[1]} of <a>{series[0]}</a></dd>" if series else ""
    tag_links = ", ".join(f"<a>{t}</a>" for t in tags)
    preface = f"""<html><body><div class="meta"><dl class="tags">
<dt>Rating:</dt><dd><a>{rating}</a></dd>
<dt>Archive Warning:</dt><dd><a>{warning}</a></dd>
<dt>Fandom:</dt><dd><a>{fandom}</a></dd>
<dt>Relationship:</dt><dd><a>{rel}</a></dd>
<dt>Additional Tags:</dt><dd>{tag_links}</dd>
{series_row}
<dt>Stats:</dt><dd>Published: 2025-03-01 Updated: 2026-10-12 Words: {words:,} Chapters: {chapters}</dd>
</dl><h1>{title}</h1><p>Summary</p><blockquote class="userstuff"><p>{summary}</p></blockquote>
</div></body></html>"""
    chapter = ("<html><body><h2>Chapter 1</h2>" +
               "".join(f"<p>{summary} The rest of this story is made up for a screenshot.</p>" for _ in range(30)) +
               "</body></html>")
    epub(path, opf, [("preface.xhtml", preface), ("chapter1.xhtml", chapter)])


def main():
    out = sys.argv[1]
    for i, f in enumerate(FICS):
        name = f[0].replace("'", "").replace(",", "")
        fic(os.path.join(out, name + ".epub"), 900001 + i, *f)


if __name__ == "__main__":
    main()
