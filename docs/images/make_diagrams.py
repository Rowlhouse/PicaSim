"""Makes the diagrams used in docs/AeroplaneXML.md.

Usage:
    python docs/images/make_diagrams.py

Writes these SVG files next to this script:
    axes.svg                  the axes and the direction of positive rotation
    wing-geometry.svg         how a Wing's position, extents, mirror and rotation work
    aerofoil-close-up.svg     lift and drag of the RG15 section near the stall
    aerofoil-full-range.svg   lift and drag of the RG15 section at all angles of attack

The lift and drag are worked out in the same way as AerofoilDefinition.cpp (for a section without
Data elements, with no control deflection and at the reference Reynolds number), so rerun this if that
code changes. Only the Python standard library is needed.
"""

import math
from pathlib import Path

HERE = Path(__file__).resolve().parent

# The RG15 section, from data/SystemData/Aerofoils/SemiSymmetric/RG15.xml
RG15 = dict(
    CL0=0.2, CLPerDeg=0.1,
    positiveAttachedAngle=8.0, positiveStallRange=10.0,
    negativeAttachedAngle=-6.5, negativeStallRange=-8.0,
    dragBucketFactor=0.1, dragBucketLowerAngle=-2.0, dragBucketUpperAngle=6.0,
    CDFlying=0.01,
)
WING_AR = 8.0
WING_SPAN_EFFICIENCY = 0.9


# ------------------------------------------------------------------------------------------------
# The aerofoil model, following AerofoilDefinition.cpp
# ------------------------------------------------------------------------------------------------

def smooth_step(t):
    if t > 1.0:
        return 1.0
    if t < 0.0:
        return 0.0
    return 3.0 * t * t - 2.0 * t * t * t


class Aerofoil:
    NUM_GRAPH_POINTS = 512

    def __init__(self, p):
        self.p = p
        pts = []  # (angle in radians, CL, flying, turbulent drag)

        def add(angle_deg, cl, flying, drag):
            pts.append((math.radians(angle_deg), cl, flying, drag))

        def add_stall_region(n, start, angle_range):
            for i in range(n):
                frac = i / (n - 1.0)
                angle = start + frac * angle_range
                flying = 0.5 + 0.5 * math.cos(frac * math.pi)
                drag = p["dragBucketFactor"] + (1.0 - p["dragBucketFactor"]) * (1.0 - flying)
                add(angle, p["CL0"] + p["CLPerDeg"] * angle, flying, drag)

        def add_mid_range(n, start, end):
            lower, upper = p["dragBucketLowerAngle"], p["dragBucketUpperAngle"]
            mid_bucket = 0.5 * (lower + upper)
            half_width = 0.5 * (upper - lower)
            transition = 0.2 * (upper - lower)
            for i in range(1, n - 1):
                frac = i / (n - 1.0)
                angle = start + frac * (end - start)
                t = (abs(angle - mid_bucket) - half_width) / transition
                add(angle, p["CL0"] + p["CLPerDeg"] * angle, 1.0, smooth_step(t) * p["dragBucketFactor"])

        n = 32
        cl0_rev = -p["CL0"] * 0.25
        add(160.0, -0.1, 0.0, 1.0)
        add(170.0, cl0_rev - 1.0, -1.0, 1.0)
        add(-180.0, cl0_rev, -1.0, 1.0)
        add(-170.0, cl0_rev + 1.0, -1.0, 1.0)
        add(-160.0, 0.1, 0.0, 1.0)
        add(-90.0, 0.0, 0.0, 1.0)
        add_stall_region(n, p["negativeAttachedAngle"], p["negativeStallRange"])
        add_mid_range(n, p["negativeAttachedAngle"], p["positiveAttachedAngle"])
        add_stall_region(n, p["positiveAttachedAngle"], p["positiveStallRange"])
        add(90.0, 0.0, 0.0, 1.0)
        pts.sort(key=lambda d: d[0])
        self.points = pts

        self.graph = [self._interpolate(i * 2.0 * math.pi / self.NUM_GRAPH_POINTS)
                      for i in range(self.NUM_GRAPH_POINTS)]

    def _interpolate(self, angle):
        if angle > math.pi:
            angle -= 2.0 * math.pi
        elif angle < -math.pi:
            angle += 2.0 * math.pi
        pts = self.points
        for i, d0 in enumerate(pts):
            if d0[0] <= angle:
                d1 = pts[(i + 1) % len(pts)]
                angle1 = d1[0] + (2.0 * math.pi if i == len(pts) - 1 else 0.0)
                if angle1 >= angle:
                    frac = (angle - d0[0]) / (angle1 - d0[0])
                    return (frac * d1[1] + (1 - frac) * d0[1],
                            frac * d1[2] + (1 - frac) * d0[2],
                            min(max(frac * d1[3] + (1 - frac) * d0[3], 0.0), 1.0))
        raise ValueError("angle out of range")

    def graph_data(self, alpha, ar):
        """GetGraphData: the section data, stretched for the aspect ratio."""
        cl_slope = 0.1 * 180.0 / math.pi
        cl_scale = 1.0 / (1.0 + cl_slope / (math.pi * ar))
        aoa_scale = min(max(cl_scale, 0.3), 1.0)
        cl_scale /= aoa_scale
        eff = alpha
        if eff < -0.5 * math.pi:
            eff += 2.0 * math.pi
        elif eff > 1.5 * math.pi:
            eff -= 2.0 * math.pi
        if eff < 0.5 * math.pi:
            eff *= aoa_scale
        else:
            eff = math.pi + (eff - math.pi) * aoa_scale
        eff += 8.0 * math.pi
        n = self.NUM_GRAPH_POINTS
        delta = 2.0 * math.pi / n
        i = int(eff / delta)
        fi = (eff - i * delta) / delta
        d0, d1 = self.graph[i % n], self.graph[(i + 1) % n]
        cl = (fi * d1[0] + (1 - fi) * d0[0]) * cl_scale
        flying = fi * d1[1] + (1 - fi) * d0[1]
        drag = fi * d1[2] + (1 - fi) * d0[2]
        return cl, flying, drag

    def coefficients(self, alpha_deg, ar, efficiency):
        """GetFlightData with no control: returns CL and CD."""
        alpha = math.radians(alpha_deg)
        cl, flying, turbulent = self.graph_data(alpha, ar)
        f = abs(flying)
        cl_45 = 1.1 / (1.0 + 1.0 / ar)
        cl = f * cl + (1.0 - f) * cl_45 * math.sin(2.0 * alpha)
        ar_c = ar if ar > 1.0 else 1.0 / ar
        cd_stalled = 2.0 - 0.82 * (1.0 - math.exp(-17.0 / ar_c))
        stalled_cd = 0.1 + (cd_stalled - 0.1) * abs(math.sin(alpha))
        cd_induced = f * cl * cl / (math.pi * ar * efficiency)
        cd_form = (1.0 - turbulent) * self.p["CDFlying"] + turbulent * stalled_cd
        return cl, cd_form + cd_induced


