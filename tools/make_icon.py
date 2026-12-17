#!/usr/bin/env python3
"""icon.png: FruitChat's home icon, our own drawing: an orange as a speech bubble, with three lines of chat in it."""
import os
from PIL import Image, ImageDraw
S = 1024; im = Image.new('RGB', (S, S)); d = ImageDraw.Draw(im)
for y in range(S): k = y / S; d.line([(0, y), (S, y)], fill=(int(28 + 18 * k), int(54 + 30 * k), int(92 + 60 * k)))
d.polygon([(300, 700), (250, 900), (470, 780)], fill=(255, 150, 40))
d.ellipse((170, 210, 854, 824), fill=(255, 150, 40)); d.ellipse((206, 244, 818, 790), fill=(255, 174, 74))
d.polygon([(520, 220), (560, 110), (720, 84), (668, 196)], fill=(92, 190, 96)); d.line([(512, 226), (680, 110)], fill=(52, 140, 62), width=14)
for y, w, c in ((390, 360, (255, 255, 255)), (500, 440, (255, 244, 224)), (610, 260, (255, 255, 255))): d.rounded_rectangle((296, y, 296 + w, y + 56), 28, fill=c)
im.resize((256, 256), Image.LANCZOS).save(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'icon.png'))
