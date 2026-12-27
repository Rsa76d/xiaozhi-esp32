# Original anime-style heroine for Robik (rsa), v2. cairo vector, one PNG per emotion.
import math, os, sys
import cairocffi as cairo

OUT = sys.argv[1] if len(sys.argv) > 1 else "png"
SIZE = int(sys.argv[2]) if len(sys.argv) > 2 else 256
os.makedirs(OUT, exist_ok=True)

SKIN = (1.0, 0.91, 0.85)
SKIN_SH = (0.95, 0.78, 0.74)
LINE = (0.30, 0.30, 0.42)
LASH = (0.12, 0.08, 0.14)
HAIR = (0.86, 0.88, 0.95)
HAIR_D = (0.62, 0.66, 0.80)
HAIR_HI = (1.0, 1.0, 1.0)
IRIS_T = (0.02, 0.06, 0.30)
IRIS_M = (0.05, 0.42, 1.0)
IRIS_B = (0.55, 1.0, 1.0)
BLUSH = (1.0, 0.55, 0.60)
CLIP = (1.0, 0.80, 0.20)
MOUTH = (0.70, 0.22, 0.28)
TEAR = (0.55, 0.80, 1.0)
RED = (0.86, 0.18, 0.22)


def ellipse(cr, x, y, rx, ry):
    cr.save(); cr.translate(x, y); cr.scale(rx, ry); cr.arc(0, 0, 1, 0, 2 * math.pi); cr.restore()


def stroke(cr, w=2.5, c=LINE):
    cr.set_source_rgb(*c); cr.set_line_width(w)
    cr.set_line_cap(cairo.LINE_CAP_ROUND); cr.set_line_join(cairo.LINE_JOIN_ROUND); cr.stroke()


def fill(cr, c, a=1.0, keep=False):
    cr.set_source_rgba(*c, a)
    cr.fill_preserve() if keep else cr.fill()


def star(cr, x, y, r):
    for i in range(10):
        a = -math.pi / 2 + i * math.pi / 5; rr = r if i % 2 == 0 else r * 0.45
        (cr.line_to if i else cr.move_to)(x + rr * math.cos(a), y + rr * math.sin(a))
    cr.close_path()


def heart(cr, x, y, s):
    cr.move_to(x, y + s * 0.35)
    cr.curve_to(x - s * 1.1, y - s * 0.35, x - s * 0.45, y - s * 1.05, x, y - s * 0.45)
    cr.curve_to(x + s * 0.45, y - s * 1.05, x + s * 1.1, y - s * 0.35, x, y + s * 0.35)
    cr.close_path()


# ------------------------------------------------------------------ body / hair
def hair_back(cr):
    cr.move_to(44, 140); cr.curve_to(28, 60, 80, 18, 128, 18)
    cr.curve_to(176, 18, 228, 60, 212, 140)
    cr.curve_to(218, 190, 222, 230, 226, 256); cr.line_to(30, 256)
    cr.curve_to(34, 230, 38, 190, 44, 140); cr.close_path()
    g = cairo.LinearGradient(0, 18, 0, 206)
    g.add_color_stop_rgb(0, *HAIR); g.add_color_stop_rgb(1, HAIR_D[0], HAIR_D[1], HAIR_D[2])
    cr.set_source(g); cr.fill_preserve(); stroke(cr)


