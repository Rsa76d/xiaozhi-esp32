# PNG -> xiaozhi "cbin" LVGL image (lv_image_dsc_t + pixels), RGB565 or RGB565A8, little endian
import struct, sys
from PIL import Image
import numpy as np

def cbin(png, out, alpha):
    im = Image.open(png).convert("RGBA")
    w, h = im.size
    a = np.asarray(im, dtype=np.uint16)
    rgb = ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)
    pix = rgb.astype("<u2").tobytes()
    cf = 0x12
    if alpha:
        pix += a[..., 3].astype(np.uint8).tobytes()
        cf = 0x14
    hdr = struct.pack("<III", 0x19 | (cf << 8), w | (h << 16), w * 2)
    dsc = hdr + struct.pack("<IIII", len(pix), 28, 0, 0)
    open(out, "wb").write(dsc + pix)

if __name__ == "__main__":
    cbin(sys.argv[1], sys.argv[2], sys.argv[3] == "a")
