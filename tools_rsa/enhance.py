import sys
from PIL import Image, ImageEnhance
import os
SAT, CON = float(os.environ.get("SAT", 1.45)), float(os.environ.get("CON", 1.25))
def enh(src, dst):
    im = Image.open(src).convert("RGBA")
    a = im.getchannel("A")
    rgb = im.convert("RGB")
    rgb = ImageEnhance.Color(rgb).enhance(SAT)
    rgb = ImageEnhance.Contrast(rgb).enhance(CON)
    out = rgb.convert("RGBA"); out.putalpha(a); out.save(dst)
if __name__ == "__main__":
    enh(sys.argv[1], sys.argv[2])
