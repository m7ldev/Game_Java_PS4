# Game Java - Arabic/English credits picture -> ps3/credits.png + ps3/credits_png.h
import os
# run from anywhere: paths are relative to the project folder
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
os.chdir(os.path.join(ROOT, "ps3"))
from PIL import Image, ImageDraw, ImageFont, features
print('raqm', features.check('raqm'))
B='/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf'
lines=[("تم تطوير التطبيق بواسطة: مشعل الوهيبي",36,(255,255,255)),
       ("فريق m7l team",32,(158,195,255)),
       ("Instagram: m7l.misoz",28,(225,232,245)),
       ("Telegram: m7lmisoz",28,(225,232,245)),
       ("Twitter: m7lmisoz",28,(225,232,245))]
W=760
rows=[]
for t,sz,col in lines:
    f=ImageFont.truetype(B,sz, layout_engine=ImageFont.Layout.RAQM)
    bb=f.getbbox(t, direction='rtl' if any('؀'<=c<='ۿ' for c in t) else None)
    rows.append((t,f,col,bb))
gap=10
H=sum((bb[3]-bb[1])+gap for _,_,_,bb in rows)+20
im=Image.new('RGBA',(W,H),(0,0,0,0)); d=ImageDraw.Draw(im)
y=10
for t,f,col,bb in rows:
    rtl=any('؀'<=c<='ۿ' for c in t)
    w=bb[2]-bb[0]; h=bb[3]-bb[1]
    d.text(((W-w)//2-bb[0], y-bb[1]), t, font=f, fill=col, direction='rtl' if rtl else None)
    y+=h+gap
im=im.crop(im.getbbox()); 
out=Image.new('RGBA',(im.width+8,im.height+8),(0,0,0,0)); out.alpha_composite(im,(4,4))
out.save('credits.png')
data=open('credits.png','rb').read()
open('credits_png.h','w').write('/* credits (Arabic + English), PNG */\nstatic const unsigned char credits_png[] = {'+','.join(map(str,data))+'};\n')
print(out.size)