# ------------------------------------------------------------------------------------------------
# A small SVG plotter
# ------------------------------------------------------------------------------------------------

FONT = "font-family='Helvetica, Arial, sans-serif'"
INK = "#222"
GRID = "#e4e4e4"
AXIS = "#888"
SECTION_COLOUR = "#2465d6"
WING_COLOUR = "#e07b1f"
NOTE = "#555"
SHADE_STALL = "#fbe3e3"
SHADE_BUCKET = "#dff3df"


def fmt(v):
    s = ("%.2f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s.replace("-", "−")


class Panel:
    def __init__(self, x, y, w, h, xr, yr, clip_id):
        self.x, self.y, self.w, self.h = x, y, w, h
        self.xmin, self.xmax = xr
        self.ymin, self.ymax = yr
        self.clip_id = clip_id
        self.out = []

    def X(self, v):
        return self.x + (v - self.xmin) / (self.xmax - self.xmin) * self.w

    def Y(self, v):
        return self.y + self.h - (v - self.ymin) / (self.ymax - self.ymin) * self.h

    def frame(self, xticks, yticks, ylabel, xlabels=True, xlabel=None):
        o = self.out
        o.append("<clipPath id='%s'><rect x='%.1f' y='%.1f' width='%.1f' height='%.1f'/></clipPath>"
                 % (self.clip_id, self.x, self.y, self.w, self.h))
        for v in xticks:
            o.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s'/>"
                     % (self.X(v), self.y, self.X(v), self.y + self.h, GRID))
            if xlabels:
                o.append("<text x='%.1f' y='%.1f' text-anchor='middle' font-size='12' fill='%s' %s>%s</text>"
                         % (self.X(v), self.y + self.h + 16, INK, FONT, fmt(v)))
        for v in yticks:
            o.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s'/>"
                     % (self.x, self.Y(v), self.x + self.w, self.Y(v), GRID))
            o.append("<text x='%.1f' y='%.1f' text-anchor='end' font-size='12' fill='%s' %s>%s</text>"
                     % (self.x - 6, self.Y(v) + 4, INK, FONT, fmt(v)))
        if self.xmin < 0 < self.xmax:
            o.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s'/>"
                     % (self.X(0), self.y, self.X(0), self.y + self.h, AXIS))
        if self.ymin < 0 < self.ymax:
            o.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s'/>"
                     % (self.x, self.Y(0), self.x + self.w, self.Y(0), AXIS))
        o.append("<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' fill='none' stroke='%s'/>"
                 % (self.x, self.y, self.w, self.h, AXIS))
        o.append("<text x='%.1f' y='%.1f' text-anchor='middle' font-size='13' font-weight='bold' fill='%s' %s "
                 "transform='rotate(-90 %.1f %.1f)'>%s</text>"
                 % (self.x - 44, self.y + self.h / 2, INK, FONT, self.x - 44, self.y + self.h / 2, ylabel))
        if xlabel:
            o.append("<text x='%.1f' y='%.1f' text-anchor='middle' font-size='13' fill='%s' %s>%s</text>"
                     % (self.x + self.w / 2, self.y + self.h + 36, INK, FONT, xlabel))

    def shade_x(self, x0, x1, colour):
        self.out.append("<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' fill='%s'/>"
                        % (self.X(x0), self.y, self.X(x1) - self.X(x0), self.h, colour))

    def vline(self, x, colour=NOTE, dash="4 3"):
        self.out.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s' stroke-dasharray='%s'/>"
                        % (self.X(x), self.y, self.X(x), self.y + self.h, colour, dash))

    def hline(self, y, x0, x1, colour=NOTE, dash="4 3"):
        self.out.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s' stroke-dasharray='%s'/>"
                        % (self.X(x0), self.Y(y), self.X(x1), self.Y(y), colour, dash))

    def curve(self, xs, ys, colour, dash=None, width=2.2):
        pts = " ".join("%.1f,%.1f" % (self.X(x), self.Y(y)) for x, y in zip(xs, ys))
        self.out.append("<polyline points='%s' fill='none' stroke='%s' stroke-width='%.1f'%s "
                        "stroke-linejoin='round' clip-path='url(#%s)'/>"
                        % (pts, colour, width, " stroke-dasharray='%s'" % dash if dash else "", self.clip_id))

    def dot(self, x, y, colour=INK):
        self.out.append("<circle cx='%.1f' cy='%.1f' r='3.5' fill='%s'/>" % (self.X(x), self.Y(y), colour))

    def text(self, x, y, s, anchor="start", size=12, colour=NOTE, dx=0, dy=0, bold=False):
        self.out.append("<text x='%.1f' y='%.1f' text-anchor='%s' font-size='%d' fill='%s' %s%s>%s</text>"
                        % (self.X(x) + dx, self.Y(y) + dy, anchor, size, colour, FONT,
                           " font-weight='bold'" if bold else "", s))

    def arrow(self, x0, y0, x1, y1, colour=NOTE):
        """An annotation arrow from (x0, y0) to (x1, y1), in data coordinates."""
        ax0, ay0, ax1, ay1 = self.X(x0), self.Y(y0), self.X(x1), self.Y(y1)
        a = math.atan2(ay1 - ay0, ax1 - ax0)
        h1 = (ax1 - 7 * math.cos(a - 0.4), ay1 - 7 * math.sin(a - 0.4))
        h2 = (ax1 - 7 * math.cos(a + 0.4), ay1 - 7 * math.sin(a + 0.4))
        self.out.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s'/>" % (ax0, ay0, ax1, ay1, colour))
        self.out.append("<polygon points='%.1f,%.1f %.1f,%.1f %.1f,%.1f' fill='%s'/>"
                        % (ax1, ay1, h1[0], h1[1], h2[0], h2[1], colour))


