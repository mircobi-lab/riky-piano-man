#!/usr/bin/env python3
"""Icona di Riky Piano Man sulla griglia delle icone macOS (linee guida Apple):
forma 824 su tela 1024, angoli di raggio 185, margine trasparente e ombra morbida sotto.
Disegnata a 4x e ridotta con Lanczos. Uso: python3 icons/make_icon.py  (scrive icons/riky-1024.png)"""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, '..', 'MBStudioUI', 'fonts', 'BebasNeue-Regular.ttf')
S = 4                       # disegno a 4x
W = 1024 * S
SIDE, RADIUS = 824 * S, 185 * S
X0 = Y0 = (W - SIDE) // 2   # 100 px di margine a 1x

def hexc(h, a=255):
    h = h.lstrip('#'); return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), a)

def rounded_mask(box, r):
    m = Image.new('L', (W, W), 0)
    ImageDraw.Draw(m).rounded_rectangle(box, r, fill=255)
    return m

img = Image.new('RGBA', (W, W), (0, 0, 0, 0))
box = (X0, Y0, X0 + SIDE, Y0 + SIDE)

# ombra morbida sotto la forma, come le icone di sistema
shadow = Image.new('RGBA', (W, W), (0, 0, 0, 0))
ImageDraw.Draw(shadow).rounded_rectangle((X0, Y0 + 12 * S, X0 + SIDE, Y0 + SIDE + 12 * S), RADIUS, fill=(0, 0, 0, 120))
img = Image.alpha_composite(img, shadow.filter(ImageFilter.GaussianBlur(14 * S)))

# telaio: gradiente verticale dei token MBStudio
grad = Image.new('RGBA', (W, W))
gd = ImageDraw.Draw(grad)
top, bot = hexc('#1d1e20'), hexc('#0a0a0b')
for y in range(Y0, Y0 + SIDE):
    t = (y - Y0) / SIDE
    gd.line([(0, y), (W, y)], fill=tuple(int(top[i] + (bot[i] - top[i]) * t) for i in range(3)) + (255,))
chassis = Image.new('RGBA', (W, W), (0, 0, 0, 0))
chassis.paste(grad, (0, 0), rounded_mask(box, RADIUS))
img = Image.alpha_composite(img, chassis)

# bordo #34363a che sfuma verso il basso: stacca la sagoma sugli sfondi scuri
edge = Image.new('RGBA', (W, W), (0, 0, 0, 0))
ImageDraw.Draw(edge).rounded_rectangle(box, RADIUS, outline=hexc('#4a4d52'), width=3 * S)
fade = Image.new('L', (W, W), 0)
fd = ImageDraw.Draw(fade)
for y in range(Y0, Y0 + SIDE):
    fd.line([(0, y), (W, y)], fill=int(255 * max(0.0, 1.0 - (y - Y0) / (SIDE * .85))))
edge.putalpha(Image.composite(edge.getchannel('A'), Image.new('L', (W, W), 0), fade))
img = Image.alpha_composite(img, edge)

d = ImageDraw.Draw(img)
def px(fx, fy):             # coordinate relative alla forma (0..1)
    return X0 + fx * SIDE, Y0 + fy * SIDE

# tastiera: un'ottava stilizzata, tasti bianchi con le linee, neri sopra
kx0, ky0 = px(.15, .14); kx1, ky1 = px(.85, .46)
d.rounded_rectangle((kx0, ky0, kx1, ky1), 30 * S, fill=hexc('#f3f3f1'))
whites = 7
ww = (kx1 - kx0) / whites
for i in range(1, whites):
    x = kx0 + i * ww
    d.line([(x, ky0 + 18 * S), (x, ky1 - 18 * S)], fill=hexc('#0b0b0c'), width=int(7 * S))
bw, bh = ww * .62, (ky1 - ky0) * .6
for i in (1, 2, 4, 5, 6):
    cx = kx0 + i * ww
    d.rounded_rectangle((cx - bw / 2, ky0, cx + bw / 2, ky0 + bh), 8 * S, fill=hexc('#0b0b0c'))

# LED blu acceso sull'ultimo tasto, con alone
lx, ly = kx0 + 6.5 * ww, ky1 - 50 * S
glow = Image.new('RGBA', (W, W), (0, 0, 0, 0))
ImageDraw.Draw(glow).ellipse((lx - 34 * S, ly - 34 * S, lx + 34 * S, ly + 34 * S), fill=hexc('#3d8bff', 150))
img = Image.alpha_composite(img, glow.filter(ImageFilter.GaussianBlur(10 * S)))
d = ImageDraw.Draw(img)
d.ellipse((lx - 15 * S, ly - 15 * S, lx + 15 * S, ly + 15 * S), fill=hexc('#3d8bff'))
d.ellipse((lx - 6 * S, ly - 9 * S, lx + 3 * S, ly), fill=hexc('#a9ccff'))

# RIKY in Bebas, stampato bianco
f = ImageFont.truetype(FONT, int(196 * S))
cx, cy = px(.5, .645)
d.text((cx, cy), 'RIKY', font=f, fill=hexc('#f3f3f1'), anchor='mm')

# badge PIANO MAN bordato
fb = ImageFont.truetype(FONT, int(76 * S))
bx0, by0 = px(.24, .80); bx1, by1 = px(.76, .925)
d.rounded_rectangle((bx0, by0, bx1, by1), 10 * S, outline=hexc('#f3f3f1'), width=int(5 * S))
d.text(((bx0 + bx1) / 2, (by0 + by1) / 2 + 2 * S), 'PIANO MAN', font=fb, fill=hexc('#f3f3f1'), anchor='mm')

out = img.resize((1024, 1024), Image.LANCZOS)
out.save(os.path.join(HERE, 'riky-1024.png'))
# prove a misure piccole e su fondi diversi (non entrano nel progetto)
if os.environ.get('RIKY_ICON_PREVIEW'):
    sheet = Image.new('RGBA', (3 * 560, 300), (0, 0, 0, 0))
    for k, bg in enumerate(('#f2f2f2', '#8a8a8a', '#1a1a1a')):
        tile = Image.new('RGBA', (560, 300), hexc(bg)); x = 10
        for size in (256, 128, 64, 32, 16):
            tile.alpha_composite(out.resize((size, size), Image.LANCZOS), (x, 20)); x += size + 12
        sheet.alpha_composite(tile, (k * 560, 0))
    sheet.save(os.environ['RIKY_ICON_PREVIEW'])