def collar(cr):
    cr.rectangle(117, 188, 22, 32); fill(cr, SKIN_SH, keep=True); stroke(cr, 2)
    cr.move_to(40, 256); cr.curve_to(50, 226, 90, 216, 128, 216)
    cr.curve_to(166, 216, 206, 226, 216, 256); cr.close_path()
    fill(cr, (0.12, 0.18, 0.45), keep=True); stroke(cr)
    cr.move_to(96, 256); cr.curve_to(100, 232, 112, 222, 128, 222)
    cr.curve_to(144, 222, 156, 232, 160, 256); cr.close_path()
    fill(cr, (0.96, 0.96, 1.0), keep=True); stroke(cr, 1.6)
    # thin silver chains
    for (dy, sag) in ((10, 26), (18, 38)):
        cr.move_to(117, 202); cr.curve_to(110, 202 + sag, 146, 202 + sag, 139, 202)
        cr.set_dash([2.2, 1.6]); stroke(cr, 1.4, (0.82, 0.84, 0.92)); cr.set_dash([])
    # black choker with studs
    cr.rectangle(115, 194, 26, 8); fill(cr, (0.08, 0.08, 0.12), keep=True); stroke(cr, 1.2, (0.3, 0.3, 0.36))
    for x in (120, 136):
        ellipse(cr, x, 198, 1.4, 1.4); fill(cr, (0.85, 0.87, 0.95))
    # ring + blue gem pendant
    cr.arc(128, 206, 4, 0, 2 * math.pi); stroke(cr, 1.8, (0.80, 0.82, 0.90))
    cr.move_to(128, 210); cr.curve_to(122, 214, 123, 222, 128, 224); cr.curve_to(133, 222, 134, 214, 128, 210)
    cr.close_path()
    g = cairo.RadialGradient(126, 215, 1, 128, 217, 7)
    g.add_color_stop_rgb(0, 0.7, 0.95, 1.0); g.add_color_stop_rgb(1, 0.05, 0.35, 0.85)
    cr.set_source(g); cr.fill_preserve(); stroke(cr, 1.4, (0.75, 0.78, 0.88))
    return
    for sx in (-1, 1):
        cr.move_to(128 + sx * 13, 214)
        cr.curve_to(128 + sx * 50, 218, 128 + sx * 78, 228, 128 + sx * 86, 256)
        cr.line_to(128 + sx * 40, 256); cr.line_to(128, 236); cr.close_path()
        fill(cr, (0.16, 0.20, 0.42), keep=True); stroke(cr)
        cr.move_to(128 + sx * 20, 222)
        cr.curve_to(128 + sx * 52, 226, 128 + sx * 72, 236, 128 + sx * 78, 256)
        stroke(cr, 1.8, (0.95, 0.95, 1.0))
    for sx in (-1, 1):
        cr.move_to(128, 236)
        cr.curve_to(128 + sx * 18, 222, 128 + sx * 34, 228, 128 + sx * 30, 242)
        cr.curve_to(128 + sx * 24, 252, 128 + sx * 10, 244, 128, 236); cr.close_path()
        fill(cr, RED, keep=True); stroke(cr, 2)
        cr.move_to(128 + sx * 6, 238); cr.line_to(128 + sx * 20, 256); cr.line_to(128 + sx * 30, 252)
        cr.line_to(128 + sx * 14, 236); cr.close_path(); fill(cr, RED, keep=True); stroke(cr, 2)
    ellipse(cr, 128, 237, 5, 5); fill(cr, (0.70, 0.10, 0.16), keep=True); stroke(cr, 1.8)


def face_path(cr):
    cr.move_to(62, 112)
    cr.curve_to(60, 56, 196, 56, 194, 112)
    cr.curve_to(196, 150, 184, 176, 160, 190)
    cr.curve_to(146, 198, 136, 200, 128, 200)
    cr.curve_to(120, 200, 110, 198, 96, 190)
    cr.curve_to(72, 176, 60, 150, 62, 112)
    cr.close_path()


def face(cr):
    face_path(cr); fill(cr, SKIN, keep=True); stroke(cr, 2.2)


# bangs: zigzag of pointed strands, right -> left
STRANDS = [(198, 92), (192, 138), (182, 94), (172, 124), (164, 90), (154, 128), (146, 86),
           (138, 118), (130, 84), (122, 130), (114, 86), (104, 116), (96, 88), (86, 132), (78, 92),
           (68, 126), (61, 100)]


def bangs_path(cr):
    cr.move_to(56, 150)
    cr.curve_to(50, 62, 96, 30, 128, 30)
    cr.curve_to(160, 30, 206, 62, 200, 150)
    px, py = 200, 150
    for i, (x, y) in enumerate(STRANDS):
        mx, my = (px + x) / 2, (py + y) / 2
        bend = 5 if i % 2 == 0 else -3
        cr.curve_to(mx + bend, my, mx + bend, my, x, y)
        px, py = x, y
    cr.curve_to(58, 118, 56, 132, 56, 150)
    cr.close_path()


def side_locks(cr):
    for sx in (-1, 1):
        x0 = 128 + sx * 66
        cr.move_to(x0 + sx * 4, 96)
        cr.curve_to(x0 + sx * 6, 140, x0 - sx * 2, 178, x0 - sx * 12, 206)
        cr.line_to(x0 - sx * 10, 186)
        cr.curve_to(x0 - sx * 6, 194, x0 - sx * 16, 200, x0 - sx * 20, 206)
        cr.curve_to(x0 - sx * 14, 170, x0 - sx * 16, 136, x0 - sx * 14, 104)
        cr.close_path()
        fill(cr, HAIR, keep=True); stroke(cr, 2.2)


def ears(cr):
    cr.save(); cr.translate(0, 6); _ears(cr); cr.restore()