def legend(out, x, y):
    out.append("<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='%s' stroke-width='2.2'/>"
               % (x, y, x + 28, y, SECTION_COLOUR))
    out.append("<text x='%d' y='%d' font-size='12' fill='%s' %s>The RG15 section, as given in its file</text>"
               % (x + 34, y + 4, INK, FONT))
    x2 = x + 290
    out.append("<line x1='%d' y1='%d' x2='%d' y2='%d' stroke='%s' stroke-width='2.2' stroke-dasharray='7 4'/>"
               % (x2, y, x2 + 28, y, WING_COLOUR))
    out.append("<text x='%d' y='%d' font-size='12' fill='%s' %s>On a wing with aspect ratio %g</text>"
               % (x2 + 34, y + 4, INK, FONT, WING_AR))


def write_svg(name, width, height, title, body):
    svg = ["<svg xmlns='http://www.w3.org/2000/svg' width='%d' height='%d' viewBox='0 0 %d %d'>"
           % (width, height, width, height),
           "<rect width='100%' height='100%' fill='white'/>",
           "<text x='20' y='26' font-size='15' font-weight='bold' fill='%s' %s>%s</text>" % (INK, FONT, title)]
    svg += body
    svg.append("</svg>")
    (HERE / name).write_text("\n".join(svg) + "\n", encoding="utf-8", newline="\n")
    print("Wrote", HERE / name)


