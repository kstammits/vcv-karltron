#!/usr/bin/env python3
"""Stamp the house mount-hole style (spVCF, Karl Dec 23) into every panel.

One definition, stamped between MOUNT-HOLES markers in panels/*.svg: a
punched panel background (nonzero winding: outer CW, holes CCW), the gray
rim ring (outer stadium minus the punched hole), and a translucent dark
blend over the punch so the rails read through toned down. The old per-panel
drawn-hole copy-paste (and the b9bdc2/222 twin on Dual Delay) is removed.

Hole columns are inferred from whatever hole art a panel already carries
(clustered by cx), so Dual Delay keeps its right-hand pair and every other
panel keeps its single left column. Canonical geometry from spVCF: rim
stadium r2.2 at cx+-1.3, inner r1.6 at cx+-1.2, top y 0.8-5.2 / 1.4-4.6,
bottom y 123.3-127.7 / 123.9-127.1 on a 128.5 mm panel.

Run after editing panels/ or adding a panel, before baking:
    python3 panels/make-holes.py && sh panels/make-res.sh
"""
import glob
import re

BG = "#f2f0ea"
RIM = "#c9c9c9"
HOLE_FILLS = ["#c9c9c9", "#1c1c1c", "#141414", "#b9bdc2", "#222"]
# canonical geometry (spVCF), per hole end
TOP = dict(rim=(0.8, 5.2), inner=(1.4, 4.6), r_out=2.2, r_in=1.6)
BOT = dict(rim=(123.3, 127.7), inner=(123.9, 127.1), r_out=2.2, r_in=1.6)


def f(x):
    """Tidy coordinate: two decimals, trailing zeros stripped."""
    return f"{x:.2f}".rstrip("0").rstrip(".")


def stadium(x0, x1, y0, y1, r, ccw):
    """One stadium subpath; ccw flips the winding for punch holes."""
    x0, x1, y0, y1, r = map(f, (x0, x1, y0, y1, r))
    if ccw:  # inner: right->left on top so the hole winds CCW
        return (f"M{x1} {y0} L{x0} {y0} A{r} {r} 0 0 0 {x0} {y1} "
                f"L{x1} {y1} A{r} {r} 0 0 0 {x1} {y0} Z")
    return (f"M{x0} {y0} L{x1} {y0} A{r} {r} 0 0 1 {x1} {y1} "
            f"L{x0} {y1} A{r} {r} 0 0 1 {x0} {y0} Z")


def hole_end(cx, end):
    """(rim subpath, inner subpath) for one column at one end."""
    t = TOP if end == "top" else BOT
    ro, ri = t["r_out"], t["r_in"]
    rim = stadium(cx - 1.3, cx + 1.3, t["rim"][0], t["rim"][1], ro, False)
    inner = stadium(cx - 1.2, cx + 1.2, t["inner"][0], t["inner"][1], ri, True)
    return rim, inner


def block(w, h, cols):
    """The three stamped paths: punched bg, rim ring, blend."""
    bg = f"M0 0 H{f(w)} V{f(h)} H0 Z"
    rim = blend = ""
    for end in ("top", "bot"):
        for cx in cols:
            r, i = hole_end(cx, end)
            bg += i
            rim += r + i
            blend += i
    return (
        f'  <path fill="{BG}" d="{bg}"/>\n'
        f'  <path fill="{RIM}" d="{rim}"/>\n'
        f'  <path fill="#1c1c1c" fill-opacity="0.55" d="{blend}"/>\n'
    )


def infer_cols(s):
    """Hole column centers from existing hole art in the edge bands."""
    cxs = []
    for m in re.finditer(r'<(circle|rect)[^>]*>', s):
        t = m.group(0)
        if not re.search(r'fill="(?:' + "|".join(HOLE_FILLS) + r')"', t):
            continue
        cy = re.search(r'cy="([0-9.]+)"', t)
        cx = re.search(r'cx="([0-9.]+)"', t)
        if cy and cx and (float(cy.group(1)) <= 7 or float(cy.group(1)) >= 121.5):
            cxs.append(float(cx.group(1)))
    cxs.sort()
    cols = []
    for c in cxs:  # cluster: rim and inner circles share a column
        if not cols or c - cols[-1][-1] > 3:
            cols.append([c])
        else:
            cols[-1].append(c)
    return [round(sum(g) / len(g), 2) for g in cols] or [7.74]


def strip_old_holes(s):
    """Drop drawn hole art (edge bands only, so jack rings survive) and the
    spVCF-style punched bg / rim / blend paths, which the block replaces."""
    def keep(m):
        t = m.group(0)
        fill = re.search(r'fill="(#[0-9a-fA-F]{6})"', t)
        fill = fill.group(1) if fill else ""
        if "<path" in t:
            # punched bg / rim ring / blend: re-stamped by the block
            return "" if fill in (BG, "#c9c9c9", "#1c1c1c") else t
        if fill == BG and "<rect" in t:
            hh = re.search(r'height="([0-9.]+)"', t)
            if hh and float(hh.group(1)) >= 100:
                return ""  # full-panel bg rect: the block punches it instead
            return t
        if fill not in HOLE_FILLS:
            return t
        cy = re.search(r'cy="([0-9.]+)"', t)
        y = float(cy.group(1)) if cy else -1
        if not cy:  # rect: use its center
            r = re.search(r'y="([0-9.]+)"', t)
            hh = re.search(r'height="([0-9.]+)"', t)
            y = float(r.group(1)) + float(hh.group(1)) / 2 if r and hh else -1
        return "" if (y <= 7 or y >= 121.5) else t

    return re.sub(r'<(?:circle|rect|path)[^>]*/>', keep, s)


def main():
    for path in sorted(glob.glob("panels/*.svg")):
        s = open(path).read()
        m = re.search(r'viewBox="0 0 ([0-9.]+) ([0-9.]+)"', s)
        w, h = float(m.group(1)), float(m.group(2))
        if "MOUNT-HOLES:BEGIN" in s:  # idempotent: re-stamp in place
            cols = [float(c) for c in re.search(
                r'HOLE-COLS: ([0-9., ]+)', s).group(1).split(",")]
            body = block(w, h, cols)
            s = re.sub(r'<!-- MOUNT-HOLES:BEGIN.*?MOUNT-HOLES:END -->',
                       "<!-- MOUNT-HOLES:BEGIN (house style, stamped by "
                       "make-holes.py) -->\nHOLE-COLS: "
                       + ", ".join(str(c) for c in cols) + "\n" + body
                       + "  <!-- MOUNT-HOLES:END -->", s, flags=re.S)
        else:
            cols = infer_cols(s)
            s = strip_old_holes(s)
            # the block is background art: stamp it right after the <svg> tag
            # so it draws under everything, for rect-bg and punched-bg panels
            # alike (spVCF's old punch/rim/blend paths go in strip_old_holes;
            # their comments still describe the stamped technique)
            marker = ("<!-- MOUNT-HOLES:BEGIN (house style, stamped by "
                      "make-holes.py) -->\nHOLE-COLS: "
                      + ", ".join(str(c) for c in cols) + "\n"
                      + block(w, h, cols) + "  <!-- MOUNT-HOLES:END -->\n")
            head = re.search(r'<svg[^>]*>', s)
            s = s[:head.end()] + "\n" + marker + s[head.end():]
        open(path, "w").write(s)
        print(f"{path}: stamped cols {cols}")


if __name__ == "__main__":
    main()