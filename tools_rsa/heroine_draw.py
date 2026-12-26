# Original anime-style heroine for Robik (rsa), v2. cairo vector, one PNG per emotion.
import math, os, sys
import cairocffi as cairo

OUT = sys.argv[1] if len(sys.argv) > 1 else "png"
SIZE = int(sys.argv[2]) if len(sys.argv) > 2 else 256
os.makedirs(OUT, exist_ok=True)

SKIN = (1.0, 0.91, 0.85)
SKIN_SH = (0.95, 0.78, 0.74)
LINE = (0.24, 0.16, 0.22)
LASH = (0.12, 0.08, 0.14)
HAIR = (0.17, 0.20, 0.45)
HAIR_D = (0.10, 0.12, 0.30)
HAIR_HI = (0.40, 0.48, 0.82)
IRIS_T = (0.36, 0.17, 0.05)
IRIS_M = (0.72, 0.42, 0.12)
IRIS_B = (0.99, 0.80, 0.38)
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
    cr.curve_to(214, 166, 204, 184, 192, 192); cr.line_to(64, 192)
    cr.curve_to(52, 184, 42, 166, 44, 140); cr.close_path()
    g = cairo.LinearGradient(0, 18, 0, 206)
    g.add_color_stop_rgb(0, *HAIR); g.add_color_stop_rgb(1, HAIR_D[0], HAIR_D[1], HAIR_D[2])
    cr.set_source(g); cr.fill_preserve(); stroke(cr)


def collar(cr):
    cr.rectangle(117, 192, 22, 30); fill(cr, SKIN_SH, keep=True); stroke(cr, 2)
    cr.move_to(40, 256); cr.curve_to(50, 226, 90, 216, 128, 216)
    cr.curve_to(166, 216, 206, 226, 216, 256); cr.close_path()
    fill(cr, (0.97, 0.97, 1.0), keep=True); stroke(cr)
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
    cr.move_to(66, 110)
    cr.curve_to(64, 58, 192, 58, 190, 110)
    cr.curve_to(192, 150, 176, 182, 150, 198)
    cr.curve_to(140, 205, 134, 208, 128, 208)
    cr.curve_to(122, 208, 116, 205, 106, 198)
    cr.curve_to(80, 182, 64, 150, 66, 110)
    cr.close_path()


def face(cr):
    face_path(cr); fill(cr, SKIN, keep=True); stroke(cr, 2.2)


# bangs: zigzag of pointed strands, right -> left
STRANDS = [(196, 92), (188, 126), (176, 88), (166, 112), (156, 82), (147, 106), (138, 80),
           (128, 110), (118, 80), (108, 104), (98, 80), (88, 110), (78, 88), (68, 124), (61, 100)]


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
    # angel ring highlight
    cr.move_to(80, 66)
    for i, x in enumerate(range(86, 178, 8)):
        cr.line_to(x, 60 - abs(x - 128) * 0.12 + (6 if i % 2 else 0))
    cr.line_to(176, 66)
    for x in range(170, 82, -8):
        cr.line_to(x, 66 - abs(x - 128) * 0.10)
    cr.close_path(); fill(cr, HAIR_HI, 0.9)
    # star hairclip (signature)
    star(cr, 178, 82, 12); fill(cr, CLIP, keep=True); stroke(cr, 2)
    star(cr, 164, 92, 6); fill(cr, (1.0, 0.65, 0.75), keep=True); stroke(cr, 1.5)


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
        g = cairo.RadialGradient(x, 166, 1, x, 166, 16)
        g.add_color_stop_rgba(0, *BLUSH, 0.75 if strong else 0.5); g.add_color_stop_rgba(1, *BLUSH, 0)
        cr.set_source(g); ellipse(cr, x, 166, 16, 9); cr.fill()
        for k in range(3):
            cr.move_to(x - 7 + k * 6, 170); cr.line_to(x - 3 + k * 6, 162)
            stroke(cr, 1.4, (0.92, 0.40, 0.45))


def nose(cr):
    cr.move_to(129, 166); cr.line_to(127, 170); stroke(cr, 1.6, (0.80, 0.55, 0.50))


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
    sx = -1 if x < 128 else 1
    P = L(x, y, sx, scale)
    sclera(cr, P); fill(cr, (1, 1, 1), keep=True); stroke(cr, 1.2, LINE)
    cr.save(); sclera(cr, P); cr.clip()
    ix, iy = x + look * scale, y + 3 * scale
    rx, ry = 12.5 * scale, 18 * scale
    g = cairo.LinearGradient(0, iy - ry, 0, iy + ry)
    g.add_color_stop_rgb(0, *IRIS_T); g.add_color_stop_rgb(0.5, *IRIS_M); g.add_color_stop_rgb(1, *IRIS_B)
    ellipse(cr, ix, iy, rx, ry); cr.set_source(g); cr.fill_preserve(); stroke(cr, 1.4, IRIS_T)
    ellipse(cr, ix, iy + 2 * scale, rx * 0.42, ry * 0.45); fill(cr, (0.18, 0.08, 0.04))
    # lower glow crescent
    cr.arc(ix, iy + 2 * scale, rx * 0.78, 0.15 * math.pi, 0.85 * math.pi); stroke(cr, 2.2 * scale, (1.0, 0.92, 0.6))
    # lid shadow
    sclera(cr, L(x, y - 4 * scale, sx, scale)); cr.set_source_rgba(0.25, 0.15, 0.3, 0.0); cr.fill()
    cr.rectangle(x - 22 * scale, y - 28 * scale, 44 * scale, 9 * scale); fill(cr, (0.45, 0.35, 0.55), 0.25)
    cr.restore()
    # highlights
    ellipse(cr, ix - sx * 4 * scale, iy - 8 * scale, 5 * scale, 6.5 * scale); fill(cr, (1, 1, 1))
    ellipse(cr, ix + sx * 5 * scale, iy + 8 * scale, 2.2 * scale, 2.2 * scale); fill(cr, (1, 1, 1))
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
MY = 184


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
    hair_back(cr); collar(cr); twintails(cr); face(cr)
    blush(cr, spec["blush"]); nose(cr)
    spec["eyes"](cr); spec["mouth"](cr)
    brows(cr, spec["brow"]); bangs(cr)
    for ex in spec["extras"]:
        ex(cr)
    surf.write_to_png(os.path.join(OUT, name + ".png"))


for n, s in EMOTIONS.items():
    render(n, s, SIZE)
print(len(EMOTIONS), "emotions ->", OUT)