def sample(aerofoil, a0, a1, step, ar):
    xs = [a0 + i * step for i in range(int(round((a1 - a0) / step)) + 1)]
    cls, cds = zip(*(aerofoil.coefficients(a, ar, WING_SPAN_EFFICIENCY) for a in xs))
    return xs, cls, cds


# ------------------------------------------------------------------------------------------------
# The two graphs
# ------------------------------------------------------------------------------------------------

def close_up(aerofoil):
    p = aerofoil.p
    a0, a1 = -25.0, 25.0
    step = 0.1
    xs, cl_s, cd_s = sample(aerofoil, a0, a1, step, math.inf)
    _, cl_w, cd_w = sample(aerofoil, a0, a1, step, WING_AR)

    left, width = 80, 640
    cl = Panel(left, 70, width, 300, (a0, a1), (-1.0, 1.4), "clip-cl")
    cd = Panel(left, 400, width, 220, (a0, a1), (0.0, 0.3), "clip-cd")
    xticks = list(range(-25, 26, 5))

    neg_att, pos_att = p["negativeAttachedAngle"], p["positiveAttachedAngle"]
    neg_end, pos_end = neg_att + p["negativeStallRange"], pos_att + p["positiveStallRange"]

    for panel in (cl, cd):
        panel.shade_x(neg_end, neg_att, SHADE_STALL)
        panel.shade_x(pos_att, pos_end, SHADE_STALL)
    cd.shade_x(p["dragBucketLowerAngle"], p["dragBucketUpperAngle"], SHADE_BUCKET)

    cl.frame(xticks, [-1.0, -0.5, 0.0, 0.5, 1.0], "CL", xlabels=False)
    cd.frame(xticks, [0.0, 0.1, 0.2, 0.3], "CD", xlabel="Angle of attack (degrees)")

    for panel in (cl, cd):
        for a in (neg_end, neg_att, pos_att, pos_end):
            panel.vline(a)

    cl.curve(xs, cl_w, WING_COLOUR, dash="7 4")
    cl.curve(xs, cl_s, SECTION_COLOUR)
    cd.curve(xs, cd_w, WING_COLOUR, dash="7 4")
    cd.curve(xs, cd_s, SECTION_COLOUR)

    # Lift annotations
    cl.dot(0, p["CL0"], SECTION_COLOUR)
    cl.text(0, p["CL0"], "CL0", dx=-8, dy=-8, anchor="end", colour=INK, bold=True)
    cl.text(3.5, 0.2 + 0.1 * 3.5, "slope = CLPerDeg", dx=8, dy=16, colour=INK)
    cl.text(pos_att, 1.33, "positiveAttachedAngle", anchor="end", dx=-4, size=11)
    cl.text(pos_end, 1.33, "+ positiveStallRange", anchor="start", dx=4, size=11)
    cl.text(neg_att, -0.93, "negativeAttachedAngle", anchor="start", dx=4, size=11)
    cl.text(neg_end, -0.93, "+ negativeStallRange", anchor="end", dx=-4, size=11)
    cl.text((pos_att + pos_end) / 2, -0.55, "stall", anchor="middle", size=11)
    cl.text((neg_att + neg_end) / 2, 0.75, "stall", anchor="middle", size=11)
    cl.text(21.5, 0.35, "stalled lift", anchor="middle", size=11)
    cl.text(21.5, 0.35, "(flat plate)", anchor="middle", size=11, dy=14)

    # Drag annotations
    cd.arrow(2, 0.075, 2, p["CDFlying"] + 0.003, colour=INK)
    cd.text(2, 0.075, "CDFlying", anchor="middle", dy=-5, colour=INK, bold=True)
    mid_bucket = 0.5 * (p["dragBucketLowerAngle"] + p["dragBucketUpperAngle"])
    cd.text(mid_bucket, 0.285, "drag bucket", anchor="middle", colour=INK, size=11)
    cd.text(mid_bucket, 0.285, "(dragBucketLowerAngle to", anchor="middle", size=11, dy=14)
    cd.text(mid_bucket, 0.285, "dragBucketUpperAngle)", anchor="middle", size=11, dy=28)
    cd.arrow(-18.5, 0.115, -4.8, cd_s[int(round((-4.8 - a0) / step))] + 0.004)
    cd.text(-19.3, 0.16, "outside the bucket,", anchor="middle", dy=-20, size=11)
    cd.text(-19.3, 0.16, "dragBucketFactor × the", anchor="middle", dy=-7, size=11)
    cd.text(-19.3, 0.16, "stalled drag is added", anchor="middle", dy=6, size=11)
    cd.arrow(11.5, 0.135, 4.5, cd_w[int(round((4.5 - a0) / step))] + 0.004, colour=WING_COLOUR)
    cd.text(11.5, 0.135, "induced drag", anchor="middle", dy=-5, size=11, colour=WING_COLOUR)

    body = cl.out + cd.out
    legend(body, left, 50)
    write_svg("aerofoil-close-up.svg", 760, 670,
              "RG15 lift and drag, close up (stall regions shaded)", body)


