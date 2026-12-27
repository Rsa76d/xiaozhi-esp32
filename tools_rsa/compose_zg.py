# Compose ZerGint's layered anime face (CC BY-NC 4.0, (c) ZerGint) into our 21 xiaozhi emotions.
import json, os, sys
from PIL import Image, ImageDraw, ImageFilter, ImageEnhance

SRC = sys.argv[1]          # anime_face_assets dir (read-only)
OUT = sys.argv[2]
SIZE = int(sys.argv[3]) if len(sys.argv) > 3 else 150
os.makedirs(OUT, exist_ok=True)
M = json.load(open(os.path.join(SRC, "manifest.json")))
A = M["assets"]
cache = {}

def img(rel):
    if rel not in cache:
        cache[rel] = Image.open(os.path.join(SRC, rel)).convert("RGBA")
    return cache[rel]

def pos(rel, default=None):
    if rel in A: return tuple(A[rel]["xy"])
    return default

def paste(canvas, rel, xy=None, dx=0, dy=0, alpha=1.0):
    im = img(rel)
    if alpha < 1.0:
        im = im.copy(); im.putalpha(im.getchannel("A").point(lambda v: int(v * alpha)))
    x, y = xy or pos(rel)
    canvas.alpha_composite(im, (x + dx, y + dy))

MOUTH_XY = (103, 155)
LID_L, LID_R = (44, 88), (138, 88)

def face(lid=0, lid_r=None, smile=False, iris_dx=0, mouth="mouth/mouth_0_closed.png", brow_dy=0,
         blush=False, tears=False, sweat=False, heart=False, sparkle=False, irritation=False, angry_lids=0):
    c = img("base_240.png").copy()
    for side in ("left", "right"):
        white = img(f"eyes/eye_white_{side}.png")
        wx, wy = pos(f"eyes/eye_white_{side}.png")
        # iris clipped by the eye-white alpha
        layer = Image.new("RGBA", c.size, (0, 0, 0, 0))
        ix, iy = pos(f"eyes/iris_{side}.png")
        layer.alpha_composite(img(f"eyes/iris_{side}.png"), (ix + iris_dx, iy))
        mask = Image.new("L", c.size, 0); mask.paste(white.getchannel("A"), (wx, wy))
        c.alpha_composite(white, (wx, wy))
        layer.putalpha(Image.composite(layer.getchannel("A"), Image.new("L", c.size, 0), mask))
        c.alpha_composite(layer)
        lxy = LID_L if side == "left" else LID_R
        n = lid if (side == "left" or lid_r is None) else lid_r
        if smile:
            c.alpha_composite(img(f"eyes/eye_smile_{side}.png"), lxy)
        elif angry_lids:
            c.alpha_composite(img(f"eyes/angry2_blink_{side}_{angry_lids}.png"), lxy)
        else:
            c.alpha_composite(img(f"eyes/eyelid_{side}_{n}.png"), lxy)
    c.alpha_composite(img(mouth), MOUTH_XY)
    for side in ("left", "right"):
        paste(c, f"brows/brow_{side}.png", dy=brow_dy)
    if tears:
        paste(c, "tears/tear_left.png", dy=2); paste(c, "tears/tear_right.png", dy=2)
    if blush:
        paste(c, "blush/blush_left.png"); paste(c, "blush/blush_right.png")
    if sweat: paste(c, "effects/sweat_right.png")
    if heart: paste(c, "effects/heart.png")
    if sparkle: paste(c, "effects/sparkle.png")
    if irritation: paste(c, "effects/irritation.png")
    return c

H, MO = "mouth/", "mouth/"
EMO = {
    "neutral": dict(),
    "happy": dict(smile=True, mouth=H + "mouth_open_smile.png", blush=True, sparkle=True),
    "laughing": dict(smile=True, mouth=H + "happy_wide.png", blush=True, sparkle=True),
    "funny": dict(smile=True, mouth=H + "mouth_tongue.png", sparkle=True),
    "sad": dict(lid=1, mouth=H + "mouth_sad.png", brow_dy=1),
    "crying": dict(lid=2, mouth=H + "mouth_crying.png", tears=True, brow_dy=1),
    "angry": dict(angry_lids=1, mouth=H + "mouth_angry.png", irritation=True),
    "loving": dict(smile=True, mouth=H + "mouth_open_smile.png", blush=True, heart=True),
    "embarrassed": dict(lid=1, mouth=H + "mouth_0_closed.png", blush=True, sweat=True),
    "surprised": dict(mouth=H + "mouth_4_o.png", brow_dy=-1),
    "shocked": dict(mouth=H + "mouth_4_o.png", brow_dy=-1, sweat=True),
    "thinking": dict(lid=1, iris_dx=4, mouth=H + "mouth_1_small.png"),
    "winking": dict(lid=4, lid_r=0, mouth=H + "mouth_open_smile.png", sparkle=True),
    "cool": dict(lid=2, mouth=H + "happy_small.png"),
    "relaxed": dict(smile=True, mouth=H + "mouth_0_closed.png"),
    "delicious": dict(smile=True, mouth=H + "mouth_tongue.png", blush=True),
    "kissy": dict(lid=4, mouth=H + "mouth_4_o.png", blush=True, heart=True),
    "confident": dict(lid=1, mouth=H + "happy_small.png", sparkle=True),
    "sleepy": dict(lid=3, mouth=H + "mouth_yawn.png"),
    "silly": dict(iris_dx=-4, mouth=H + "mouth_tongue.png", sparkle=True),
    "confused": dict(iris_dx=-3, mouth=H + "mouth_1_small.png", sweat=True),
}
ANIM = {
    "anim_talk1": dict(mouth=H + "mouth_1_small.png"),
    "anim_talk2": dict(mouth=H + "mouth_3_wide.png"),
    "anim_blink": dict(lid=4),
    "anim_look_l": dict(iris_dx=-4),
    "anim_look_r": dict(iris_dx=4),
}

# soft rounded-square portrait mask, so the opaque square blends into our scene
mask = Image.new("L", (240, 240), 0)
ImageDraw.Draw(mask).rounded_rectangle((6, 6, 233, 233), radius=46, fill=255)
mask = mask.filter(ImageFilter.GaussianBlur(4))
SAT = float(os.environ.get("SAT", 1.5))

def finish(im):
    a = Image.composite(im.getchannel("A"), Image.new("L", im.size, 0), mask)
    rgb = ImageEnhance.Color(im.convert("RGB")).enhance(SAT)
    out = rgb.convert("RGBA"); out.putalpha(a)
    # v49: a bit smaller inside the box, so the close-cropped art does not look cut off
    inner = round(SIZE * 136 / 150)
    off = (SIZE - inner) // 2
    canvas = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    canvas.alpha_composite(out.resize((inner, inner), Image.LANCZOS), (off, off))
    return canvas

for name, spec in (ANIM if os.environ.get("ANIM") else EMO).items():
    finish(face(**spec)).save(os.path.join(OUT, name + ".png"))
print("done", OUT)
