"""Makes port/text/letters.h, the letters of the English texts, from port/text/letters.txt (drawn for this project): a letter and how many rows are free above it, then its rows."""
import os
D = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'port', 'text')
TOP = 3                                         # rows above the capitals
glyphs, now = {}, None
for l in open(os.path.join(D, 'letters.txt')).read().split('\n'):
    p = l.split(' ')
    if len(p) == 2 and len(p[0]) == 1 and p[1].isdigit(): now = p[0]; glyphs[now] = (int(p[1]), [])
    elif l: assert not set(l) - set('#.'), l; glyphs[now][1].append(l)
glyphs[' '] = (0, ['...'])
o = ['/* made by tools/letters.py from letters.txt. How wide, then 16 lines (the highest bit is at the left) */', 'static const unsigned short letters[95][17] = {']
for c in map(chr, range(32, 127)):
    top, rows = glyphs.get(c, glyphs["'"]); wide = max(map(len, rows)); assert len({len(r) for r in rows}) == 1, c
    lines = [0] * 16
    for i, r in enumerate(rows): lines[TOP + top + i] = sum(0x4000 >> x for x, d in enumerate(r) if d == '#')
    o.append('    {%d, %s},%s' % (wide + 1, ', '.join('0x%x' % v if v else '0' for v in lines), '    /* %s */' % c if c not in '\\*/' else ''))
open(os.path.join(D, 'letters.h'), 'w', newline='\n').write('\n'.join(o) + '\n};\n')
