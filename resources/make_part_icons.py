"""Makes AeroEditor/PartIcons.ttf, the icons AeroEditor shows for the parts of an aeroplane, and PartIcons.h, which names them.

The icons are drawn here as lines on a 24 x 24 grid (y downwards), two units wide with round ends, like the Lucide
icons in Icons.ttf, so the two sets look alike. Each line is turned into filled shapes (a strip for each straight
piece and a disc at each point), which overlap, and the font fills where any of them are.

Run it from anywhere, after changing an icon:
    python resources/make_part_icons.py
Add --preview <file.png> to also draw every icon, small and large, into a picture.
"""

import math
import os
import sys

from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen

HERE = os.path.dirname(os.path.abspath(__file__))
FONT_FILE = os.path.join(HERE, "AeroEditor", "PartIcons.ttf")
HEADER_FILE = os.path.join(HERE, "..", "source", "AeroEditor", "PartIcons.h")

FIRST_CODEPOINT = 0xF100   # In the Private Use Area, after Lucide's
LINE_WIDTH = 2.0
UNITS_PER_EM = 1000
GRID_SCALE = UNITS_PER_EM / 23.0   # So a line along the grid's edge just fits, as with Lucide


# ---------------------------------------------------------------------------------------------------------------------
# Drawing on the grid. An icon is a list of shapes, each a list of points that's filled.

def disc(cx, cy, r, n=16):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def ellipse_points(cx, cy, rx, ry, n=48, angle=0.0):
    c, s = math.cos(angle), math.sin(angle)
    points = []
    for i in range(n):
        t = 2 * math.pi * i / n
        x, y = rx * math.cos(t), ry * math.sin(t)
        points.append((cx + x * c - y * s, cy + x * s + y * c))
    return points


def line(points, closed=False):
    """A line through the points, LINE_WIDTH wide, with round joins and ends"""
    r = LINE_WIDTH / 2
    shapes = []
    pairs = list(zip(points, points[1:]))
    if closed:
        pairs.append((points[-1], points[0]))
    for (x0, y0), (x1, y1) in pairs:
        dx, dy = x1 - x0, y1 - y0
        length = math.hypot(dx, dy)
        if length < 1e-6:
            continue
        nx, ny = -dy / length * r, dx / length * r
        shapes.append([(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)])
    for x, y in points:
        shapes.append(disc(x, y, r))
    return shapes


def filled(points):
    return [list(points)]


def aerofoil(x0, x1, y, thickness=0.34, camber=0.05, camber_at=0.4, n=20):
    """An exaggerated NACA four-digit section, from the trailing edge along the top and back along the bottom"""
    chord = x1 - x0

    def surface(u):
        t = thickness * 5 * (0.2969 * math.sqrt(u) - 0.1260 * u - 0.3516 * u ** 2 + 0.2843 * u ** 3 - 0.1036 * u ** 4)
        if u < camber_at:
            c = camber / camber_at ** 2 * (2 * camber_at * u - u ** 2)
        else:
            c = camber / (1 - camber_at) ** 2 * (1 - 2 * camber_at + 2 * camber_at * u - u ** 2)
        return c, t

    stations = [0.5 * (1 - math.cos(math.pi * i / n)) for i in range(n + 1)]   # Closer together at the nose
    top, bottom = [], []
    for u in stations:
        c, t = surface(u)
        top.append((x0 + u * chord, y - (c + t) * chord))
        bottom.append((x0 + u * chord, y - (c - t) * chord))
    return list(reversed(top)) + bottom[1:-1], surface


def icon_wing():
    # A solid section, since an outline closes up when it's small
    points, _ = aerofoil(1.5, 22.5, 12.5, thickness=0.28)
    return filled(points)


def icon_control_surface():
    # The front of a solid section, then a gap, then the moving part, turned down
    x0, x1, y = 2, 22, 11.5
    chord = x1 - x0
    thickness = 0.3
    points, surface = aerofoil(x0, x1, y, thickness=thickness)
    cut = 13.5
    u = (cut - x0) / chord
    c, t = surface(u)
    # Points run from the trailing edge along the top to the nose and back along the bottom
    middle = len(points) // 2
    top_part = [p for p in points[:middle + 1] if p[0] <= cut]
    bottom_part = [p for p in points[middle + 1:] if p[0] <= cut]
    shapes = filled([(cut, y - (c + t) * chord)] + top_part + bottom_part + [(cut, y - (c - t) * chord)])

    # The moving part has a rounded front at the hinge, clear of the cut
    hinge_x = 16.5
    c, t = surface((hinge_x - x0) / chord)
    half = t * chord
    hinge = (hinge_x, y - c * chord)
    angle = math.radians(30)
    length = 6.0
    tip = (hinge[0] + length * math.cos(angle), hinge[1] + length * math.sin(angle))
    nx, ny = -math.sin(angle), math.cos(angle)
    shapes += filled([(hinge[0] - nx * half, hinge[1] - ny * half), tip, (hinge[0] + nx * half, hinge[1] + ny * half)])
    shapes += filled(disc(hinge[0], hinge[1], half, 16))
    return shapes