def _ears(cr):
    # cat ears: wide base on top of the head, curved sides, rounded tip, tilted outward
    for sx in (-1, 1):
        X = lambda u: 128 + sx * u
        cr.move_to(X(30), 50)
        cr.curve_to(X(36), 24, X(56), 6, X(80), 0)        # inner edge up to the tip
        cr.curve_to(X(86), -1, X(89), 3, X(89), 8)         # rounded tip
        cr.curve_to(X(92), 30, X(92), 50, X(86), 70)       # outer edge down
        cr.close_path()
        fill(cr, HAIR, keep=True); stroke(cr, 2.2)
        cr.move_to(X(42), 50)
        cr.curve_to(X(48), 32, X(62), 18, X(78), 13)
        cr.curve_to(X(81), 30, X(80), 48, X(76), 62)
        cr.close_path()
        fill(cr, (1.0, 0.70, 0.78))
        # white fluffy fur from the inner base
        for k, (u, h) in enumerate(((48, 22), (56, 30), (64, 26), (72, 20))):
            cr.move_to(X(u - 4), 58); cr.curve_to(X(u - 2), 58 - h * 0.6, X(u + 2), 58 - h, X(u + 4), 58 - h)
            cr.curve_to(X(u + 2), 58 - h * 0.5, X(u + 4), 56, X(u + 6), 56)
            cr.close_path(); fill(cr, (1.0, 1.0, 1.0), keep=True); stroke(cr, 1.0, (0.80, 0.82, 0.92))


def bow(cr):
    BLUE, DB = (0.15, 0.28, 0.80), (0.07, 0.12, 0.45)
    x, y = 186, 72
    for sx in (-1, 1):
        cr.move_to(x, y); cr.curve_to(x + sx * 10, y - 20, x + sx * 30, y - 18, x + sx * 28, y)
        cr.curve_to(x + sx * 30, y + 18, x + sx * 10, y + 20, x, y); cr.close_path()
        cr.save(); fill(cr, BLUE, keep=True); cr.clip()
        for k in range(-3, 4):  # plaid
            cr.move_to(x - 40, y + k * 7); cr.line_to(x + 40, y + k * 7); stroke(cr, 1.4, DB)
            cr.move_to(x + k * 7, y - 30); cr.line_to(x + k * 7, y + 30); stroke(cr, 1.4, DB)
        cr.restore()
        cr.move_to(x, y); cr.curve_to(x + sx * 10, y - 20, x + sx * 30, y - 18, x + sx * 28, y)
        cr.curve_to(x + sx * 30, y + 18, x + sx * 10, y + 20, x, y); cr.close_path(); stroke(cr, 2)
    cr.move_to(x - 4, y + 4); cr.line_to(x - 12, y + 34); cr.line_to(x - 2, y + 30); cr.close_path()
    fill(cr, BLUE, keep=True); stroke(cr, 1.8)
    ellipse(cr, x, y, 7, 8); fill(cr, BLUE, keep=True); stroke(cr, 2)


def glasses(cr):
    for x in (EL, ER):
        cr.arc(x + (2 if x < 128 else -2), EY + 2, 24, 0, 2 * math.pi)
        cr.set_source_rgba(0.7, 0.85, 1.0, 0.12); cr.fill_preserve(); stroke(cr, 2.6, (0.10, 0.10, 0.14))
        cr.move_to(x - 14, EY - 12); cr.line_to(x - 8, EY - 16); stroke(cr, 2, (1, 1, 1))
    cr.move_to(EL + 24, EY - 2); cr.curve_to(124, EY - 8, 132, EY - 8, ER - 24, EY - 2); stroke(cr, 2.4, (0.10, 0.10, 0.14))
    for sx, x in ((-1, EL - 24), (1, ER + 24)):
        cr.move_to(x + sx * 2, EY - 2); cr.line_to(x + sx * 14, EY - 6); stroke(cr, 2.4, (0.10, 0.10, 0.14))


def sparkle_eyes(cr):
    for x in (EL, ER):
        for dx, dy, r in ((-6, -2, 1.8), (6, 10, 1.4), (3, -10, 1.2)):
            star(cr, x + dx, EY + dy, r * 2); fill(cr, (1, 1, 1))


def bangs(cr):
    # soft shadow cast by the fringe on the forehead
    cr.save(); face_path(cr); cr.clip()
    cr.translate(2, 8); bangs_path(cr); fill(cr, SKIN_SH)
    cr.restore()
    side_locks(cr)
    bangs_path(cr)
    g = cairo.LinearGradient(0, 30, 0, 130)
    g.add_color_stop_rgb(0, *HAIR_D); g.add_color_stop_rgb(0.55, *HAIR); g.add_color_stop_rgb(1, *HAIR)
    cr.set_source(g); cr.fill_preserve(); stroke(cr, 2.2)
    # strand texture
    for (x, y) in STRANDS[1::2]:
        cr.move_to(128 + (x - 128) * 0.3, 44); cr.curve_to(x - 4, 70, x - 2, 96, x, y - 6)
        stroke(cr, 1.3, HAIR_D)
    # anime shine: a soft broken crescent across the crown
    for (a0, a1) in ((-2.55, -2.0), (-1.9, -1.25), (-1.15, -0.6)):
        cr.save(); cr.translate(128, 112); cr.scale(1.0, 0.85)
        cr.arc(0, 0, 66, a0, a1); cr.arc_negative(0, 0, 59, a1, a0); cr.close_path(); cr.restore()
        cr.set_source_rgba(1, 1, 1, 0.75); cr.fill()
    for (x, y0, y1) in ((92, 78, 108), (118, 76, 112), (142, 76, 110), (166, 80, 104)):  # lock lines
        cr.move_to(x, y0); cr.curve_to(x + 2, y0 + 10, x - 1, y1 - 10, x + 1, y1); stroke(cr, 1.0, HAIR_D)
    # star hairclip (signature)
    pass