def full_range(aerofoil):
    a0, a1 = -180.0, 180.0
    xs, cl_s, cd_s = sample(aerofoil, a0, a1, 0.5, math.inf)
    _, cl_w, cd_w = sample(aerofoil, a0, a1, 0.5, WING_AR)

    left, width = 80, 640
    cl = Panel(left, 70, width, 260, (a0, a1), (-1.4, 1.4), "clip-cl")
    cd = Panel(left, 360, width, 220, (a0, a1), (0.0, 2.2), "clip-cd")
    xticks = list(range(-180, 181, 30))

    cl.frame(xticks, [-1.0, -0.5, 0.0, 0.5, 1.0], "CL", xlabels=False)
    cd.frame(xticks, [0.0, 0.5, 1.0, 1.5, 2.0], "CD", xlabel="Angle of attack (degrees)")

    cl.curve(xs, cl_w, WING_COLOUR, dash="7 4")
    cl.curve(xs, cl_s, SECTION_COLOUR)
    cd.curve(xs, cd_w, WING_COLOUR, dash="7 4")
    cd.curve(xs, cd_s, SECTION_COLOUR)

    cl.text(0, -1.2, "normal flight", anchor="middle", colour=INK, size=11)
    cl.text(0, -1.2, "(see the close up)", anchor="middle", size=11, dy=14)
    for a in (-90, 90):
        cl.text(a, -1.2, "stalled, like a flat plate", anchor="middle", size=11)
    cl.text(-163, 1.22, "flying", anchor="middle", size=11, colour=INK)
    cl.text(-163, 1.22, "backwards", anchor="middle", size=11, colour=INK, dy=14)
    cl.text(163, 1.22, "flying", anchor="middle", size=11, colour=INK)
    cl.text(163, 1.22, "backwards", anchor="middle", size=11, colour=INK, dy=14)

    cd.text(90, 2.0, "air hitting the surface face on", anchor="middle", size=11, dy=-6)
    cd.text(-90, 2.0, "air hitting the surface face on", anchor="middle", size=11, dy=-6)
    cd.arrow(-40, 0.2, -2, 0.03, colour=INK)
    cd.text(-40, 0.2, "CDFlying", anchor="end", size=11, colour=INK, dx=-4, dy=4)

    body = cl.out + cd.out
    legend(body, left, 50)
    write_svg("aerofoil-full-range.svg", 760, 630, "RG15 lift and drag, all angles of attack", body)


# ------------------------------------------------------------------------------------------------
# The axes
# ------------------------------------------------------------------------------------------------

X_COLOUR = "#d23b3b"
Y_COLOUR = "#2e9b4a"
Z_COLOUR = "#2465d6"
PLANE_FILL = "#eef1f5"
PLANE_EDGE = "#7a8594"


def add(a, b):
    return tuple(i + j for i, j in zip(a, b))


def mul(a, k):
    return tuple(i * k for i in a)


class View3D:
    """An oblique view from in front of the aeroplane, to its left and above."""
    UX = (0.92, 0.30)   # x, forwards
    UY = (-0.62, 0.42)  # y, left (towards the viewer)
    UZ = (0.0, -1.0)    # z, up

    def __init__(self, ox, oy, scale):
        self.ox, self.oy, self.scale = ox, oy, scale

    def __call__(self, p):
        x, y, z = p
        return (self.ox + self.scale * (x * self.UX[0] + y * self.UY[0] + z * self.UZ[0]),
                self.oy + self.scale * (x * self.UX[1] + y * self.UY[1] + z * self.UZ[1]))


def polygon(out, view, pts, fill=PLANE_FILL, edge=PLANE_EDGE, opacity=1.0):
    s = " ".join("%.1f,%.1f" % view(p) for p in pts)
    out.append("<polygon points='%s' fill='%s' fill-opacity='%.2f' stroke='%s' stroke-width='1.3' "
               "stroke-linejoin='round'/>" % (s, fill, opacity, edge))


