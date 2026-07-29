#!/bin/sh
#
# Build a User's Guide PDF from docs/<name>.md.
#
#   docs/<name>.md  --(pandoc)-->  HTML  --(Chrome --print-to-pdf)-->  docs/<name>.pdf
#
# This is NOT part of the software build. It needs pandoc and a Chromium-based
# browser; there is no LaTeX. pandoc emits a self-contained HTML page (fonts and
# CSS inlined as data: URIs) and the browser paginates and prints it, rendering
# the same print CSS a browser would on Cmd-P. Adapted from
# ~/src/altairsim/tools/build-docs.sh.
#
#   usage: tools/build-docs.sh [name] [outdir]
#          name defaults to asm-manual; also accepts load-manual.

set -eu

root=$(cd "$(dirname "$0")/.." && pwd)
name=${1:-asm-manual}
out=${2:-$root/docs}
src=$root/docs/$name.md
css=$root/docs/print.css
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# Page title (browser tab / PDF metadata) for the known guides.
case "$name" in
  asm-manual)  title="CP/M Assembler (ASM) User's Guide" ;;
  load-manual) title="CP/M LOAD Utility User's Guide" ;;
  *)           title="$name" ;;
esac

have() { command -v "$1" > /dev/null 2>&1; }

if ! have pandoc; then
  echo "build-docs: pandoc is not installed -- it turns the Markdown into a page." >&2
  echo "            The Markdown manual is complete and readable at docs/$name.md." >&2
  echo "            To get the PDF:  brew install pandoc" >&2
  exit 1
fi

# The browser is the PDF engine. Any Chromium will do; name the ones we know.
chrome=""
for c in \
  "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome" \
  "/Applications/Chromium.app/Contents/MacOS/Chromium" \
  "/Applications/Microsoft Edge.app/Contents/MacOS/Microsoft Edge" \
  google-chrome chromium chromium-browser microsoft-edge; do
  if [ -x "$c" ] || have "$c"; then chrome=$c; break; fi
done

if [ -z "$chrome" ]; then
  echo "build-docs: no Chromium-based browser found -- one is used as the PDF engine." >&2
  echo "            (Not LaTeX: a browser already paginates and already renders our CSS.)" >&2
  exit 1
fi

[ -f "$src" ] || { echo "build-docs: $src is missing." >&2; exit 1; }

# --- Markdown -> self-contained HTML -------------------------------------
# --embed-resources inlines the CSS and, through it, the fonts (resolved
# relative to print.css). --from gfm+raw_html so the cover/notice/toc <div>s
# pass through. No --toc: the guide carries its own dot-leader contents page.
pandoc "$src" \
  --standalone --embed-resources \
  --from=gfm+raw_html --to=html5 \
  --metadata title="$title" \
  --css "$css" \
  -o "$work/$name.html"

# --- HTML -> PDF ---------------------------------------------------------
"$chrome" --headless --disable-gpu --no-pdf-header-footer \
          --print-to-pdf="$work/$name.pdf" "$work/$name.html" 2>/dev/null

[ -s "$work/$name.pdf" ] || { echo "build-docs: $name.pdf came out empty." >&2; exit 1; }

# --- Page numbers --------------------------------------------------------
# Chrome cannot paginate with CSS counters, so stamp the printed page numbers
# on the body pages afterward (front matter stays unnumbered). Optional: needs
# reportlab + pypdf. Numbers are set in the same DejaVu face, so the font check
# below still passes. If the libraries are absent, ship the unnumbered PDF.
if python3 -c "import reportlab, pypdf" 2>/dev/null; then
  if python3 "$root/tools/paginate.py" "$work/$name.pdf" "$work/$name.num.pdf" 4; then
    mv "$work/$name.num.pdf" "$work/$name.pdf"
  else
    echo "build-docs: (page numbering failed -- shipping the unnumbered PDF)" >&2
  fi
else
  echo "build-docs: (no reportlab/pypdf -- pages will not be numbered)" >&2
  echo "            To number them:  pip3 install reportlab pypdf" >&2
fi

# --- Every face in the finished PDF must be one we shipped ---------------
# Catches a character neither embedded weight has, which the browser would
# quietly satisfy from a local font (a different result on another machine).
if have pdffonts; then
  faces=$(pdffonts "$work/$name.pdf" | awk 'NR > 2 { print $1 }' | sed 's/^[A-Z]*+//' |
          sort -u | grep -v '^$' || true)
  strangers=$(echo "$faces" | grep -vxE 'DejaVuSansMono(-Bold)?' || true)
  if [ -n "$strangers" ]; then
    echo "build-docs: $name.pdf is set in fonts WE DID NOT SHIP:" >&2
    echo "$strangers" | sed 's/^/              /' >&2
    echo "            Some character is not in DejaVu Sans Mono, so the browser borrowed" >&2
    echo "            a face from THIS machine. Find the character and write it differently," >&2
    echo "            or extend the fallback in docs/print.css." >&2
    exit 1
  fi
else
  echo "build-docs: (no pdffonts -- skipping the font check; install poppler to run it)" >&2
fi

mv "$work/$name.pdf" "$out/$name.pdf"
echo "build-docs: $out/$name.pdf"