def strand(cr, x0, y0, x1, y1, w, bend, col, edge=1.4):
    """spindle-shaped hair lock: thin at the root, widest at ~35%, sharp tip"""
    dx, dy = x1 - x0, y1 - y0
    ln = math.hypot(dx, dy); nx, ny = -dy / ln, dx / ln
    px, py = x0 + dx * 0.35 + bend, y0 + dy * 0.35
    cr.move_to(x0, y0)
    cr.curve_to(px + nx * w * 0.6, py + ny * w * 0.6, x1 + nx * w * 0.15 + bend * 0.4, y1 - dy * 0.25, x1, y1)
    cr.curve_to(x1 - nx * w * 0.15 + bend * 0.4, y1 - dy * 0.25, px - nx * w * 0.6, py - ny * w * 0.6, x0, y0)
    cr.close_path()
    g = cairo.LinearGradient(x0, y0, x1, y1)
    g.add_color_stop_rgb(0, *col); g.add_color_stop_rgb(0.75, *col)
    g.add_color_stop_rgb(1, col[0] * 0.88, col[1] * 0.92, min(1, col[2] * 1.03))
    cr.set_source(g); cr.fill_preserve(); stroke(cr, edge, (0.52, 0.57, 0.74))
    cr.move_to(px, py - 10); cr.curve_to(px + bend * 0.3, py + 20, x1 - dx * 0.2, y1 - dy * 0.3, x1 - dx * 0.1, y1 - dy * 0.12)
    cr.set_source_rgba(1, 1, 1, 0.8); cr.set_line_width(1.0); cr.stroke()


HAIR_A = (0.88, 0.90, 0.97)
HAIR_B = (0.76, 0.80, 0.93)


def long_hair(cr):
    # roots start up under the head outline; back layer darker, front locks lighter
    for sx in (-1, 1):
        X = lambda u: 128 + sx * u
        for (r0, y0, r1, y1, w, b) in ((70, 60, 116, 254, 44, 12), (74, 80, 96, 256, 40, -8), (80, 90, 124, 230, 30, 16)):
            strand(cr, X(r0), y0, X(r1), y1, w, sx * b, HAIR_B)
        for (r0, y0, r1, y1, w, b) in ((68, 80, 92, 250, 34, -10), (72, 92, 112, 228, 30, 10),
                                       (66, 110, 80, 216, 24, -8), (78, 110, 120, 204, 22, 14)):
            strand(cr, X(r0), y0, X(r1), y1, w, sx * b, HAIR_A)


def twintails(cr):
    for sx in (-1, 1):
        X = lambda u: 128 + sx * u
        cr.move_to(X(56), 58)
        cr.curve_to(X(76), 30, X(108), 30, X(118), 60)        # arc out of the bobble
        cr.curve_to(X(126), 80, X(130), 104, X(127), 126)     # tip 1, points outward
        cr.line_to(X(114), 112)
        cr.curve_to(X(122), 136, X(126), 156, X(122), 176)    # tip 2
        cr.line_to(X(108), 150)
        cr.curve_to(X(112), 172, X(110), 194, X(102), 214)    # tip 3, longest
        cr.line_to(X(96), 172)
        cr.curve_to(X(92), 184, X(88), 192, X(82), 198)       # tip 4
        cr.curve_to(X(90), 150, X(90), 106, X(66), 76)
        cr.close_path()
        g = cairo.LinearGradient(0, 40, 0, 226)
        g.add_color_stop_rgb(0, *HAIR); g.add_color_stop_rgb(1, *HAIR_D)
        cr.set_source(g); cr.fill_preserve(); stroke(cr, 2.2)
        # strand lines
        for (a, b, c) in ((98, 116, 120), (92, 108, 170), (84, 98, 200)):
            cr.move_to(X(a), 70); cr.curve_to(X(b), 100, X(b), 130, X(c * 0 + b - 2), c)
            stroke(cr, 1.3, HAIR_D)
        cr.move_to(X(84), 50); cr.curve_to(X(98), 52, X(108), 64, X(110), 84)
        stroke(cr, 3, HAIR_HI)
        # red hair bobble at the root
        ellipse(cr, X(62), 62, 9, 9); fill(cr, RED, keep=True); stroke(cr, 2)
        ellipse(cr, X(60) - 2, 59, 3, 3); fill(cr, (1, 0.7, 0.7))