def arrow_2d(out, p0, p1, colour, width=2.5, head=10):
    a = math.atan2(p1[1] - p0[1], p1[0] - p0[0])
    base = (p1[0] - head * 0.8 * math.cos(a), p1[1] - head * 0.8 * math.sin(a))
    h1 = (p1[0] - head * math.cos(a - 0.4), p1[1] - head * math.sin(a - 0.4))
    h2 = (p1[0] - head * math.cos(a + 0.4), p1[1] - head * math.sin(a + 0.4))
    out.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s' stroke-width='%.1f'/>"
               % (p0[0], p0[1], base[0], base[1], colour, width))
    out.append("<polygon points='%.1f,%.1f %.1f,%.1f %.1f,%.1f' fill='%s'/>"
               % (p1[0], p1[1], h1[0], h1[1], h2[0], h2[1], colour))


def rotation_arc(out, view, centre, b, c, radius, colour):
    """An arc for positive rotation about b x c, drawn around centre."""
    pts = []
    for i in range(41):
        t = math.radians(30 + 270 * i / 40)
        pts.append(view(add(centre, add(mul(b, radius * math.cos(t)), mul(c, radius * math.sin(t))))))
    out.append("<polyline points='%s' fill='none' stroke='%s' stroke-width='2'/>"
               % (" ".join("%.1f,%.1f" % q for q in pts[:-1]), colour))
    arrow_2d(out, pts[-3], pts[-1], colour, width=2, head=11)


def label(out, x, y, lines, colour=INK, anchor="start", size=13):
    for i, (text, bold) in enumerate(lines):
        out.append("<text x='%.1f' y='%.1f' text-anchor='%s' font-size='%d' fill='%s' %s%s>%s</text>"
                   % (x, y + i * (size + 4), anchor, size, colour, FONT, " font-weight='bold'" if bold else "",
                      text))


def axes_diagram():
    view = View3D(330, 265, 175)
    out = []

    # A simple aeroplane, drawn from the back to the front. The viewer is on the left (+y), so the
    # right half of the tailplane is behind the fin and the left half is in front of it.
    polygon(out, view, [(-1.0, -0.32, 0.0), (-0.86, -0.32, 0.0), (-0.86, 0.0, 0.0), (-1.0, 0.0, 0.0)])
    polygon(out, view, [(-1.0, 0.0, 0.0), (-0.84, 0.0, 0.0), (-0.9, 0.0, 0.3), (-1.0, 0.0, 0.3)])  # fin
    polygon(out, view, [(-1.0, 0.0, 0.0), (-0.86, 0.0, 0.0), (-0.86, 0.32, 0.0), (-1.0, 0.32, 0.0)])
    polygon(out, view, [(-0.12, -1.0, 0.0), (0.14, -1.0, 0.0), (0.14, 1.0, 0.0), (-0.12, 1.0, 0.0)],
            opacity=0.92)
    polygon(out, view, [(-1.02, 0.0, 0.02), (0.42, 0.0, 0.03), (0.5, 0.0, 0.0), (0.42, 0.0, -0.05),
                        (-1.02, 0.0, -0.01)], fill="#dde2ea")

    origin = view((0, 0, 0))
    out.append("<circle cx='%.1f' cy='%.1f' r='3.5' fill='%s'/>" % (origin[0], origin[1], INK))

    # The axes
    axes = [((1, 0, 0), 1.2, X_COLOUR), ((0, 1, 0), 1.45, Y_COLOUR), ((0, 0, 1), 0.85, Z_COLOUR)]
    for axis, length, colour in axes:
        arrow_2d(out, origin, view(mul(axis, length)), colour, width=2.8, head=13)

    # Positive rotation about each axis, by the right-hand rule
    rotation_arc(out, view, (1.05, 0, 0), (0, 1, 0), (0, 0, 1), 0.17, X_COLOUR)
    rotation_arc(out, view, (0, 1.28, 0), (0, 0, 1), (1, 0, 0), 0.17, Y_COLOUR)
    rotation_arc(out, view, (0, 0, 0.7), (1, 0, 0), (0, 1, 0), 0.17, Z_COLOUR)

    xt, yt, zt = view((1.2, 0, 0)), view((0, 1.45, 0)), view((0, 0, 0.85))
    label(out, xt[0] + 14, xt[1] + 4, [("x is forwards", True),
                                       ("Positive rotation about x", False),
                                       ("lifts the left wing (roll)", False)], X_COLOUR)
    label(out, yt[0] - 12, yt[1] + 50, [("y is to the left", True),
                                        ("Positive rotation about y", False),
                                        ("lowers the nose (pitch)", False)], Y_COLOUR, anchor="middle")
    label(out, zt[0] + 42, zt[1] - 8, [("z is up", True),
                                       ("Positive rotation about z", False),
                                       ("turns the nose left (yaw)", False)], Z_COLOUR)

    lw = view((0.14, 1.0, 0.0))
    label(out, lw[0] + 16, lw[1] + 12, [("left wing", False)], NOTE, size=12)
    nose = view((0.5, 0.0, 0.0))
    label(out, nose[0] + 6, nose[1] - 10, [("nose", False)], NOTE, size=12)

    label(out, 20, 505, [("The origin can be anywhere, but is usually near the wing root. "
                          "The curved arrows show positive rotation (the right-hand rule).", False)],
          NOTE, size=12)
    write_svg("axes.svg", 760, 520, "Axes and positive rotation", out)


