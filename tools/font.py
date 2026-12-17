#!/usr/bin/env python3
"""build/font_data.h: DejaVu Sans as pictures of its letters, for the chat page the app draws itself (draw/text.c).

Three sizes, regular and bold. Latin, Greek, Cyrillic, Vietnamese, punctuation, currency, arrows, boxes and blocks, and
Braille (chat art). One byte of coverage a pixel, only the letter's own box.

  font.py out.h"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

DIR = os.environ.get('FONT_DIR', '/usr/share/fonts/truetype/dejavu')
SIZES = (13, 15, 18)
TEXT = [(0x20, 0x7E), (0xA1, 0xAC), (0xAE, 0x24F), (0x250, 0x2AF), (0x2B0, 0x2FF), (0x370, 0x3FF), (0x400, 0x482), (0x48A, 0x52F), (0x1E00, 0x1EFF),
        (0x2010, 0x2027), (0x2030, 0x205E), (0x20A0, 0x20BF), (0x2100, 0x214F)]
SIGNS = [(0x2070, 0x209F), (0x2190, 0x21FF), (0x2200, 0x22FF), (0x2300, 0x2328), (0x2460, 0x2473), (0x2500, 0x25FF), (0x2600, 0x26FF), (0x2701, 0x27BF), (0x2800, 0x28FF), (0xFFFD, 0xFFFD)]


def glyph(font, ch):
    """-> (advance, left, top above the baseline, width, height, pixels)"""
    im = Image.new('L', (96, 96), 0)
    ImageDraw.Draw(im).text((32, 48), ch, font=font, fill=255, anchor='ls')
    box = im.getbbox(); adv = int(round(font.getlength(ch)))
    if not box: return adv, 0, 0, 0, 0, b''
    return adv, box[0] - 32, 48 - box[1], box[2] - box[0], box[3] - box[1], im.crop(box).tobytes()


def main():
    with open(sys.argv[1], 'w') as f:
        f.write('// made by tools/font.py from DejaVu Sans (see README: Fonts): do not edit\n')
        total = 0; faces = []
        for size in SIZES:
            for bold in (0, 1):
                font = ImageFont.truetype(os.path.join(DIR, 'DejaVuSans-Bold.ttf' if bold else 'DejaVuSans.ttf'), size, layout_engine=ImageFont.Layout.BASIC)
                none = glyph(font, '￿')
                n = 'F%d%s' % (size, 'B' if bold else 'R'); data = bytearray(); rows = []
                for a, b in sorted(TEXT + ([] if bold else SIGNS)):
                    for c in range(a, b + 1):
                        g = glyph(font, chr(c))
                        if g == none: continue                       # (the font doesn't have it)
                        rows.append((c, g[0], g[1], g[2], g[3], g[4], len(data))); data += g[5]
                f.write('static const uint8_t %s_PX[%d] =\n' % (n, len(data) + 1))
                for i in range(0, len(data), 64): f.write(' "' + ''.join('\\%03o' % v for v in data[i:i + 64]) + '"\n')
                f.write(';\nstatic const font_glyph %s_G[] = {\n' % n)
                for i in range(0, len(rows), 6): f.write(' ' + ''.join('{%d,%d,%d,%d,%d,%d,%d},' % r for r in rows[i:i + 6]) + '\n')
                f.write('};\n'); total += len(data)
                up, down = font.getmetrics(); faces.append((n, len(rows), up, down))
        f.write('static const font_face FACES[%d] = {\n' % len(faces))
        for n, k, up, down in faces: f.write(' {%s_G, %s_PX, %d, %d, %d},\n' % (n, n, k, up, down))
        f.write('};\n')
    print('%d faces, %d letters, %d bytes' % (len(faces), sum(x[1] for x in faces), total))


main()