def braids(cr):
    for sx in (-1, 1):
        segs = [(128 + sx * (72 + i * 3), 172 + i * 17, 14 - i * 0.8) for i in range(4)]
        for x, y, r in segs:
            cr.move_to(x, y - 12)
            cr.curve_to(x + r * 1.1, y - 10, x + r * 0.9, y + 8, x, y + 11)
            cr.curve_to(x - r * 0.9, y + 8, x - r * 1.1, y - 10, x, y - 12); cr.close_path()
            fill(cr, HAIR, keep=True); stroke(cr, 2.2)
            cr.move_to(x - r * 0.5, y - 4); cr.curve_to(x - r * 0.2, y - 8, x + r * 0.3, y - 8, x + r * 0.5, y - 3)
            stroke(cr, 1.8, HAIR_HI)
        x, y = 128 + sx * 84, 240
        cr.move_to(x - 7, y); cr.curve_to(x - 11, y + 8, x - 4, y + 14, x + sx * 2, y + 16)
        cr.curve_to(x + 6, y + 12, x + 11, y + 8, x + 7, y); cr.close_path()
        fill(cr, HAIR, keep=True); stroke(cr, 2.2)
        ellipse(cr, x, 238, 8, 4.5); fill(cr, RED, keep=True); stroke(cr, 1.8)


def blush(cr, strong=False):
    for x in (90, 166):
        g = cairo.RadialGradient(x, 162, 1, x, 162, 16)
        g.add_color_stop_rgba(0, *BLUSH, 0.75 if strong else 0.5); g.add_color_stop_rgba(1, *BLUSH, 0)
        cr.set_source(g); ellipse(cr, x, 162, 16, 9); cr.fill()
        for k in range(3):
            cr.move_to(x - 7 + k * 6, 166); cr.line_to(x - 3 + k * 6, 158)
            stroke(cr, 1.4, (0.92, 0.40, 0.45))


def nose(cr):
    cr.move_to(129, 162); cr.line_to(127, 165); stroke(cr, 1.6, (0.80, 0.55, 0.50))


# ------------------------------------------------------------------ eyes
EL, ER, EY = 96, 160, 140


def L(x, y, sx, s):  # local -> global helper
    return lambda u, v: (x + sx * u * s, y + v * s)


def sclera(cr, P):
    cr.move_to(*P(-15, -10))
    cr.curve_to(*P(-10, -24), *P(10, -24), *P(18, -12))
    cr.curve_to(*P(19, 0), *P(14, 19), *P(4, 21))
    cr.curve_to(*P(-6, 22), *P(-15, 10), *P(-15, -10))
    cr.close_path()


