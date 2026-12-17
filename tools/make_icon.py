#!/usr/bin/env python3
"""icon.png: FruitChat's home icon, our own drawing, a wink at Twitch's: a purple plum that is also a boxy speech bubble,
with two bars for eyes."""
import os
from PIL import Image, ImageDraw, ImageFilter, ImageChops
S = 1024; HERE = os.path.dirname(os.path.abspath(__file__))
def draw():
    im = Image.new('RGB', (S, S)); d = ImageDraw.Draw(im)
    top, bot = ((44, 22, 84), (24, 12, 48))
    for y in range(S): k = y / S; d.line([(0, y), (S, y)], fill=tuple(int(p + (q - p) * k) for p, q in zip(top, bot)))
    rim, face, eye = ((112, 48, 214), (160, 92, 255), (255, 255, 255))
    def body(g, c):     # the bubble: a plump box with a cut-off tail; g: how much smaller
        d.rounded_rectangle((176 + g, 262 + g, 848 - g, 800 - g), 190 - g * .6, fill=c)
    d.polygon([(330, 780), (330, 930), (400, 930), (560, 780)], fill=rim); body(0, rim)
    d.polygon([(372, 740), (372, 862), (500, 740)], fill=face); body(44, face)
    hi = Image.new('L', (S, S)); ImageDraw.Draw(hi).ellipse((250, 320, 470, 440), fill=110); im.paste((225, 195, 255), mask=hi.filter(ImageFilter.GaussianBlur(26))); d = ImageDraw.Draw(im)
    for x in (430, 606): d.rounded_rectangle((x - 2, 420, x + 70, 630), 14, fill=eye)
    d.line([(512, 300), (506, 216), (536, 130)], fill=(96, 62, 40), width=34, joint='curve')
    leaf = Image.new('L', (S, S)); m = Image.new('L', (S, S)); ImageDraw.Draw(leaf).ellipse((500, 60, 860, 420), fill=255); ImageDraw.Draw(m).ellipse((540, -120, 900, 240), fill=255)
    im.paste((96, 208, 110), mask=ImageChops.multiply(leaf, m)); d = ImageDraw.Draw(im); d.line([(545, 222), (812, 112)], fill=(44, 140, 66), width=14)
    return im.resize((256, 256), Image.LANCZOS)
draw().save(os.path.join(HERE, '..', 'icon.png'))