def bezier(p0, p1, p2, p3, n=10):
    """Points along a cubic Bezier curve, leaving out the first"""
    points = []
    for i in range(1, n + 1):
        s = i / n
        a, b, c, d = (1 - s) ** 3, 3 * s * (1 - s) ** 2, 3 * s ** 2 * (1 - s), s ** 3
        points.append((a * p0[0] + b * p1[0] + c * p2[0] + d * p3[0], a * p0[1] + b * p1[1] + c * p2[1] + d * p3[1]))
    return points


def icon_fuselage():
    # A solid airliner-like fuselage from the side, facing left: a round nose, a straight body, and the tail
    # sweeping up into a swept fin. The body is thicker than a real one, so it reads when small, and the fin is kept
    # low, so it looks like a fuselage rather than a whole aeroplane.
    y = 2.75   # Moves it all down, to centre it
    nose = (1.5, 12.6 + y)
    points = [nose]
    points += bezier(nose, (1.5, 10.2 + y), (4.0, 9.0 + y), (7.5, 9.0 + y))                    # Over the nose
    points += [(14.0, 9.0 + y)]                                                                # Along the top
    points += bezier((14.0, 9.0 + y), (15.5, 9.0 + y), (16.3, 8.2 + y), (17.0, 7.2 + y))       # Into the fin
    points += [(19.2, 3.0 + y), (22.3, 3.0 + y), (21.8, 8.5 + y), (22.5, 10.0 + y)]             # The fin, to the tail
    points += bezier((22.5, 10.0 + y), (19.0, 12.0 + y), (15.0, 14.5 + y), (11.0, 14.5 + y))   # Under the tail
    points += [(5.0, 14.5 + y)]                                                                # Along the bottom
    points += bezier((5.0, 14.5 + y), (3.0, 14.5 + y), (1.5, 14.3 + y), nose)[:-1]             # Under the nose
    return filled(points)


def icon_propeller():
    # Three solid blades and a spinner, from the front
    shapes = filled(disc(12, 12, 3.4, 20))
    for i in range(3):
        angle = math.radians(-90 + 120 * i)
        c, s = math.cos(angle), math.sin(angle)
        outline_a, outline_b = [], []
        n = 12
        for j in range(n + 1):
            v = j / n
            r = 2.5 + 8.5 * v
            w = 2.6 * math.sin(math.pi * (0.08 + 0.92 * v)) ** 0.6
            # The leading edge bulges more than the trailing edge
            outline_a.append((12 + r * c - w * 1.2 * s, 12 + r * s + w * 1.2 * c))
            outline_b.append((12 + r * c + w * 0.5 * s, 12 + r * s - w * 0.5 * c))
        shapes += filled(outline_a + list(reversed(outline_b)))
    return shapes


def icon_jet():
    # A nacelle from the side: the intake, the body narrowing to the nozzle, and the exhaust
    shapes = line(ellipse_points(4.5, 12, 2.2, 7, 40), closed=True)
    shapes += line([(4.5, 5), (16.5, 8), (16.5, 16), (4.5, 19)])
    shapes += line([(19.5, 12), (22, 12)])
    return shapes


def icon_wheel():
    # A wheel on its leg
    shapes = line(ellipse_points(14, 15, 7, 7, 40), closed=True)
    shapes += filled(disc(14, 15, 2.2, 16))
    shapes += line([(14, 15), (8, 2)])
    return shapes


def icon_shape():
    # A box, seen from above a corner
    top, upper_right, lower_right = (12, 2.5), (20.5, 7.25), (20.5, 16.75)
    bottom, lower_left, upper_left = (12, 21.5), (3.5, 16.75), (3.5, 7.25)
    centre = (12, 12)
    shapes = line([top, upper_right, lower_right, bottom, lower_left, upper_left], closed=True)
    shapes += line([upper_left, centre, upper_right])
    shapes += line([centre, bottom])
    return shapes


def icon_crash_shape():
    # A jagged burst, for where a crash is detected
    points = []
    n = 8
    for i in range(2 * n):
        angle = math.pi * i / n - math.pi / 2 + 0.2
        if i % 2 == 0:
            r = 10.0 if (i // 2) % 2 == 0 else 8.0
        else:
            r = 4.6
        points.append((12 + r * math.cos(angle), 12 + r * math.sin(angle)))
    return line(points, closed=True)


def icon_gyro():
    # A spinning disc on an axle, inside its frame
    shapes = line(ellipse_points(12, 12, 8, 8, 48), closed=True)
    shapes += line([(12, 2), (12, 22)])
    shapes += filled(ellipse_points(12, 12, 7.0, 2.8, 32))
    return shapes


def icon_accelerometer():
    # A weight on a spring, fixed to a wall
    shapes = line([(3, 5), (3, 19)])
    shapes += line([(3, 12), (4.6, 9), (6.6, 15), (8.6, 9), (10.6, 15), (12.5, 12)])
    shapes += line([(13, 7), (21, 7), (21, 17), (13, 17)], closed=True)
    return shapes


# The order sets the codepoints, so add new icons at the end
ICONS = [
    ("WING", icon_wing, "A Wing (any lifting surface): a section through it"),
    ("CONTROL_SURFACE", icon_control_surface, "A ControlSurface: a section with its moving part turned down"),
    ("FUSELAGE", icon_fuselage, "A Fuselage: from the side, with its fin"),
    ("PROPELLER", icon_propeller, "A PropellerEngine: a propeller from the front"),
    ("JET", icon_jet, "A JetEngine: a nacelle from the side"),
    ("WHEEL", icon_wheel, "A Wheel: a wheel on its leg"),
    ("SHAPE", icon_shape, "A Shape: a box"),
    ("CRASH_SHAPE", icon_crash_shape, "A CrashShape: a burst"),
    ("GYRO", icon_gyro, "A Gyro: a spinning disc in its frame"),
    ("ACCELEROMETER", icon_accelerometer, "An Accelerometer: a weight on a spring"),
]


# ---------------------------------------------------------------------------------------------------------------------
# The font

def to_font(point):
    x, y = point
    return (round((x - 1) * GRID_SCALE), round((23 - y) * GRID_SCALE))


def signed_area(points):
    return 0.5 * sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(points, points[1:] + points[:1]))


