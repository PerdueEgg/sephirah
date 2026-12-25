#!/usr/bin/env python3
"""Makes port/text/letters.h, the narrow letters for texts in Latin letters, from Liberation Sans (SIL Open Font License) at 12 dots: python tools/letters.py LiberationSans-Regular.ttf"""
import os, sys
from PIL import Image, ImageDraw, ImageFont
F = ImageFont.truetype(sys.argv[1], 12); BASE = 12          # the line that the letters stand on
out = ['/* made by tools/letters.py from Liberation Sans, (c) Red Hat, SIL Open Font License 1.1: third_party/liberation-LICENSE. How wide, then 16 lines (the highest bit is at the left) */',
       'static const unsigned short letters[95][17] = {']
for c in range(32, 127):
    m = Image.new('1', (16, 16)); d = ImageDraw.Draw(m); d.fontmode = '1'; d.text((1, BASE), chr(c), font=F, fill=1, anchor='ls')
    rows = [sum(0x8000 >> x for x in range(16) if m.getpixel((x, y))) for y in range(16)]
    if c == 48: rows[7] = rows[6]                # (0 comes out with a bump, and 4 too wide)
    if c == 52: rows[9] &= ~0x100
    # as close to the left as it goes: one dot is for the dark edge
    left = min((x for r in rows for x in range(16) if r & 0x8000 >> x), default=1); right = max((x for r in rows for x in range(16) if r & 0x8000 >> x), default=2)
    wide = right - left + 2 if c > 32 else 4
    if chr(c).isdigit(): wide = 7                 # numbers stand under each other
    rows = [(r << left - 1 if left else r >> 1) & 0xffff for r in rows]
    out.append('    {%d, %s},%s' % (wide, ', '.join('0x%x' % r if r else '0' for r in rows), '    /* %s */' % chr(c) if c not in (32, 92) else ''))
out.append('};')
open(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'port', 'text', 'letters.h'), 'w').write('\n'.join(out) + '\n')
