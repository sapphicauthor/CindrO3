#!/usr/bin/env python3
"""Makes a one-chapter EPUB whose first paragraph links to a web page (an AO3 work), for the
reader's Web Link screen (a QR code of the address).

    make_link_book.py OUT.epub
"""
import sys
import zipfile

out = sys.argv[1]
chapter = ('<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml"><head>'
           '<title>Links</title></head><body><h1>Links</h1>'
           '<p><a href="https://archiveofourown.org/works/12345678">Leave kudos on AO3</a></p>'
           '<p>The rain made small maps on the stones, and the lanterns swayed over the water.</p>'
           '</body></html>')
with zipfile.ZipFile(out, "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip", compress_type=zipfile.ZIP_STORED)
    z.writestr("META-INF/container.xml",
               '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
               '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
               "</rootfiles></container>", compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/content.opf",
               '<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" '
               'unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
               '<dc:identifier id="id">link-test</dc:identifier><dc:title>Links</dc:title>'
               '<dc:language>en</dc:language></metadata><manifest>'
               '<item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/>'
               '</manifest><spine><itemref idref="c1"/></spine></package>', compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/c1.xhtml", chapter, compress_type=zipfile.ZIP_DEFLATED)
