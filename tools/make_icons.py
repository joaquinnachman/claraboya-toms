# Arma los íconos de Claraboya Toms: la claraboya bordó + un tom. Uso: python3 tools/make_icons.py
from PIL import Image, ImageDraw
B = 'Resources/brand/'
src = Image.open(B + 'forma-claraboya-bordo.png').convert('RGB')
r, g, b = src.split()
a = g.point(lambda v: max(0, min(255, int((242 - v) / 236 * 255))))
mark = Image.new('RGBA', src.size, (98, 9, 10, 0)); mark.putalpha(a); mark = mark.crop(a.point(lambda v: 255 if v > 20 else 0).getbbox())

def tom(S):
    s = S * 4; im = Image.new('RGBA', (s, s), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    dark, mid, white = (31, 36, 38, 255), (138, 147, 150, 255), (242, 242, 242, 255)
    top, bot, eh = int(s * .26), int(s * .74), int(s * .19)
    d.ellipse([s * .06, bot - eh, s * .94, bot + eh], fill=dark); d.rectangle([s * .06, top, s * .94, bot], fill=dark)
    for x in (.22, .5, .78):
        d.rounded_rectangle([s * (x - .025), s * .47, s * (x + .025), s * .78], radius=s * .02, fill=mid)
    d.ellipse([s * .03, top - eh, s * .97, top + eh], fill=mid); d.ellipse([s * .09, top - eh * .78, s * .91, top + eh * .78], fill=white)
    return im.resize((S, S), Image.LANCZOS)

def icon(S):
    s = S * 2; im = Image.new('RGBA', (s, s), (0, 0, 0, 0)); d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, s - 1, s - 1], radius=int(s * .2), fill=(242, 242, 242, 255))
    m = mark.copy(); m.thumbnail((int(s * .7), int(s * .7)), Image.LANCZOS); im.alpha_composite(m, (int(s * .12), int(s * .12)))
    t = int(s * .5); x = y = int(s * .45); halo = int(s * .025)
    d.rounded_rectangle([x - halo, y + int(t * .02), x + t + halo, y + t], radius=int(t * .28), fill=(242, 242, 242, 255))
    im.alpha_composite(tom(t), (x, y)); return im.resize((S, S), Image.LANCZOS)

big = icon(1024); big.save(B + 'icono-1024.png'); icon(256).save(B + 'icono-chico-256.png')
big.save(B + 'icono.ico', sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)])
m = mark.copy(); m.thumbnail((96, 96), Image.LANCZOS); m.save(B + 'marca.png')
