# 320x240 backgrounds (day / night) + full-screen mockups with the heroine
import math, random, sys
import cairocffi as cairo

W, H = 320, 240
OUT = "/home/claude/out"


def petal(cr, x, y, s, a):
    cr.save(); cr.translate(x, y); cr.rotate(a); cr.scale(s, s * 0.6)
    cr.arc(0, 0, 1, 0, 2 * math.pi); cr.restore()


def fuji(cr, base, snow, x0=170, peak=(250, 92)):
    px, py = peak
    cr.move_to(x0, 200); cr.curve_to(210, 160, 232, 110, px - 12, py)
    cr.line_to(px + 12, py); cr.curve_to(268, 110, 290, 160, 340, 200)
    cr.line_to(340, 240); cr.line_to(x0, 240); cr.close_path()
    cr.set_source_rgb(*base); cr.fill()
    cr.move_to(px - 12, py); cr.line_to(px + 12, py)
    cr.line_to(px + 26, py + 22); cr.line_to(px + 16, py + 18); cr.line_to(px + 8, py + 26)
    cr.line_to(px - 2, py + 18); cr.line_to(px - 12, py + 26); cr.line_to(px - 20, py + 18)
    cr.line_to(px - 26, py + 22); cr.close_path()
    cr.set_source_rgb(*snow); cr.fill()


def torii(cr, x, y, h, col, dark):
    w = h * 0.9
    cr.set_source_rgb(*col)
    cr.rectangle(x - w * 0.36, y - h, h * 0.08, h); cr.fill()
    cr.rectangle(x + w * 0.28, y - h, h * 0.08, h); cr.fill()
    cr.rectangle(x - w * 0.45, y - h * 0.72, w * 0.9, h * 0.07); cr.fill()
    cr.move_to(x - w * 0.62, y - h * 0.98); cr.curve_to(x - w * 0.2, y - h * 0.90, x + w * 0.2, y - h * 0.90, x + w * 0.62, y - h * 0.98)
    cr.line_to(x + w * 0.58, y - h * 0.86); cr.curve_to(x + w * 0.2, y - h * 0.80, x - w * 0.2, y - h * 0.80, x - w * 0.58, y - h * 0.86)
    cr.close_path(); cr.set_source_rgb(*dark); cr.fill()
    cr.set_source_rgb(*col); cr.rectangle(x - w * 0.52, y - h * 0.86, w * 1.04, h * 0.06); cr.fill()


def sakura_branch(cr, wood, flower, centre, seed):
    random.seed(seed)
    cr.set_source_rgb(*wood); cr.set_line_cap(cairo.LINE_CAP_ROUND)
    pts = []
    for (x1, y1, x2, y2, x3, y3, w) in ((-10, 30, 40, 26, 92, 44, 6), (40, 26, 60, 10, 84, 6, 3), (60, 34, 70, 60, 56, 78, 3)):
        cr.move_to(x1, y1); cr.curve_to(x1 + 20, y1 - 4, x2, y2, x3, y3)
        cr.set_line_width(w); cr.stroke(); pts += [(x2, y2), (x3, y3)]
    for _ in range(26):
        bx, by = random.choice(pts + [(20, 28), (75, 38), (66, 66)])
        x, y = bx + random.uniform(-14, 14), by + random.uniform(-12, 12)
        r = random.uniform(3.5, 5.5)
        for k in range(5):
            ang = k * 2 * math.pi / 5
            cr.arc(x + r * 0.8 * math.cos(ang), y + r * 0.8 * math.sin(ang), r * 0.65, 0, 2 * math.pi)
            cr.set_source_rgb(*flower); cr.fill()
        cr.arc(x, y, r * 0.35, 0, 2 * math.pi); cr.set_source_rgb(*centre); cr.fill()


def seigaiha_hills(cr, c1, c2):
    cr.move_to(0, 198); cr.curve_to(80, 186, 200, 206, 320, 192); cr.line_to(320, 240); cr.line_to(0, 240)
    cr.set_source_rgb(*c1); cr.fill_preserve(); cr.save(); cr.clip()
    cr.set_line_width(1.2); cr.set_source_rgb(*c2)
    for row in range(8):
        for col in range(-1, 22):
            x = col * 16 + (8 if row % 2 else 0); y = 186 + row * 7
            for rr in (7, 4.5):
                cr.arc(x, y + 7, rr, math.pi, 2 * math.pi); cr.stroke()
    cr.restore()