# ------------------------------------------------------------------------------------------------
# Wing geometry
# ------------------------------------------------------------------------------------------------

LEFT_FILL = "#d9e6fb"
RIGHT_FILL = "#fbe9d6"


def line(out, p0, p1, colour=INK, width=1.3, dash=None):
    out.append("<line x1='%.1f' y1='%.1f' x2='%.1f' y2='%.1f' stroke='%s' stroke-width='%.1f'%s/>"
               % (p0[0], p0[1], p1[0], p1[1], colour, width, " stroke-dasharray='%s'" % dash if dash else ""))


def dimension(out, p0, p1, colour=INK):
    """A measurement line with arrowheads at both ends."""
    mid = ((p0[0] + p1[0]) / 2, (p0[1] + p1[1]) / 2)
    arrow_2d(out, mid, p0, colour, width=1.3, head=8)
    arrow_2d(out, mid, p1, colour, width=1.3, head=8)


def rect(out, x0, y0, x1, y1, fill, edge=PLANE_EDGE):
    out.append("<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' fill='%s' stroke='%s' stroke-width='1.3'/>"
               % (min(x0, x1), min(y0, y1), abs(x1 - x0), abs(y1 - y0), fill, edge))


def poly(out, pts, fill, edge=PLANE_EDGE):
    out.append("<polygon points='%s' fill='%s' stroke='%s' stroke-width='1.3' stroke-linejoin='round'/>"
               % (" ".join("%.1f,%.1f" % q for q in pts), fill, edge))


def angle_mark(out, centre, radius, a0, a1, text, text_pos):
    """An arc between two screen angles in degrees (clockwise from the right), with a label."""
    pts = []
    for i in range(16):
        a = math.radians(a0 + (a1 - a0) * i / 15)
        pts.append((centre[0] + radius * math.cos(a), centre[1] + radius * math.sin(a)))
    out.append("<polyline points='%s' fill='none' stroke='%s' stroke-width='1.3'/>"
               % (" ".join("%.1f,%.1f" % q for q in pts), INK))
    label(out, text_pos[0], text_pos[1], [(text, False)], INK, size=12)


