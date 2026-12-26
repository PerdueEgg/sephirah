"""Makes port/sdk/signs.h: the English names of the places on the screen between two floors, in letters like those of its "Next Floor". The letters are TeX Gyre Schola's (GUST Font License).
Needs Pillow, numpy, scipy and the font: python3 tools/signs.py texgyreschola-regular.otf"""
import os, sys, numpy as np
from PIL import Image, ImageFont, ImageDraw
from scipy import ndimage as nd
NAMES = [('outer', 'Outer World'), ('laboratory', 'Laboratory'), ('bottom', 'Bottom Layer')]
LEVELS = [0, 7, 12, 18, 23, 29]                 # how bright the picture's colors 0, 5, 4, 3, 2, 1 are
HIGH, BASE, CAPITAL, GAP, FAT, FINE = 32, 22, 15.6, 1.2, 0, 8
def draw(path, text):
    size = 400 * CAPITAL / -ImageFont.truetype(path, 400).getbbox('N', anchor='ls')[1]
    font = ImageFont.truetype(path, int(size * FINE + .5))
    wide = int(sum(font.getlength(c) / FINE + GAP for c in text) + 3) + 7 & ~7
    im = Image.new('L', (wide * FINE, HIGH * FINE)); d = ImageDraw.Draw(im); x = 1.5
    for c in text:
        d.text((x * FINE, BASE * FINE), c, fill=255, font=font, anchor='ls', stroke_width=int(FAT * FINE)); x += font.getlength(c) / FINE + GAP
    a = np.array(im) / 255.; y, x = np.mgrid[-FINE:FINE + 1, -FINE:FINE + 1]
    edge = nd.grey_dilation(a, footprint=y * y + x * x <= FINE * FINE)          # one dot wide, and darker
    small = lambda q: q.reshape(HIGH, FINE, -1, FINE).mean((1, 3))
    v = np.maximum(small(a) * 29, small(edge) * 17)
    return np.array([0, 5, 4, 3, 2, 1])[np.abs(v[..., None] - np.array(LEVELS)).argmin(-1)]
o = ['/* made by tools/signs.py: 32 lines each, a digit is a dot\'s color */']
for name, text in NAMES:
    q = draw(sys.argv[1], text)
    o += ['static const char sign_%s[] =     /* %s, %d tiles wide */' % (name, text, q.shape[1] // 8)] + ['    "%s"' % ''.join(map(str, r)) for r in q]
    o[-1] += ';'
    print(name, q.shape, len({q[y:y + 8, x:x + 8].tobytes() for y in range(0, 32, 8) for x in range(0, q.shape[1], 8)}))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'port', 'sdk', 'signs.h'), 'w', newline='\n').write('\n'.join(o) + '\n')
