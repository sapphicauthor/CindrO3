#!/usr/bin/env python3
"""Makes a small made-up EPUB with a footnote, for the reader's link test.

    make_footnote_book.py OUT.epub

Chapter 1 has a note mark (a link to notes.xhtml#n1); chapter 2 holds the note, after enough
text that it sits on a later page.
"""
import sys
import zipfile

out = sys.argv[1]
container = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>"""
opf = """<?xml version="1.0"?><package version="2.0" xmlns="http://www.idpf.org/2007/opf">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Footnotes</dc:title><dc:creator>Ann Author</dc:creator></metadata>
<manifest><item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/>
<item id="notes" href="notes.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="c1"/><itemref idref="notes"/></spine></package>"""
c1 = """<html><body><h1>Chapter One</h1>
<p>The heroine looked at the old map.<a href="notes.xhtml#n1">[1]</a> Then she walked on.</p></body></html>"""
filler = "".join("<p>Some made-up words for page after page of the notes chapter, number %d.</p>" % i for i in range(120))
notes = "<html><body><h1>Notes</h1>" + filler + '<p id="n1">[1] The map was older than the house.</p></body></html>'
with zipfile.ZipFile(out, "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip")
    z.writestr("META-INF/container.xml", container, zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/content.opf", opf, zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/c1.xhtml", c1, zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/notes.xhtml", notes, zipfile.ZIP_DEFLATED)
