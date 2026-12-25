#!/usr/bin/env python3
"""Writes the PDF fixtures used by tests/extract_test.cpp.

All text is made up, so the PDFs are safe to publish. They are committed, so
the tests do not need Python. Rerun this only to change a fixture:

    python3 tests/fixtures/make_fixtures.py
"""

import pathlib
import zlib

HERE = pathlib.Path(__file__).parent


def make_pdf(contents):
    """Builds a PDF with one page per content stream."""
    kids = " ".join(f"{4 + 2 * i} 0 R" for i in range(len(contents)))
    objects = [
        b"<</Type/Catalog/Pages 2 0 R>>",
        f"<</Type/Pages/Count {len(contents)}/Kids[{kids}]>>".encode(),
        b"<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>",
    ]
    for i, content in enumerate(contents):
        objects.append(
            b"<</Type/Page/Parent 2 0 R/MediaBox[0 0 300 300]"
            b"/Resources<</Font<</F1 3 0 R>>>>"
            + f"/Contents {5 + 2 * i} 0 R>>".encode()
        )
        data = zlib.compress(content.encode("ascii"), 9)
        objects.append(
            f"<</Length {len(data)}/Filter/FlateDecode>>\nstream\n".encode()
            + data
            + b"\nendstream"
        )

    out = b"%PDF-1.4\n"
    offsets = []
    for number, body in enumerate(objects, start=1):
        offsets.append(len(out))
        out += f"{number} 0 obj\n".encode() + body + b"\nendobj\n"
    xref = len(out)
    out += f"xref\n0 {len(objects) + 1}\n0000000000 65535 f \n".encode()
    for offset in offsets:
        out += f"{offset:010d} 00000 n \n".encode()
    out += (
        f"trailer<</Size {len(objects) + 1}/Root 1 0 R>>\n"
        f"startxref\n{xref}\n%%EOF\n"
    ).encode()
    return out


def text(words, x=20, y=200, size=12):
    return f"BT /F1 {size} Tf {x} {y} Td ({words}) Tj ET"


BLANK = ""
# A single gray pixel, scaled up to a 100 by 100 square.
IMAGE = "q 100 0 0 100 20 20 cm BI /W 1 /H 1 /CS /G /BPC 8 ID A EI Q"


def big_page(number):
    """38 lines of 6 copies of a word that names the page."""
    line = f"page{number} word " * 6
    return " ".join(text(line, x=5, y=290 - 7 * k, size=6) for k in range(38))


FIXTURES = {
    "three_pages.pdf": [text("alpha"), text("bravo"), text("charlie")],
    "blank_and_image.pdf": [text("alpha"), BLANK, text("charlie"), IMAGE, BLANK],
    "all_blank.pdf": [BLANK, BLANK],
    "sixty_pages.pdf": [big_page(n) for n in range(1, 61)],
}

for name, pages in FIXTURES.items():
    (HERE / name).write_bytes(make_pdf(pages))
