#!/usr/bin/env python3
"""Build the Karltron panels from params and run the bake/install/render loop.

Every module's panel is one entry in panel_params.py: hp, hole columns,
background color, optional title, and the print itself (art) as verbatim
SVG lines. This script writes panels/<mod>.svg from that entry, bakes the
light and dark variants into res/ with Inkscape, installs them into the
Rack2 plugin dir, and renders a headless screenshot for checking.

The dark variant is the same params with a graphite-gray face and white
silkscreen ink - the JLCPCB black hardware - and swaps live in Rack via
ThemedSvgPanel on the dark-panels setting.

    python3 panels/mkpanel.py cmp           # write panels/cmp.svg
    python3 panels/mkpanel.py cmp --loop    # write + bake + install + render
    python3 panels/mkpanel.py all --loop    # every module

make-holes.py and make-res.sh still work across the tree unchanged.
"""
import importlib.util
import os
import re
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))  # plugin/panels
ROOT = os.path.dirname(HERE)                       # plugin/
INK = "/Applications/Inkscape.app/Contents/MacOS/inkscape"
RACK = "/Applications/VCV Rack 2 Free.app/Contents/MacOS/Rack"
RACK_PLUGIN = os.path.expanduser(
    "~/Library/Application Support/Rack2/plugins-mac-arm64/karltron")
LOG = os.path.expanduser("~/Library/Application Support/Rack2/log.txt")

# The dark face: graphite gray with white silkscreen, per the JLCPCB panels.
# Only the silkscreen inks swap; metal rings, jack holes, colored knobs and
# the tube glass print the same on both themes.
DARK_BG = "#2a2a2a"
DARK_INK = "#f2f0ea"
DARK_INK_SWAP = re.compile(r"#(111|333|000)(?![0-9a-fA-F])")

# make-holes.py's dash blocks a plain import; load it by path so the
# mount-hole stamping is reused, not copied. No bytecode cache: the repo
# tree stays clean.
sys.dont_write_bytecode = True
_spec = importlib.util.spec_from_file_location(
    "make_holes", os.path.join(HERE, "make-holes.py"))
holes = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(holes)

from panel_params import PARAMS  # noqa: E402  (lives next to this script)


def esc(s):
    """XML-escape a title so > and & survive the source."""
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def emit(mod, dark=False):
    """The whole panel SVG for one PARAMS entry, mount holes included."""
    p = PARAMS[mod]
    w = p["hp"] * 5.08
    bg = DARK_BG if dark else p["bg"]
    # The stamp bakes the house cream background; swap in this panel's own.
    stamp = holes.block(w, 128.5, p["holes"])
    if bg != holes.BG:
        stamp = stamp.replace(f'fill="{holes.BG}"', f'fill="{bg}"')
    f = holes.f
    out = [
        '<?xml version="1.0" encoding="UTF-8" standalone="no"?>',
        "<svg",
        f'   width="{f(w)}mm"',
        '   height="128.5mm"',
        f'   viewBox="0 0 {f(w)} 128.5"',
        '   version="1.1"',
        '   xmlns="http://www.w3.org/2000/svg"',
        '   xmlns:xlink="http://www.w3.org/1999/xlink">',
        "<!-- MOUNT-HOLES:BEGIN (house style, stamped by make-holes.py) -->",
        "HOLE-COLS: " + ", ".join(str(c) for c in p["holes"]),
    ]
    out += stamp.splitlines()
    out += ["  <!-- MOUNT-HOLES:END -->", ""]
    t = p["title"]
    if t is not None:
        out.append(f'  <text x="{f(t["x"])}" y="{f(t["y"])}" '
                   'font-family="Arial Rounded MT Bold" '
                   f'font-size="{f(t["size"])}" font-weight="bold" '
                   f'text-anchor="middle" '
                   f'fill="{DARK_INK if dark else t["fill"]}">'
                   f'{esc(t["text"])}</text>')
    for line in p["art"]:
        out.append(DARK_INK_SWAP.sub(DARK_INK, line) if dark else line)
    out.append("</svg>")
    return "\n".join(out) + "\n"


def bake(svg_text, name):
    """SVG text -> res/<name>.svg, text outlined like make-res.sh."""
    tmp = os.path.join(ROOT, "res", name + ".baking.svg")
    with open(tmp, "w") as fh:
        fh.write(svg_text)
    subprocess.run([INK, tmp, "--export-text-to-path",
                    f"--export-plain-svg={os.path.join(ROOT, 'res', name + '.svg')}"],
                   check=True, capture_output=True)
    os.remove(tmp)
    print(f"res/{name}.svg baked")


def install(mod):
    """Copy the baked panels + plugin.json into Rack2's plugin dir."""
    rels = [os.path.join("res", mod + ".svg"), "plugin.json"]
    if PARAMS[mod].get("dark", True):
        rels.append(os.path.join("res", mod + "_dark.svg"))
    else:
        # light-only module: drop any stale dark twin so it never ships
        for stale in [os.path.join(ROOT, "res", mod + "_dark.svg"),
                      os.path.join(RACK_PLUGIN, "res", mod + "_dark.svg")]:
            if os.path.exists(stale):
                os.remove(stale)
    for rel in rels:
        shutil.copy(os.path.join(ROOT, rel), os.path.join(RACK_PLUGIN, rel))
    print(f"installed {mod} into {RACK_PLUGIN}")


def render():
    """Headless render of every module, then a one-line log health check."""
    subprocess.run([RACK, "-t", "1"], check=True, capture_output=True)
    errs = sum(1 for line in open(LOG) if "error" in line.lower())
    print(f"render rc=0, {errs} log errors")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    loop = "--loop" in sys.argv
    if not args:
        sys.exit(__doc__)
    mods = sorted(PARAMS) if args[0] == "all" else args
    for mod in mods:
        if mod not in PARAMS:
            sys.exit(f"{mod}: no PARAMS entry in panel_params.py")
        with open(os.path.join(HERE, mod + ".svg"), "w") as fh:
            fh.write(emit(mod))
        print(f"panels/{mod}.svg written from PARAMS")
        if loop:
            bake(emit(mod), mod)
            if PARAMS[mod].get("dark", True):
                bake(emit(mod, dark=True), mod + "_dark")
            install(mod)
    if loop:
        render()


if __name__ == "__main__":
    main()