#!/usr/bin/env python3
"""Stamp centered page numbers onto the body pages of the ASM User's Guide.

Chrome's --print-to-pdf cannot paginate with CSS page counters, so we add the
numbers afterward. Front matter (the cover, the notice, and the contents page)
is left unnumbered; the first content page is numbered "1", matching the
original guide's convention and the numbers printed in the table of contents.

The number is set in DejaVu Sans Mono -- the same face the document is embedded
in -- so tools/build-docs.sh's "no stranger faces" check stays green.

    usage: paginate.py IN.pdf OUT.pdf [FIRST_NUMBERED_PAGE]

FIRST_NUMBERED_PAGE is 1-based over the physical pages (default 4: cover=1,
notice=2, contents=3, so content begins on physical page 4 = printed page 1).
"""
import io
import os
import sys

from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.pdfgen import canvas
from pypdf import PdfReader, PdfWriter

FONT_PATH = os.path.join(os.path.dirname(__file__), "..", "docs", "fonts",
                         "DejaVuSansMono.ttf")


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]
    first = int(sys.argv[3]) if len(sys.argv) > 3 else 4

    pdfmetrics.registerFont(TTFont("DejaVuSansMono", FONT_PATH))

    reader = PdfReader(src)
    writer = PdfWriter()

    for i, page in enumerate(reader.pages):          # i is 0-based
        physical = i + 1
        if physical >= first:
            number = physical - (first - 1)          # printed page number
            w = float(page.mediabox.width)
            h = float(page.mediabox.height)
            buf = io.BytesIO()
            c = canvas.Canvas(buf, pagesize=(w, h))
            c.setFont("DejaVuSansMono", 9)
            c.drawCentredString(w / 2.0, 34, str(number))
            c.save()
            buf.seek(0)
            page.merge_page(PdfReader(buf).pages[0])
            strip_helvetica(page)                    # reportlab adds an unused one
        writer.add_page(page)

    with open(dst, "wb") as fh:
        writer.write(fh)


def strip_helvetica(page):
    """Delete dangling (unused) Helvetica font resources reportlab attaches to
    each overlay page. The page number is drawn in DejaVu Sans Mono; Helvetica is
    never referenced by any content operator, so removing it keeps the PDF's
    embedded-only font guarantee."""
    try:
        fonts = page["/Resources"]["/Font"]
    except (KeyError, TypeError):
        return
    for key in [k for k in list(fonts.keys())
                if fonts[k].get_object().get("/BaseFont") == "/Helvetica"]:
        del fonts[key]


if __name__ == "__main__":
    main()
