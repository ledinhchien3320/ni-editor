"""Regenerates the binary test fixtures in this folder (all synthetic, no third-party content)."""
from PIL import Image
import os
here = os.path.dirname(os.path.abspath(__file__))

# 400x200 stored image, bottom-left quadrant green, rest red, EXIF Orientation=6 (rotate 90 CW to display).
im = Image.new("RGB", (400, 200), (255, 0, 0))
im.paste((0, 255, 0), (0, 100, 200, 200))
exif = Image.Exif()
exif[0x0112] = 6
im.save(os.path.join(here, "exif_rot6.jpg"), quality=95, exif=exif.tobytes())

# 8x8 CMYK JPEG of pure red (C=0, M=100%, Y=100%, K=0).
Image.new("CMYK", (8, 8), (0, 255, 255, 0)).save(os.path.join(here, "cmyk_red.jpg"), quality=95)