def eye_open(cr, x, y, scale=1.0, look=0.0):
    scale *= 1.12
    sx = -1 if x < 128 else 1
    P = L(x, y, sx, scale)
    sclera(cr, P); fill(cr, (1, 1, 1), keep=True); stroke(cr, 1.2, LINE)
    cr.save(); sclera(cr, P); cr.clip()
    ix, iy = x + look * scale, y + 3 * scale
    rx, ry = 12.5 * scale, 18 * scale
    g = cairo.LinearGradient(0, iy - ry, 0, iy + ry)
    g.add_color_stop_rgb(0, *IRIS_T); g.add_color_stop_rgb(0.5, *IRIS_M); g.add_color_stop_rgb(1, *IRIS_B)
    ellipse(cr, ix, iy, rx, ry); cr.set_source(g); cr.fill_preserve(); stroke(cr, 1.4, IRIS_T)
    ellipse(cr, ix, iy + 2 * scale, rx * 0.42, ry * 0.45); fill(cr, (0.02, 0.05, 0.22))
    # lower glow crescent
    cr.arc(ix, iy + 2 * scale, rx * 0.78, 0.15 * math.pi, 0.85 * math.pi); stroke(cr, 2.2 * scale, (0.6, 1.0, 1.0))
    # lid shadow
    sclera(cr, L(x, y - 4 * scale, sx, scale)); cr.set_source_rgba(0.25, 0.15, 0.3, 0.0); cr.fill()
    cr.rectangle(x - 22 * scale, y - 28 * scale, 44 * scale, 9 * scale); fill(cr, (0.45, 0.35, 0.55), 0.25)
    cr.restore()
    # highlights
    ellipse(cr, ix - sx * 4 * scale, iy - 8 * scale, 5 * scale, 6.5 * scale); fill(cr, (1, 1, 1))
    ellipse(cr, ix + sx * 5 * scale, iy + 8 * scale, 2.2 * scale, 2.2 * scale); fill(cr, (1, 1, 1))
    gl = cairo.RadialGradient(ix, iy + 6 * scale, 1, ix, iy + 6 * scale, 11 * scale)  # inner glow
    gl.add_color_stop_rgba(0, 0.6, 1.0, 1.0, 0.55); gl.add_color_stop_rgba(1, 0.2, 0.6, 1.0, 0)
    cr.set_source(gl); ellipse(cr, ix, iy + 4 * scale, 10 * scale, 13 * scale); cr.fill()
    for dx, dy, r in ((5, -3, 2.6), (-4, 9, 1.8), (1, 12, 1.4), (-6, 2, 1.2), (6, 6, 1.0)):  # glowing sparkles
        star(cr, ix + sx * dx * scale, iy + dy * scale, r * scale); fill(cr, (0.85, 1.0, 1.0))
    # upper lash band with outer flick
    cr.move_to(*P(-17, -8))
    cr.curve_to(*P(-11, -28), *P(10, -28), *P(20, -14))
    cr.line_to(*P(26, -16)); cr.line_to(*P(21, -9))
    cr.curve_to(*P(18, -12), *P(10, -22), *P(-14, -8))
    cr.close_path(); fill(cr, LASH)
    # little outer lashes
    for (u0, v0, u1, v1) in ((14, -19, 20, -25), (18, -15, 26, -20)):
        cr.move_to(*P(u0, v0)); cr.line_to(*P(u1, v1)); stroke(cr, 1.8 * scale, LASH)
    # lower lash
    cr.move_to(*P(4, 21)); cr.curve_to(*P(10, 20), *P(14, 16), *P(16, 11)); stroke(cr, 1.5, LASH)


def eye_happy(cr, x, y):
    sx = -1 if x < 128 else 1; P = L(x, y, sx, 1)
    cr.move_to(*P(-15, 6)); cr.curve_to(*P(-8, -10), *P(8, -12), *P(18, 2)); stroke(cr, 4.2, LASH)
    cr.move_to(*P(18, 2)); cr.line_to(*P(23, 0)); stroke(cr, 2.5, LASH)


def eye_closed(cr, x, y):
    sx = -1 if x < 128 else 1; P = L(x, y, sx, 1)
    cr.move_to(*P(-15, 0)); cr.curve_to(*P(-6, 11), *P(8, 11), *P(18, -1)); stroke(cr, 3.8, LASH)
    for u in (4, 10, 15):
        cr.move_to(*P(u, 8 - u * 0.3)); cr.line_to(*P(u + 2, 13 - u * 0.3)); stroke(cr, 1.5, LASH)


def eye_line(cr, x, y):
    sx = -1 if x < 128 else 1; P = L(x, y, sx, 1)
    cr.move_to(*P(-14, 4)); cr.curve_to(*P(-4, 6), *P(8, 6), *P(18, 2)); stroke(cr, 3.6, LASH)


def eye_heart(cr, x, y):
    heart(cr, x, y + 6, 17); fill(cr, (1.0, 0.35, 0.50), keep=True); stroke(cr, 2)
    ellipse(cr, x - 5, y - 2, 3, 3); fill(cr, (1, 1, 1))


def eye_x(cr, x, y):
    sx = -1 if x < 128 else 1; s = 11
    cr.move_to(x + sx * s, y - s + 4); cr.line_to(x - sx * s * 0.5, y + 4); cr.line_to(x + sx * s, y + s + 4)
    stroke(cr, 4, LASH)


def eye_star(cr, x, y):
    star(cr, x, y + 4, 16); fill(cr, CLIP, keep=True); stroke(cr, 2)


def brows(cr, kind):
    if kind == "none":
        return
    for x in (EL, ER):
        sx = -1 if x < 128 else 1; P = L(x, -1, sx, 1)
        if kind == "angry":
            cr.move_to(*P(-12, 106)); cr.line_to(*P(14, 98))
        elif kind == "sad":
            cr.move_to(*P(-12, 98)); cr.curve_to(*P(-2, 100), *P(8, 104), *P(14, 108))
        elif kind == "up":
            cr.move_to(*P(-12, 96)); cr.curve_to(*P(-4, 90), *P(6, 90), *P(14, 96))
        else:
            cr.move_to(*P(-12, 104)); cr.curve_to(*P(-4, 100), *P(6, 100), *P(14, 104))
        stroke(cr, 2.2, HAIR_D)


# ------------------------------------------------------------------ mouths
MY = 178


def mouth_smile(cr):
    cr.move_to(121, MY); cr.curve_to(124, MY + 4, 132, MY + 4, 135, MY); stroke(cr, 2)


