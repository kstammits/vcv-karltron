#!/bin/sh
# Panel sources (live <text>, href="snail.png") -> res/*.svg for Rack:
# text converted to outlined paths and snail embedded as a data: URI,
# matching the library convention (Rack's SVG renderer ignores <text>
# and relative raster hrefs). Edit panels/*.svg, then run this.
set -e
INK=/Applications/Inkscape.app/Contents/MacOS/inkscape
cd "$(dirname "$0")/.."
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
python3 - "$TMP" <<'EOF'
import base64, re, sys, glob, os
tmp = sys.argv[1]
snail = base64.b64encode(open('res/snail.png', 'rb').read()).decode()
for p in glob.glob('panels/*.svg'):
	s = open(p).read()
	def repl(m):
		attrs = re.sub(r'\s+(xlink:)?href="[^"]*"', '', m.group(1))
		return '<image%s href="data:image/png;base64,%s"/>' % (attrs, snail)
	s2, n = re.subn(r'<image((?:\s+[\w:.-]+="[^"]*")*)\s*/>', repl, s, count=1)
	if n == 0:
		s2 = s  # no raster to inline (snail is a widget texture now)
	open(os.path.join(tmp, os.path.basename(p)), 'w').write(s2)
EOF
for f in "$TMP"/*.svg; do
	base=$(basename "$f")
	"$INK" "$f" --export-text-to-path --export-plain-svg="res/$base" >/dev/null 2>&1
	echo "res/$base written"
done