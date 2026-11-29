#!/usr/bin/env python3
"""Makes a small made-up EPUB formatted like AO3's downloads: every paragraph has a blank line
above and below (from the book's stylesheet), for the Paragraph style test.

    make_paragraph_book.py OUT.epub
"""
import sys
import zipfile

out = sys.argv[1]
container = """<?xml version="1.0"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>"""
opf = """<?xml version="1.0"?><package version="2.0" xmlns="http://www.idpf.org/2007/opf">
<metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>Paragraphs</dc:title><dc:creator>Ann Author</dc:creator></metadata>
<manifest><item id="css" href="style.css" media-type="text/css"/>
<item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/></manifest>
<spine><itemref idref="c1"/></spine></package>"""
css = "p { margin-top: 1em; margin-bottom: 1em; text-indent: 0; }\n"
# Every other paragraph is followed by a blank line typed as an empty paragraph, as many AO3 works.
body = "".join("<p>She said something short, number %d, and the other one answered in kind.</p>%s" % (i, "<p>&#160;</p>" if i % 2 else "") for i in range(60))
c1 = ('<html><head><link rel="stylesheet" type="text/css" href="style.css"/></head><body>'
      "<h1>Chapter One</h1>" + body + "</body></html>")
with zipfile.ZipFile(out, "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip")
    z.writestr("META-INF/container.xml", container, zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/content.opf", opf, zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/style.css", css, zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/c1.xhtml", c1, zipfile.ZIP_DEFLATED)
