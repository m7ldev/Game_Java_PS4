# Game Java - PS4 icon0.png (512x512) and pic1.png (1920x1080)
import os
# run from anywhere: paths are relative to the project folder
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
os.chdir(os.path.join(ROOT, "ps4"))
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import numpy as np
src = Image.open('../ps3/art/jar_icon_src.png').convert('RGBA')
F = '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'     # DejaVu Sans Bold, as on the PS3 art
def bg(w, h, cx, cy, r):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    d = np.sqrt(((xx - cx) / r) ** 2 + ((yy - cy) / r) ** 2)
    g = np.clip(1 - d, 0, 1) ** 1.6
    top = np.array([10, 24, 60]); glow = np.array([28, 70, 150])
    a = top[None, None, :] * (1 - g[..., None]) + glow[None, None, :] * g[..., None]
    t = (yy / h)[..., None]
    a = a * (1 - 0.35 * t)
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert('RGBA')
def shadowed(icon, size, blur=18):
    ic = icon.resize((size, size), Image.LANCZOS)
    sh = Image.new('RGBA', (size + 80, size + 80), (0, 0, 0, 0))
    a = ic.getchannel('A').point(lambda v: v * 150 // 255)
    blk = Image.new('RGBA', ic.size, (0, 0, 0, 255)); blk.putalpha(a)
    sh.alpha_composite(blk, (40, 52))
    sh = sh.filter(ImageFilter.GaussianBlur(blur))
    sh.alpha_composite(ic, (40, 40))
    return sh
# icon0: 512x512
ic = bg(512, 512, 256, 220, 360)
s = shadowed(src, 360, 14)
ic.alpha_composite(s, (256 - s.size[0] // 2, 196 - s.size[1] // 2))
d = ImageDraw.Draw(ic)
f = ImageFont.truetype(F, 62)
w1 = d.textlength('Game ', font=f); w2 = d.textlength('Java', font=f)
x = 256 - (w1 + w2) / 2
d.text((x, 410), 'Game ', font=f, fill=(255, 255, 255))
d.text((x + w1, 410), 'Java', font=f, fill=(158, 195, 255))
ic.convert('RGB').save('icon0.png', optimize=True)
# pic1: 1920x1080
p = bg(1920, 1080, 960, 420, 900)
s = shadowed(src, 420, 22)
p.alpha_composite(s, (960 - s.size[0] // 2, 380 - s.size[1] // 2))
d = ImageDraw.Draw(p)
f = ImageFont.truetype(F, 96)
w1 = d.textlength('Game ', font=f); w2 = d.textlength('Java', font=f)
x = 960 - (w1 + w2) / 2
d.text((x, 650), 'Game ', font=f, fill=(255, 255, 255))
d.text((x + w1, 650), 'Java', font=f, fill=(158, 195, 255))
f2 = ImageFont.truetype(F, 40)
t = 'Java ME games on PlayStation 4  •  M7L team'
d.text((960 - d.textlength(t, font=f2) / 2, 790), t, font=f2, fill=(190, 205, 230))
p.convert('RGB').save('pic1.png', optimize=True)
print("ok: ps4/icon0.png ps4/pic1.png")