def mouth_open(cr, big=False):
    w, h = (10, 11) if big else (7, 7)
    cr.move_to(128 - w, MY - 1); cr.curve_to(128 - w, MY + h * 1.5, 128 + w, MY + h * 1.5, 128 + w, MY - 1)
    cr.close_path(); fill(cr, MOUTH, keep=True); stroke(cr, 1.8)
    ellipse(cr, 128, MY + h * 0.8, w * 0.55, h * 0.32); fill(cr, (1.0, 0.55, 0.60))
    cr.rectangle(128 - w * 0.7, MY - 0.5, w * 1.4, 2); fill(cr, (1, 1, 1))


def mouth_o(cr, r=5):
    ellipse(cr, 128, MY + 3, r * 0.9, r * 1.15); fill(cr, MOUTH, keep=True); stroke(cr, 1.8)


def mouth_frown(cr):
    cr.move_to(121, MY + 4); cr.curve_to(124, MY - 1, 132, MY - 1, 135, MY + 4); stroke(cr, 2)


def mouth_flat(cr):
    cr.move_to(122, MY + 2); cr.line_to(134, MY + 2); stroke(cr, 2)


def mouth_wavy(cr):
    cr.move_to(118, MY + 3)
    for i in range(4):
        cr.curve_to(120 + i * 5, MY - 1, 122 + i * 5, MY + 6, 123 + i * 5 + 1, MY + 3)
    stroke(cr, 1.8)


def mouth_cat(cr):
    cr.move_to(119, MY); cr.curve_to(121, MY + 5, 126, MY + 5, 128, MY)
    cr.curve_to(130, MY + 5, 135, MY + 5, 137, MY); stroke(cr, 2)


def mouth_tongue(cr):
    mouth_smile(cr)
    ellipse(cr, 132, MY + 5, 3.5, 4.5); fill(cr, (1.0, 0.45, 0.55), keep=True); stroke(cr, 1.5)


def mouth_kiss(cr):
    cr.move_to(126, MY - 4); cr.curve_to(133, MY - 2, 133, MY + 3, 127, MY + 2)
    cr.curve_to(133, MY + 3, 133, MY + 9, 126, MY + 9); stroke(cr, 2)


# ------------------------------------------------------------------ extras
def tears(cr):
    for x in (EL, ER):
        x += -6 if x < 128 else 6
        cr.move_to(x, EY + 20); cr.curve_to(x - 6, EY + 34, x - 4, EY + 44, x, EY + 44)
        cr.curve_to(x + 4, EY + 44, x + 6, EY + 34, x, EY + 20)
        fill(cr, TEAR, keep=True); stroke(cr, 1.3, (0.25, 0.5, 0.85))


def sweat(cr):
    cr.move_to(198, 96); cr.curve_to(190, 112, 192, 122, 200, 122)
    cr.curve_to(208, 122, 210, 112, 198, 96); fill(cr, TEAR, keep=True); stroke(cr, 1.8, (0.25, 0.5, 0.85))


def anger_mark(cr):
    x, y = 206, 56
    for a in range(4):
        ang = a * math.pi / 2 + math.pi / 4
        cr.move_to(x + 4 * math.cos(ang), y + 4 * math.sin(ang)); cr.line_to(x + 12 * math.cos(ang), y + 12 * math.sin(ang))
    stroke(cr, 4, (0.9, 0.15, 0.2))


def zzz(cr):
    cr.select_font_face("DejaVu Sans", 0, 1)
    for x, y, s in ((194, 66, 18), (210, 46, 24), (228, 24, 30)):
        cr.set_font_size(s); cr.move_to(x, y); cr.text_path("z")
        fill(cr, (0.35, 0.55, 0.95), keep=True); stroke(cr, 1.5, (0.15, 0.25, 0.6))


def question(cr):
    cr.select_font_face("DejaVu Sans", 0, 1); cr.set_font_size(40); cr.move_to(204, 60); cr.text_path("?")
    fill(cr, (0.95, 0.6, 0.2), keep=True); stroke(cr, 2)


def sparkles(cr):
    for x, y, r in ((36, 70, 9), (220, 150, 7), (44, 186, 6)):
        star(cr, x, y, r); fill(cr, CLIP, keep=True); stroke(cr, 1.5)


def hearts_float(cr):
    for x, y, s in ((210, 66, 12), (226, 40, 8)):
        heart(cr, x, y, s); fill(cr, (1.0, 0.35, 0.50), keep=True); stroke(cr, 1.8)


