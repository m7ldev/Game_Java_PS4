# Game Java - PS3 ICON0/PIC1 and the menu icon (ps3/app_icon.h) from ps3/art/jar_icon_src.png
import os
# run from anywhere: paths are relative to the project folder
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
os.chdir(os.path.join(ROOT, "ps3"))
from PIL import Image, ImageDraw, ImageFont, ImageFilter
src = Image.open('art/jar_icon_src.png').convert('RGBA')
print('src', src.size, src.getbbox())
bb = src.getbbox(); icon = src.crop(bb)
B='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'; R='/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf'

# ICON0 320x176, transparent background, the icon centred
ic0 = Image.new('RGBA', (320, 176), (0, 0, 0, 0))
s = 168 / max(icon.size)
i0 = icon.resize((round(icon.width * s), round(icon.height * s)), Image.LANCZOS)
ic0.alpha_composite(i0, ((320 - i0.width) // 2, (176 - i0.height) // 2))
ic0.save('ICON0.PNG')

# PIC1 1920x1080: navy background, icon, title
W, H = 1920, 1080
pic = Image.new('RGBA', (W, H))
px = pic.load()
for y in range(H):
    t = y / H
    r, g, b = int(10 + 6 * (1 - t)), int(20 + 18 * (1 - t)), int(44 + 46 * (1 - t))
    for x in range(W):
        px[x, y] = (r, g, b, 255)
glow = Image.new('RGBA', (W, H), (0, 0, 0, 0))
ImageDraw.Draw(glow).ellipse((W/2-620, 120, W/2+620, 860), fill=(47, 123, 245, 70))
pic.alpha_composite(glow.filter(ImageFilter.GaussianBlur(120)))
s = 520 / max(icon.size)
i1 = icon.resize((round(icon.width * s), round(icon.height * s)), Image.LANCZOS)
sh = Image.new('RGBA', (W, H), (0, 0, 0, 0))
sh.paste((0, 0, 0, 120), (W//2 - i1.width//2 + 14, 150 + 22), i1.split()[3])
pic.alpha_composite(sh.filter(ImageFilter.GaussianBlur(18)))
pic.alpha_composite(i1, (W//2 - i1.width//2, 150))
d = ImageDraw.Draw(pic)
f1 = ImageFont.truetype(B, 120); f2 = ImageFont.truetype(R, 46)
tw = d.textlength('Game ', font=f1) + d.textlength('Java', font=f1)
x0 = W/2 - tw/2
d.text((x0, 760), 'Game ', font=f1, fill='white')
d.text((x0 + d.textlength('Game ', font=f1), 760), 'Java', font=f1, fill=(158, 195, 255))
d.text((W/2, 945), 'Java ME games on PlayStation 3  •  M7L team', font=f2, fill=(190, 205, 230), anchor='mm')
pic.convert('RGB').save('PIC1.PNG')

# small icon for the in-app header and the About screen
hi = icon.copy(); s = 128 / max(hi.size)
hi = hi.resize((round(hi.width * s), round(hi.height * s)), Image.LANCZOS)
hi.save('art/app_icon_128.png', optimize=True)
data = open('art/app_icon_128.png', 'rb').read()
open('app_icon.h', 'w').write('/* Game Java app icon (PNG) */\nstatic const unsigned char app_icon[] = {' + ','.join(map(str, data)) + '};\n')
print('ok', len(data))