def lantern(cr, x, y):
    g = cairo.RadialGradient(x, y, 2, x, y, 22)
    g.add_color_stop_rgba(0, 1, 0.6, 0.2, 0.55); g.add_color_stop_rgba(1, 1, 0.5, 0.1, 0)
    cr.set_source(g); cr.arc(x, y, 22, 0, 2 * math.pi); cr.fill()
    cr.set_source_rgb(0.1, 0.08, 0.1); cr.set_line_width(1); cr.move_to(x, 0); cr.line_to(x, y - 9); cr.stroke()
    cr.save(); cr.translate(x, y); cr.scale(7, 9); cr.arc(0, 0, 1, 0, 2 * math.pi); cr.restore()
    cr.set_source_rgb(0.92, 0.25, 0.15); cr.fill()
    cr.set_source_rgb(0.15, 0.1, 0.1); cr.rectangle(x - 4, y - 10, 8, 2); cr.fill(); cr.rectangle(x - 4, y + 8, 8, 2); cr.fill()
    cr.set_source_rgba(1, 0.85, 0.4, 0.7); cr.set_line_width(0.8)
    for dy in (-4, 0, 4):
        cr.move_to(x - 6, y + dy); cr.line_to(x + 6, y + dy); cr.stroke()


def bg_day(cr):
    g = cairo.LinearGradient(0, 0, 0, H)
    g.add_color_stop_rgb(0, 0.55, 0.78, 0.98)
    g.add_color_stop_rgb(0.65, 0.96, 0.90, 0.92)
    g.add_color_stop_rgb(1, 1.0, 0.86, 0.88)
    cr.set_source(g); cr.paint()
    # red rising sun
    cr.set_source_rgb(0.92, 0.25, 0.25); cr.arc(66, 112, 30, 0, 2 * math.pi); cr.fill()
    # streaky clouds
    cr.set_source_rgba(1, 1, 1, 0.8)
    for x, y, w in ((30, 128, 90), (200, 70, 80), (230, 82, 60)):
        cr.rectangle(x, y, w, 4); cr.fill()
    fuji(cr, (0.42, 0.55, 0.80), (0.98, 0.98, 1.0))
    torii(cr, 56, 200, 58, (0.86, 0.20, 0.16), (0.25, 0.12, 0.12))
    seigaiha_hills(cr, (0.48, 0.74, 0.62), (0.62, 0.86, 0.74))
    cr.save(); cr.translate(320, 0); cr.scale(-1, 1)
    sakura_branch(cr, (0.35, 0.22, 0.20), (1.0, 0.76, 0.85), (0.92, 0.38, 0.55), 5)
    cr.restore()
    random.seed(3)
    for _ in range(16):
        petal(cr, random.uniform(0, W), random.uniform(30, 200), random.uniform(2.5, 4), random.uniform(0, 3))
        cr.set_source_rgba(1, 0.70, 0.82, 0.9); cr.fill()