def draw_glyph(shapes):
    pen = TTGlyphPen(None)
    for shape in shapes:
        points = [to_font(p) for p in shape]
        # TrueType fills clockwise outlines, so every shape goes clockwise and overlaps add up
        if signed_area(points) > 0:
            points.reverse()
        pen.moveTo(points[0])
        for p in points[1:]:
            pen.lineTo(p)
        pen.closePath()
    return pen.glyph()


def build_font():
    names = [".notdef"] + ["icon_" + name.lower() for name, _, _ in ICONS]
    fb = FontBuilder(UNITS_PER_EM, isTTF=True)
    fb.setupGlyphOrder(names)
    fb.setupCharacterMap({FIRST_CODEPOINT + i: "icon_" + name.lower() for i, (name, _, _) in enumerate(ICONS)})
    glyphs = {".notdef": TTGlyphPen(None).glyph()}
    for name, make, _ in ICONS:
        glyphs["icon_" + name.lower()] = draw_glyph(make())
    fb.setupGlyf(glyphs)
    fb.setupHorizontalMetrics({name: (UNITS_PER_EM, glyphs[name].xMin if hasattr(glyphs[name], "xMin") else 0)
                               for name in names})
    fb.setupHorizontalHeader(ascent=UNITS_PER_EM, descent=0)
    fb.setupNameTable({"familyName": "AeroEditor Part Icons", "styleName": "Regular"})
    fb.setupOS2(sTypoAscender=UNITS_PER_EM, sTypoDescender=0, sTypoLineGap=0, usWinAscent=UNITS_PER_EM,
                usWinDescent=0)
    fb.setupPost()
    fb.save(FONT_FILE)


def utf8(codepoint):
    return "".join("\\x%02x" % b for b in chr(codepoint).encode("utf-8"))


def write_header():
    lines = [
        "#ifndef PART_ICONS_H",
        "#define PART_ICONS_H",
        "",
        "// Icons for the parts of an aeroplane, drawn for AeroEditor (resources/AeroEditor/PartIcons.ttf), and merged",
        "// into the editor's fonts like those in Icons.h. Made by resources/make_part_icons.py, so change",
        "// that rather than this.",
        "",
        "#define PART_ICON_FIRST_CODEPOINT 0x%x" % FIRST_CODEPOINT,
        "#define PART_ICON_LAST_CODEPOINT 0x%x" % (FIRST_CODEPOINT + len(ICONS) - 1),
        "",
    ]
    for i, (name, _, what) in enumerate(ICONS):
        lines.append('#define ICON_PART_%-16s "%s" // %s' % (name, utf8(FIRST_CODEPOINT + i), what))
    lines += ["", "#endif", ""]
    with open(HEADER_FILE, "w", newline="\r\n") as f:
        f.write("\n".join(lines))


def write_preview(path):
    from PIL import Image, ImageDraw, ImageFont
    sizes = [15, 30, 60]
    fonts = [ImageFont.truetype(FONT_FILE, s) for s in sizes]
    label_font = ImageFont.truetype("arial.ttf", 14) if os.name == "nt" else ImageFont.load_default()
    row = 72
    image = Image.new("RGB", (420, row * len(ICONS) + 10), (236, 239, 244))
    draw = ImageDraw.Draw(image)
    for i, (name, _, _) in enumerate(ICONS):
        y = 8 + i * row
        x = 10
        for font, size in zip(fonts, sizes):
            draw.text((x, y + (60 - size) / 2), chr(FIRST_CODEPOINT + i), font=font, fill=(40, 44, 52))
            x += size + 20
        draw.text((x + 10, y + 22), name.replace("_", " ").title(), font=label_font, fill=(40, 44, 52))
    image.save(path)


if __name__ == "__main__":
    build_font()
    write_header()
    if "--preview" in sys.argv:
        write_preview(sys.argv[sys.argv.index("--preview") + 1])
    print("Made %s with %d icons" % (FONT_FILE, len(ICONS)))
