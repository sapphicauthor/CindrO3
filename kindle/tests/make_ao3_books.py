#!/usr/bin/env python3
"""Makes AO3-style test epubs for the indexer tests.

    make_ao3_books.py OUT_DIR

Writes, into OUT_DIR:
  * three "downloaded from AO3" fics (preface page with <dt>Label:</dt><dd>value</dd>), one of them
    in a sub-folder, with different fandoms, ratings, words and chapters;
  * one FanFicFare fic (title page with <b>Label:</b> value<br/>);
  * a plain, non-AO3 book;
  * a broken "epub" that isn't a zip at all;
  * a hidden "._" copy (as macOS leaves behind), which must be skipped.
All text is made up.
"""
import os
import sys
import zipfile

CONTAINER = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>"""


def epub(path, opf, pages, extra=()):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with zipfile.ZipFile(path, "w") as z:
        z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip")  # stored, first
        z.writestr("META-INF/container.xml", CONTAINER, zipfile.ZIP_DEFLATED)
        z.writestr("OEBPS/content.opf", opf, zipfile.ZIP_DEFLATED)
        for name, html in pages:
            z.writestr("OEBPS/" + name, html, zipfile.ZIP_DEFLATED)
        for name, data in extra:  # other files, at their own paths
            z.writestr(name, data, zipfile.ZIP_STORED)


def extras(out):
    """Books that aren't AO3 fics and that a strict quick read trips on: two open fine, one is
    really locked. (make_ao3_books.py OUT_DIR EXTRAS_DIR)"""

    def opf(title):
        return f"""<?xml version="1.0"?><package version="2.0" xmlns="http://www.idpf.org/2007/opf">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>{title}</dc:title><dc:creator>Ann Author</dc:creator>
</metadata><manifest><item id="c" href="c.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="c"/></spine></package>"""

    text = "<html><body><h1>Chapter One</h1><p>" + "word " * 120 + "</p></body></html>"  # 122 words

    def encryption(algorithm, target):
        return f"""<?xml version="1.0"?><encryption xmlns="urn:oasis:names:tc:opendocument:xmlns:container"
xmlns:enc="http://www.w3.org/2001/04/xmlenc#"><enc:EncryptedData><enc:EncryptionMethod Algorithm="{algorithm}"/>
<enc:CipherData><enc:CipherReference URI="{target}"/></enc:CipherData></enc:EncryptedData></encryption>"""

    # Only its embedded font is obfuscated (as publishers' and Calibre's epubs do): readable.
    epub(f"{out}/Fonts Only.epub", opf("Fonts Only"), [("c.xhtml", text)],
         [("META-INF/encryption.xml", encryption("http://www.idpf.org/2008/embedding", "OEBPS/font.otf")),
          ("OEBPS/font.otf", "made-up font bytes")])
    # The text itself is encrypted (DRM): can't be read.
    epub(f"{out}/Locked.epub", opf("Locked"), [("c.xhtml", text)],
         [("META-INF/encryption.xml", encryption("http://www.w3.org/2001/04/xmlenc#aes128-cbc", "OEBPS/c.xhtml"))])
    # Thousands of files with long names: a zip directory too big for the quick read's memory, fine
    # for the book engine (and still under the plain zip format's 65535 files).
    epub(f"{out}/Many Files.epub", opf("Many Files"), [("c.xhtml", text)],
         [(f"OEBPS/extra/{'x' * 200}{i:05d}.txt", "") for i in range(12000)])


def native(path, work_id, title, author, rating, fandom, rel, words, chapters, series=None):
    opf = f"""<?xml version="1.0"?>
<package xmlns="http://www.idpf.org/2007/opf" version="2.0"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
<dc:title>{title}</dc:title><dc:creator>{author}</dc:creator>
<dc:identifier>https://archiveofourown.org/works/{work_id}</dc:identifier></metadata>
<manifest><item id="preface" href="preface.xhtml" media-type="application/xhtml+xml"/>
<item id="ch1" href="chapter1.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="preface"/><itemref idref="ch1"/></spine></package>"""
    series_row = f"<dt>Series:</dt><dd>Part {series[1]} of <a>{series[0]}</a></dd>" if series else ""
    preface = f"""<html><body><div class="meta"><dl class="tags">
<dt>Rating:</dt><dd><a>{rating}</a></dd>
<dt>Archive Warning:</dt><dd><a>No Archive Warnings Apply</a></dd>
<dt>Fandom:</dt><dd><a>{fandom}</a></dd>
<dt>Relationship:</dt><dd><a>{rel}</a></dd>
<dt>Additional Tags:</dt><dd><a>Fluff</a>, <a>Found Family</a></dd>
{series_row}
<dt>Stats:</dt><dd>Published: 2024-02-01 Updated: 2024-05-06 Words: {words:,} Chapters: {chapters}</dd>
</dl><h1>{title}</h1><p>Summary</p><blockquote class="userstuff"><p>A made-up summary.</p></blockquote>
</div></body></html>"""
    epub(path, opf, [("preface.xhtml", preface), ("chapter1.xhtml", "<html><body><p>Once upon a time.</p></body></html>")])


def main():
    out = sys.argv[1]
    if len(sys.argv) > 2:
        extras(sys.argv[2])
    native(f"{out}/Lantern Tide.epub", 1001, "Lantern Tide", "quillfeather", "General Audiences",
           "Original Work", "Character A/Character B", 4200, "1/1")
    native(f"{out}/Under the Clocktower.epub", 1002, "Under the Clocktower", "mothlight", "Teen And Up Audiences",
           "Clockwork Saga", "Ines/Tamsin", 23456, "5/?", series=("Gears Series", 2))
    native(f"{out}/Longfic/The Long Road Home.epub", 1003, "The Long Road Home", "wanderwren", "Explicit",
           "Clockwork Saga", "Ines/Tamsin", 120000, "30/30")
    fff_opf = """<?xml version="1.0"?>
<package version="2.0"><metadata><dc:title>Paper Cranes</dc:title><dc:creator>origamist</dc:creator>
<dc:source>https://archiveofourown.org/works/1004</dc:source></metadata>
<manifest><item id="title_page" href="title_page.xhtml"/></manifest>
<spine><itemref idref="title_page"/></spine></package>"""
    fff_title = """<html><body><div>
<b>Category:</b> Folded Worlds<br/><b>Genre:</b> Angst, Hope<br/><b>Relationships:</b> Kai/Mara<br/>
<b>Status:</b> Completed<br/><b>Published:</b> 2021-03-03<br/><b>Rating:</b> Mature<br/>
<b>Chapters:</b> 3<br/><b>Words:</b> 9,876<br/><b>Summary:</b> <p>A made-up summary.</p></div></body></html>"""
    epub(f"{out}/Paper Cranes.epub", fff_opf, [("title_page.xhtml", fff_title)])
    plain_opf = """<?xml version="1.0"?><package version="2.0"><metadata><dc:title>Plain Book</dc:title></metadata>
<manifest><item id="c" href="c.xhtml"/></manifest><spine><itemref idref="c"/></spine></package>"""
    epub(f"{out}/Plain Book.epub", plain_opf, [("c.xhtml", "<html><body><p>Chapter one.</p></body></html>")])
    with open(f"{out}/Broken.epub", "wb") as f:
        f.write(b"this is not a zip file")
    with open(f"{out}/._Lantern Tide.epub", "wb") as f:
        f.write(b"\0\5\26\7 macOS resource fork")


if __name__ == "__main__":
    main()
