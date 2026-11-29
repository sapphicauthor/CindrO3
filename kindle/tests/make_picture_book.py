#!/usr/bin/env python3
"""Makes a one-chapter EPUB with a picture between two paragraphs (a dark grey 400 x 300 PNG), for
the reader's Pictures setting (Show / Placeholder / Hide). Its paragraphs have margins in an embedded
<style> block, for Paragraph Spacing and Embedded Styles.

    make_picture_book.py OUT.epub
"""
import struct
import sys
import zipfile
import zlib


def png(w, h, gray):
    raw = b"".join(b"\x00" + bytes([gray]) * w for _ in range(h))
    def chunk(t, b):
        return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


out = sys.argv[1]
text = ("<p>The rain made small maps on the stones, and the lanterns swayed over the water while "
        "everyone in the market waited for the boats to come in.</p>")
chapter = ('<?xml version="1.0" encoding="utf-8"?><html xmlns="http://www.w3.org/1999/xhtml"><head>'
           '<title>Pictures</title><style>p { margin: 0.6em 0; }</style></head><body><h1>Pictures</h1>' + text +
           '<p><img src="pic.png" alt="A grey square"/></p>' + text + "</body></html>")
with zipfile.ZipFile(out, "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip", compress_type=zipfile.ZIP_STORED)
    z.writestr("META-INF/container.xml",
               '<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
               '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
               "</rootfiles></container>", compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/content.opf",
               '<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf" version="3.0" '
               'unique-identifier="id"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/">'
               '<dc:identifier id="id">picture-test</dc:identifier><dc:title>Pictures</dc:title>'
               '<dc:language>en</dc:language></metadata><manifest>'
               '<item id="c1" href="c1.xhtml" media-type="application/xhtml+xml"/>'
               '<item id="pic" href="pic.png" media-type="image/png"/>'
               '</manifest><spine><itemref idref="c1"/></spine></package>', compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/c1.xhtml", chapter, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/pic.png", png(400, 300, 64), compress_type=zipfile.ZIP_STORED)