def sunglasses(cr):
    for x in (EL, ER):
        cr.move_to(x - 20, EY - 12); cr.line_to(x + 20, EY - 12); cr.line_to(x + 16, EY + 12); cr.line_to(x - 16, EY + 12)
        cr.close_path(); fill(cr, (0.08, 0.08, 0.12), keep=True); stroke(cr, 2)
    cr.move_to(EL + 20, EY - 8); cr.line_to(ER - 20, EY - 8); stroke(cr, 2.5)
    cr.move_to(EL - 12, EY - 6); cr.line_to(EL - 4, EY - 9); stroke(cr, 2.2, (1, 1, 1))


def finger(cr):
    ellipse(cr, 150, 196, 10, 8); fill(cr, SKIN, keep=True); stroke(cr, 2)


# ------------------------------------------------------------------ emotions
def E(eyes, brow="soft", mouth=mouth_smile, extras=(), blush_strong=False):
    return dict(eyes=eyes, brow=brow, mouth=mouth, extras=extras, blush=blush_strong)


def open_eyes(scale=1.0, look=0.0):
    return lambda cr: (eye_open(cr, EL, EY, scale, look), eye_open(cr, ER, EY, scale, look))


def both(fn):
    return lambda cr: (fn(cr, EL, EY), fn(cr, ER, EY))


EMOTIONS = {
    "neutral": E(open_eyes(), "soft", mouth_smile),
    "happy": E(both(eye_happy), "soft", lambda cr: mouth_open(cr)),
    "laughing": E(both(eye_happy), "up", lambda cr: mouth_open(cr, True), (sparkles,)),
    "funny": E(both(eye_x), "soft", lambda cr: mouth_open(cr, True)),
    "sad": E(open_eyes(0.95), "sad", mouth_frown),
    "crying": E(both(eye_closed), "sad", mouth_wavy, (tears,)),
    "angry": E(open_eyes(0.9), "angry", mouth_frown, (anger_mark,)),
    "surprised": E(open_eyes(1.1), "up", lambda cr: mouth_o(cr, 6)),
    "shocked": E(open_eyes(1.15), "up", lambda cr: mouth_o(cr, 9), (sweat,)),
    "thinking": E(open_eyes(1.0, look=4), "sad", mouth_flat, (question, finger)),
    "confused": E(lambda cr: (eye_open(cr, EL, EY), eye_line(cr, ER, EY)), "sad", mouth_wavy, (question,)),
    "embarrassed": E(both(eye_closed), "sad", mouth_wavy, (sweat,), True),
    "loving": E(both(eye_heart), "soft", lambda cr: mouth_open(cr), (hearts_float,), True),
    "kissy": E(lambda cr: (eye_happy(cr, EL, EY), eye_open(cr, ER, EY)), "soft", mouth_kiss, (hearts_float,), True),
    "winking": E(lambda cr: (eye_happy(cr, EL, EY), eye_open(cr, ER, EY)), "soft", mouth_tongue),
    "cool": E(sunglasses, "none", mouth_smile),
    "relaxed": E(both(eye_closed), "soft", mouth_smile),
    "delicious": E(both(eye_happy), "soft", mouth_tongue, (sparkles,), True),
    "confident": E(open_eyes(0.9), "angry", mouth_cat, (sparkles,)),
    "sleepy": E(both(eye_line), "soft", lambda cr: mouth_o(cr, 3.5), (zzz,)),
    "silly": E(both(eye_star), "up", mouth_tongue),
}
# v44 animation frames (cropped into small patches, not used as emotions)
ANIM = {
    "anim_talk1": E(open_eyes(), "soft", lambda cr: mouth_open(cr)),
    "anim_talk2": E(open_eyes(), "soft", lambda cr: mouth_open(cr, True)),
    "anim_blink": E(both(eye_closed), "soft", mouth_smile),
    "anim_look_l": E(open_eyes(1.0, look=-4), "soft", mouth_smile),
    "anim_look_r": E(open_eyes(1.0, look=4), "soft", mouth_smile),
}
if os.environ.get("ANIM"):
    EMOTIONS = ANIM


def render(name, spec, size):
    surf = cairo.ImageSurface(cairo.FORMAT_ARGB32, size, size); cr = cairo.Context(surf)
    cr.scale(size / 256.0, size / 256.0)
    hair_back(cr); ears(cr); collar(cr); long_hair(cr); face(cr)
    blush(cr, spec["blush"]); nose(cr)
    spec["eyes"](cr); spec["mouth"](cr)
    if spec["eyes"] is not None and spec.get("sparkle", True):
        pass
    brows(cr, spec["brow"]); bangs(cr); bow(cr)
    if spec["eyes"] is not sunglasses:
        glasses(cr)
    for ex in spec["extras"]:
        ex(cr)
    surf.write_to_png(os.path.join(OUT, name + ".png"))


for n, s in EMOTIONS.items():
    render(n, s, SIZE)
print(len(EMOTIONS), "emotions ->", OUT)