def wing_diagram():
    out = []
    scale = 180.0
    cx, cy = 235.0, 215.0

    def top(x, y):
        """Top view: forwards is up the page and left is to the left."""
        return (cx - y * scale, cy - x * scale)

    chord, span = 0.25, 0.8
    # Fuselage, then the wings
    poly(out, [top(0.5, 0), top(0.4, 0.05), top(-0.9, 0.03), top(-0.9, -0.03), top(0.4, -0.05)], "#dde2ea")
    a, b = top(chord / 2, 0), top(-chord / 2, span)
    rect(out, a[0], a[1], b[0], b[1], LEFT_FILL)
    a, b = top(chord / 2, 0), top(-chord / 2, -span)
    rect(out, a[0], a[1], b[0], b[1], RIGHT_FILL)
    line(out, top(0.55, 0), top(-0.95, 0), AXIS, 1, "4 3")

    label(out, top(0, span / 2)[0], top(0, 0)[1] + 4, [('name="Left"', True)], INK, "middle", 12)
    label(out, top(0, -span / 2)[0], top(0, 0)[1] - 12,
          [('name="Right"', True), ('copy="Left"', False), ('mirror="1"', False)], INK, "middle", 12)

    # The position, at the middle of the chord at the root
    pos = top(0, 0)
    out.append("<circle cx='%.1f' cy='%.1f' r='5' fill='%s'/>" % (pos[0], pos[1], X_COLOUR))
    arrow_2d(out, (pos[0] - 70, pos[1] + 105), (pos[0] - 6, pos[1] + 7), X_COLOUR, width=1.3, head=8)
    label(out, pos[0] - 75, pos[1] + 120, [("position: the middle of the chord,", True),
                                           ("at one end of the span", False)], X_COLOUR, "middle", 12)

    # extentsY for each side
    y_dim = top(chord / 2 + 0.12, 0)[1]
    dimension(out, (top(0, 0)[0], y_dim), (top(0, span)[0], y_dim), Y_COLOUR)
    label(out, top(0, span * 0.55)[0], y_dim - 26, [("extentsY = 0.8", True), ("(towards +y, left)", False)],
          Y_COLOUR, "middle", 12)
    dimension(out, (top(0, 0)[0], y_dim), (top(0, -span)[0], y_dim), Y_COLOUR)
    label(out, top(0, -span * 0.6)[0], y_dim - 26, [("extentsY becomes -0.8", True), ("(mirror flips it)", False)],
          Y_COLOUR, "middle", 12)
    for yv in (span, 0.0, -span):
        line(out, top(chord / 2, yv), (top(chord / 2, yv)[0], y_dim - 6), AXIS, 1, "3 3")

    # extentsX, the chord
    x_dim = top(0, span + 0.1)[0]
    dimension(out, (x_dim, top(chord / 2, 0)[1]), (x_dim, top(-chord / 2, 0)[1]), Z_COLOUR)
    label(out, x_dim - 6, top(-chord / 2, 0)[1] + 22, [("extentsX", True), ("(chord)", False)],
          Z_COLOUR, "middle", 12)

    # A key to the axes
    k = (40, 420)
    arrow_2d(out, k, (k[0], k[1] - 45), X_COLOUR, width=2, head=9)
    arrow_2d(out, (k[0] + 40, k[1]), (k[0] - 5, k[1]), Y_COLOUR, width=2, head=9)
    label(out, k[0] + 6, k[1] - 38, [("x", True)], X_COLOUR, size=12)
    label(out, k[0] - 3, k[1] + 18, [("y", True)], Y_COLOUR, size=12)
    label(out, k[0] + 50, k[1] - 6, [("Seen from above", False)], NOTE, size=12)

    # Insets showing the effect of rotation
    ix = 520

    def inset_title(y, title, note):
        label(out, ix, y, [(title, True), (note, False)], INK, size=12)

    # Dihedral, seen from behind
    inset_title(70, "rotationX = 10: dihedral", "seen from behind, the left tip rises")
    root = (ix + 175, 145)
    a = math.radians(10)
    tip = (root[0] - 150 * math.cos(a), root[1] - 150 * math.sin(a))
    line(out, root, (root[0] - 160, root[1]), AXIS, 1, "4 3")
    line(out, root, tip, "#5b6b80", 5)
    out.append("<circle cx='%.1f' cy='%.1f' r='9' fill='#dde2ea' stroke='%s'/>"
               % (root[0] + 6, root[1], PLANE_EDGE))
    angle_mark(out, root, 70, 180, 190, "10°", (root[0] - 112, root[1] + 18))

    # Incidence, seen from the right
    inset_title(200, "rotationY = -8: incidence", "seen from the right, the leading edge rises")
    centre = (ix + 95, 272)
    a = math.radians(8)
    half = 75
    along = (math.cos(a), -math.sin(a))   # towards the leading edge, on screen
    up = (-math.sin(a), -math.cos(a))     # the aerofoil's upper side, on screen
    le = (centre[0] + half * along[0], centre[1] + half * along[1])
    te = (centre[0] - half * along[0], centre[1] - half * along[1])
    thick = (centre[0] + 35 * along[0], centre[1] + 35 * along[1])
    line(out, (centre[0] - 90, centre[1]), (centre[0] + 95, centre[1]), AXIS, 1, "4 3")
    poly(out, [le, (thick[0] + 10 * up[0], thick[1] + 10 * up[1]), te,
               (thick[0] - 3 * up[0], thick[1] - 3 * up[1])], LEFT_FILL)
    angle_mark(out, centre, 60, -8, 0, "8°", (centre[0] + 84, centre[1] - 1))
    label(out, centre[0] - 90, centre[1] + 22, [("forwards →", False)], NOTE, size=11)

    # Sweep, seen from above
    inset_title(330, "rotationZ = 10: sweep", "seen from above, the left wing sweeps back")
    root = (ix + 175, 365)
    a = math.radians(10)
    span_dir = (-math.cos(a), math.sin(a))
    back = (math.sin(a), math.cos(a))
    c = 16
    corners = [(root[0], root[1] - c),
               (root[0] + 150 * span_dir[0], root[1] + 150 * span_dir[1] - c),
               (root[0] + 150 * span_dir[0] + 2 * c * back[0], root[1] + 150 * span_dir[1] - c + 2 * c * back[1]),
               (root[0], root[1] + c)]
    poly(out, corners, LEFT_FILL)
    line(out, root, (root[0] - 160, root[1]), AXIS, 1, "4 3")
    angle_mark(out, root, 70, 180, 170, "10°", (root[0] - 112, root[1] + 52))

    write_svg("wing-geometry.svg", 760, 470, "Wing position, extents and rotation", out)


if __name__ == "__main__":
    axes_diagram()
    wing_diagram()
    rg15 = Aerofoil(RG15)
    close_up(rg15)
    full_range(rg15)
