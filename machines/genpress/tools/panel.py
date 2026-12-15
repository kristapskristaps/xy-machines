"""Generate the Gen Press front panel in the SDK's retained SVG format."""

import math
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
svg = [
    re.sub(
        r"node_(\d+)",
        lambda m: "node_" + str(int(m[1]) - 2),
        (root / "tools/header.svg.in").read_text(),
    )
]
nodes = []


def item(body, fill, outline="", w=1, mode=0, x=0, y=0):
    tag, attrs = body.split(" ", 1)
    binding = ""
    if mode:
        binding = (
            f' id="genpress_node_{8 + len(nodes)}" transform="matrix(1 0 0 1 {x} {y})"'
        )
        nodes.append((x, y, mode))
    ink = f' stroke="#{outline * 3}" stroke-width="{w}"' if outline else ""
    svg.append(f'<{tag}{binding} {attrs} fill="#{fill * 3}"{ink}/>')


def box(x, y, w, h, fill, *args):
    item(f'path d="M{x},{y} L{x + w},{y} L{x + w},{y + h} L{x},{y + h} Z"', fill, *args)


def dot(x, y, r, fill, *args):
    item(f'circle cx="{x}" cy="{y}" r="{r}"', fill, *args)


def path(points, fill, *args):
    item('path d="M' + " L".join(f"{x},{y}" for x, y in points) + ' Z"', fill, *args)


# Die-cast deck, recessed transport and compression gauge.
box(79, 57, 322, 148, "19", "64")
box(79, 205, 322, 5, "40")
box(92, 210, 29, 4, "19")
box(359, 210, 29, 4, "19")
box(88, 65, 194, 132, "07", "4b")
for x in [84, 396]:
    for y in [62, 200]:
        dot(x, y, 1.3, "96")
# Record with eccentric centre label and a pivoting stylus.
for r, c in [
    (63, "96"),
    (62, "19"),
    (57, "4b"),
    (56, "19"),
    (48, "40"),
    (47, "19"),
    (36, "40"),
    (35, "19"),
    (25, "07"),
    (22, "cd"),
]:
    dot(0, 0, r, c, "", 1, 1, 168, 131)
dot(0, 0, 3, "07", "", 1, 1, 168, 131)
box(-1, -18, 2, 9, "19", "", 1, 2, 168, 131)
dot(0, 0, 12, "4b", "96", 1, 1, 257, 87)
path(
    [(-3, -8), (3, -8), (3, 50), (-13, 70), (-17, 67), (-3, 48)],
    "96",
    "",
    1,
    3,
    257,
    87,
)
path([(-13, 58), (-6, 64), (-19, 80), (-27, 73)], "cd", "", 1, 3, 257, 87)
dot(0, 0, 4, "19", "", 1, 1, 257, 87)
# Cassette shell, window, tape packs and castellated hubs.
box(-91, -57, 182, 114, "96", "cd", 1, 4, 185, 131)
box(-84, -48, 168, 73, "19", "", 1, 4, 185, 131)
box(-79, -40, 158, 12, "4b", "", 1, 5, 185, 131)
box(-77, -22, 154, 42, "07", "", 1, 4, 185, 131)
for x in [139, 231]:
    dot(0, 0, 20, "4b", "", 1, 4, x, 130)
    dot(0, 0, 14, "cd", "", 1, 4, x, 130)
    dot(0, 0, 10, "07", "", 1, 4, x, 130)
    for i in range(6):
        a = i * math.pi / 3
        dot(
            round(10 * math.cos(a), 2),
            round(10 * math.sin(a), 2),
            2,
            "cd",
            "",
            1,
            6 if x == 139 else 7,
            x,
            130,
        )
box(-20, -8, 40, 16, "64", "", 1, 4, 185, 130)
for x in range(-15, 16, 5):
    box(x, -4, 1, 8, "19", "", 1, 4, 185, 130)
path([(-62, 0), (-52, -24), (52, -24), (62, 0)], "4b", "", 1, 4, 185, 188)
for x in [-42, -16, 16, 42]:
    dot(x, -10, 4, "07", "", 1, 4, 185, 188)
for x in [100, 270]:
    for y in [80, 182]:
        dot(0, 0, 2, "19", "", 1, 4, x, y)
# Stable scratches and dust ranks.
for i in range(8):
    box(-1, -3, 1, 6, "cd", "", 1, 8, 121 + (i * 29) % 90, 102 + (i * 41) % 57)
for i in range(12):
    dot(0, 0, 1.3, "96", "", 1, 9, 113 + (i * 39) % 115, 94 + (i * 23) % 74)
box(294, 72, 94, 58, "07", "64")
for i in range(-6, 7):
    a = math.radians(9 * i)
    x, y = round(341 + 45 * math.sin(a)), round(124 - 45 * math.cos(a))
    box(x, y, 2, 5 if i % 3 == 0 else 2, "cd" if i < 4 else "96")
path([(-2, 0), (0, -41), (2, 0)], "cd", "", 1, 10, 341, 124)
dot(341, 124, 5, "4b")
for i in range(9):
    box(300 + 10 * i, 138, 5, 9, "96", "", 1, 11, 0, 0)
box(300, 173, 85, 3, "07")
for i in range(9):
    box(300 + 10 * i, 164, 1, 4, "64")
box(-4, -9, 8, 18, "cd", "", 1, 12, 300, 174)
for i in range(4):
    box(301 + 22 * i, 190, 17, 3, "4b")
box(0, 0, 17, 3, "cd", "", 1, 13, 301, 190)
svg += [
    '<circle id="genpress_palette_0" cx="640" cy="0" r="1" fill="#969696" stroke="#969696" stroke-width="1"/>',
    "</g>",
]
(root / "panel.svg.fragment").write_text("\n".join(svg) + "\n")
(root / "panel.h").write_text(
    "#pragma once\nnamespace genpress {\nstruct Part { short x,y,kind; };\nconstexpr Part parts[] = {\n"
    + "".join("    {%s, %s, %s},\n" % t for t in nodes)
    + "};\n}\n"
)
print(len(nodes) + 8)