def bg_night(cr):
    g = cairo.LinearGradient(0, 0, 0, H)
    g.add_color_stop_rgb(0, 0.04, 0.05, 0.16)
    g.add_color_stop_rgb(0.75, 0.14, 0.12, 0.32)
    g.add_color_stop_rgb(1, 0.30, 0.16, 0.36)
    cr.set_source(g); cr.paint()
    random.seed(7)
    for _ in range(55):
        x, y = random.uniform(0, W), random.uniform(0, 160)
        cr.set_source_rgba(1, 1, 0.9, random.uniform(0.4, 1)); cr.arc(x, y, random.choice((0.6, 0.9, 1.2)), 0, 2 * math.pi); cr.fill()
    # full moon with glow
    gl = cairo.RadialGradient(70, 100, 10, 70, 100, 50)
    gl.add_color_stop_rgba(0, 1, 0.95, 0.75, 0.35); gl.add_color_stop_rgba(1, 1, 0.95, 0.75, 0)
    cr.set_source(gl); cr.arc(70, 100, 50, 0, 2 * math.pi); cr.fill()
    cr.set_source_rgb(1.0, 0.96, 0.80); cr.arc(70, 100, 24, 0, 2 * math.pi); cr.fill()
    fuji(cr, (0.12, 0.14, 0.32), (0.55, 0.60, 0.80))
    torii(cr, 56, 200, 58, (0.45, 0.12, 0.14), (0.08, 0.05, 0.08))
    seigaiha_hills(cr, (0.08, 0.09, 0.22), (0.16, 0.18, 0.36))
    cr.save(); cr.translate(320, 0); cr.scale(-1, 1)
    sakura_branch(cr, (0.10, 0.07, 0.10), (0.70, 0.45, 0.62), (0.45, 0.20, 0.35), 5)
    cr.restore()
    for x, y in ((236, 70), (262, 56), (288, 74)):
        lantern(cr, x, y)
    random.seed(11)
    for _ in range(10):  # fireflies
        x, y = random.uniform(20, 300), random.uniform(150, 200)
        f = cairo.RadialGradient(x, y, 0, x, y, 4)
        f.add_color_stop_rgba(0, 1, 1, 0.5, 0.9); f.add_color_stop_rgba(1, 1, 1, 0.5, 0)
        cr.set_source(f); cr.arc(x, y, 4, 0, 2 * math.pi); cr.fill()


def meter(cr, x, level, peak):
    n, bw, bh, gap = 15, 14, 6, 3
    y0 = 188
    for i in range(n):
        y = y0 - i * (bh + gap)
        if i < level:
            c = (0.35, 0.85, 0.45) if i < 9 else (1.0, 0.80, 0.20) if i < 12 else (1.0, 0.30, 0.30)
        elif i == peak:
            c = (1, 1, 1)
        else:
            c = (0.09, 0.16, 0.23)
        cr.set_source_rgb(*c); cr.rectangle(x, y, bw, bh); cr.fill()


def mock(name, bgfn, emo, status, sub):
    s = cairo.ImageSurface(cairo.FORMAT_RGB24, W, H); cr = cairo.Context(s)
    bgfn(cr)
    # top bar
    cr.set_source_rgba(0, 0, 0, 0.45); cr.rectangle(0, 0, W, 24); cr.fill()
    cr.select_font_face("DejaVu Sans", 0, 1); cr.set_font_size(13); cr.set_source_rgb(1, 1, 1)
    cr.move_to(8, 17); cr.show_text(status)
    cr.move_to(250, 17); cr.show_text("09:25")
    for i in range(4):  # wifi bars
        cr.rectangle(300 + i * 4, 18 - i * 3, 3, 2 + i * 3); cr.fill()
    # meters
    meter(cr, 8, 10, 12); meter(cr, 298, 6, 8)
    cr.set_font_size(9); cr.move_to(6, 56); cr.show_text("MIC"); cr.move_to(296, 56); cr.show_text("SPK")
    # heroine
    img = cairo.ImageSurface.create_from_png(f"png150/{emo}.png")
    cr.set_source_surface(img, (W - 150) / 2, 28); cr.paint()
    # subtitles bar
    cr.set_source_rgba(0, 0, 0, 0.6); cr.rectangle(0, 200, W, 40); cr.fill()
    cr.select_font_face("DejaVu Sans", 0, 0); cr.set_font_size(13); cr.set_source_rgb(1, 1, 1)
    for i, line in enumerate(sub):
        ext = cr.text_extents(line); cr.move_to((W - ext[2]) / 2, 216 + i * 17); cr.show_text(line)
    s.write_to_png(f"{OUT}/{name}")


mock("mock_day.png", bg_day, "happy", "Говорю…", ["Привіт! Сьогодні сонячно,", "+3 °C, вітер слабкий."])
mock("mock_night.png", bg_night, "sleepy", "Очікую", ["Скажи «Alexa», щоб розбудити мене"])

from PIL import Image
a, b = Image.open(f"{OUT}/mock_day.png"), Image.open(f"{OUT}/mock_night.png")
sh = Image.new("RGB", (W * 2 * 2 + 30, H * 2 + 20), (20, 20, 28))
sh.paste(a.resize((W * 2, H * 2), Image.NEAREST), (10, 10)); sh.paste(b.resize((W * 2, H * 2), Image.NEAREST), (W * 2 + 20, 10))
sh.save(f"{OUT}/screen_mockup.png")
