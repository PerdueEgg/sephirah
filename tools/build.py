#!/usr/bin/env python3
"""Builds sephirah.exe with MinGW: python tools/build.py [--bits 64] [--sdl DIR]; and sephirah for Linux with GCC: python3 tools/build.py --linux

The game's own C comes from the decompilation (decomp/), as it is. The program keeps the console's memory at the console's addresses, filled from the player's
disc, and the game's code uses the variables and tables there. So every name of the game means an address in that memory:
  - a function of ours is linked under n_NAME;
  - whoever uses NAME gets the console's address of it (c_NAME), from the lists of names in decomp/config;
  - when a program file has been loaded, port/host/patch.c writes a jump to n_NAME over the original function there.
That way pointers to functions that come from the disc's tables work, and compare equal to the ones in the code.
"""
import argparse, concurrent.futures, glob, os, re, shutil, subprocess, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); D = os.path.join(ROOT, 'decomp'); OUT = os.path.join(ROOT, 'build')
CC = os.environ.get('SEPHIRAH_CC') or shutil.which('i686-w64-mingw32-gcc') or 'gcc'
NM = CC[:-3] + 'nm' if CC.endswith('gcc') else 'nm'
GAME = ('-DPORT -std=gnu99 -fgnu89-inline -w -O2 -g0 -fno-strict-aliasing -fwrapv -fno-builtin -fno-common -fno-inline -fno-ipa-cp -fno-ipa-sra -fno-ipa-ra -fno-ipa-icf -fno-ipa-pure-const '
        '-fno-ipa-reference -fno-ipa-modref -fno-ipa-vrp -fno-optimize-sibling-calls -fno-tree-loop-distribute-patterns -fno-delete-null-pointer-checks -fno-toplevel-reorder '
        '-mno-ms-bitfields -mstackrealign -fno-asynchronous-unwind-tables').split()
HOST = '-std=gnu99 -Wall -Wno-parentheses -O3 -msse2 -mfpmath=sse -mstackrealign -g0 -Werror=incompatible-pointer-types -Werror=int-conversion'.split()
# program file -> its list of names; the main program's names count everywhere
PROGRAMS = {'main': ('main',), 'game': ('main', 'game'), 'bright': ('main', 'bright'), 'movie': ('main', 'movie')}
# MOVIE.BIN is among the floor files, whose addresses are moved apart in the decompilation (decomp/tools/overlays.py): from, to, by how much
MOVED = {'movie': (0x81ffc200, 0x8204c200, 0x1f30000)}

MAIN = {}

# ---- 64 bits ----
# The game's side is compiled for x32: instructions of 64 bits, pointers of 4 bytes. Only Linux's GCC can do that, so what it makes is brought into the form of the 32-bit MinGW, which the rest
# of this file knows, and at last into that of the 64-bit one.
WIDE = False
LINUX = False
GAME_CC = os.environ.get('SEPHIRAH_GAME_CC') or 'gcc'
GAME_WIDE = '-mx32 -maddress-mode=short -fleading-underscore -fno-pic -fno-pie -mno-red-zone -fcf-protection=none -fno-stack-protector'.split()
# functions of the C library -> who does it there (port/wide/plain.c, port/host/plain.c)
LIBRARY = {**{n: 'plain_' + n for n in 'malloc memset memmove memcpy memcmp strlen strchr strcspn strstr strtoul atoi sprintf snprintf host_log'.split()},
           **{n: 'host_' + n for n in 'cosf sinf tanf atan2f floorf sqrtf fabsf pow'.split()}}

def as_mingw(asm):
    kinds = {m[1] for m in re.finditer(r'^\s*\.type\s+([\w.]+),\s*@function', asm, re.M)}; shown = set(re.findall(r'^\s*\.globl\s+([\w.]+)', asm, re.M)); mine = set(re.findall(r'^\s*\.local\s+([\w.]+)', asm, re.M)); out = []
    for l in asm.split('\n'):
        if re.match(r'\s*\.(ascii|string)', l): out.append(l); continue
        m = re.match(r'\s*\.type\s+([\w.]+)', l)
        if m:
            if m[1] in kinds and m[1] not in shown: out.append('\t.def\t%s;\t.scl\t3;\t.type\t32;\t.endef' % m[1])
            continue
        if re.match(r'\s*\.(size|local|ident|file)\b', l): continue
        l = re.sub(r'^(\s*)\.value\b', r'\1.word', re.sub(r'^(\s*)\.zero\b', r'\1.space', l))
        m = re.match(r'\s*\.section\s+([\w.\-]+)', l)
        if m:
            if m[1].startswith('.note'): continue
            l = '\t.text' if m[1].startswith('.text') else '\t.section .rdata,"dr"' if m[1].startswith('.rodata') else '\t.data'
        m = re.match(r'\s*\.comm\s+([\w.]+),(\d+),(\d+)', l)
        if m: l = ('\t.lcomm\t%s,%s,%d' if m[1] in mine else '\t.comm\t%s, %s, %d') % (m[1], m[2], int(m[3]) if m[1] in mine else int(m[3]).bit_length() - 1)
        out.append(re.sub(r'(?<![\w.])\.L(\w+)', r'L\1', l))
    return '\n'.join(out)

def as_linux(lines):
    """from the form of the 64-bit MinGW into that of Linux's assembler"""
    out = []
    for l in lines:
        if re.match(r'\s*\.def\b', l): continue
        if re.match(r'\s*\.section\s+\.rdata', l): l = '\t.section .rodata'
        m = re.match(r'\s*\.lcomm\s+([\w.$]+)\s*,\s*(\d+)\s*(?:,\s*(\d+))?', l)
        if m: out.append('\t.local\t' + m[1]); l = '\t.comm\t%s,%s,%s' % (m[1], m[2], m[3] or 16)
        else:
            m = re.match(r'\s*\.comm\s+([\w.$]+)\s*,\s*(\d+)\s*,\s*(\d+)', l)
            if m: l = '\t.comm\t%s,%s,%d' % (m[1], m[2], 1 << int(m[3]))
        l = re.sub(r'^(\s*(?:pushq|movq)\s+\$[ac]_[\w.]+(?:\+\d+)?)(?=\s*(?:,|$))', r'\1-4294967296', l)      # a number of 32 bits with a sign: the console's addresses are above 2 GB
        out.append(l)
    return out + ['\t.section .note.GNU-stack,"",@progbits']

def assemble(lines, obj):
    s = obj[:-2] + '.s'
    if WIDE:
        lines = [l if re.match(r'\s*\.(ascii|string|incbin)', l) else re.sub(r'(?<![\w.%])_(?=\w)', '', re.sub(r'(?<![\w.%])L(?=[A-Z]*\d|[A-Za-z0-9_]+_[A-Z]*\d+\b)', '.L', l)) for l in lines]
        # an address and a number that go around 4 GB together, which the linker does not do
        lines = [re.sub(r'movl(\s+\$c_\w+)\+(\d+), (%e(\w\w))$', lambda m: 'movl%s, %s\n\tleal\t%s(%%r%s), %s' % (m[1], m[3], m[2], m[4], m[3]) if int(m[2]) > 1 << 30 else m[0], l) for l in lines]
    if LINUX: lines = as_linux(lines)
    open(s, 'w').write('\n'.join(lines) + '\n'); run([CC, '-c', '-o', obj, s])

def run(a, **k):
    r = subprocess.run(a, capture_output=True, text=True, **k)
    if r.returncode: sys.exit(' '.join(a) + '\n' + r.stderr[-6000:])
    if r.stderr: print(r.stderr, file=sys.stderr, flush=True)       # warnings
    return r.stdout

def symbols(image):
    t = {}; lo, hi, by = MOVED.get(image, (0, 1 << 32, 0))
    for l in open(os.path.join(D, 'config', ('overlays' if by else image) + '.symbols'), encoding='utf-8'):
        m = re.match(r'(\w+)\s*=\s*0x([0-9a-f]+)', l)
        if not m: continue
        v = int(m[2], 16)
        if lo <= v < hi: t[m[1]] = v - by
        elif by and v < 0x81000000: t[m[1]] = v             # what the floor files share
    return t

def symbols_all(image):
    return {m[1]: int(m[2], 16) for m in re.finditer(r'^(\w+)\s*=\s*0x([0-9a-f]+)', open(os.path.join(D, 'config', image + '.symbols'), encoding='utf-8').read(), re.M)}

def source(path):
    """the unit without its few functions in MIPS assembly (port/sdk/game_asm.c has them), and with one habit of CodeWarrior written out"""
    s = open(path, encoding='utf-8').read()
    s = re.sub(r'^asm (\w[^\n{]*\)) \{\n.*?^\}\n', r'\1;\n', s, flags=re.S | re.M)
    s = re.sub(r'\*\(\(u8 \*\)to\)\+\+ = \*\(\(u8 \*\)from\)\+\+;', '*(*(u8 **)&to)++ = *(*(u8 **)&from)++;', s)
    if path.endswith('bf22.c'):                                 # rev_snow_master writes made[5]: on the console that is a free place of the stack, here the way back
        s = s.replace('BigEffect *made[2];', 'BigEffect *made[8];')
    return '#line 1 "%s"\n' % path.replace('\\', '/') + s

def console(image, n, at):
    """the name under which the console's address of n is linked; two programs can have different things of one name"""
    return 'c_' + n if image in ('main', 'sdk') or MAIN.get(n) == at else 'c_%s_%s' % (image, n)

def assembly(path):
    asm = run([GAME_CC if WIDE else CC, *([x for x in GAME if x not in ('-mno-ms-bitfields', '-mstackrealign')] + GAME_WIDE + WIDE_HEADERS if WIDE else GAME), '-DGAME_SIDE', '-DEITHER_SIDE=', '-D__declspec(x)=', '-I' + os.path.join(ROOT, 'port', 'override'), '-I' + os.path.join(ROOT, 'port', 'override', 'sdk'),
               '-I' + os.path.join(D, 'include'), '-I' + os.path.join(D, 'include', 'sdk'), '-I' + os.path.dirname(path), '-x', 'c', '-S', '-o', '-', '-'], input=source(path))
    return as_mingw(asm) if WIDE else asm

# ---- the floor files (port/floor_places.tsv, tools/places.py) ----

def floor_units():
    return [f for d in ('enemy', 'floor') for f in sorted(glob.glob(os.path.join(D, 'src', d, '*.c'))) if not re.match(r'movie|stest|train\.', os.path.basename(f))]

def floor_names():
    t = {}
    for n in ('main', 'game', 'overlays', 'scripts', 'floors'): t.update(symbols_all(n))
    return t

def floor_parts(path, names):
    """{function of the unit: the names it uses}"""
    asm = assembly(path); own = global_names(asm); t = {}; fn = None
    for l in asm.split('\n'):
        m = re.match(r'_(\w+):', l)
        if m and m[1] in own and m[1] in names: fn = m[1]; t[fn] = set(); continue
        if fn and not re.match(r'\s*\.(globl|def|comm|lcomm|ascii|string|file|ident)', l):
            t[fn] |= {n for n in re.findall(r'(?<![\w.])_([A-Za-z]\w*)', l) if n in names}
    return t

def floor_places():
    """{file: ({name: address}, [(function, address, {name: address})])}; the second one is for that function alone"""
    t = {}
    for l in open(os.path.join(ROOT, 'port', 'floor_places.tsv')):
        c = l.rstrip('\n').split('\t')
        if c[0] == 'file': t[c[1]] = now = ({}, [])
        elif len(c) == 2: now[0][c[0]] = int(c[1], 16)
        elif len(c) > 2: now[1].append((c[0], int(c[1], 16), {k: int(v, 16) for k, v in (x.split('=') for x in c[3:])}))
    return t

def chunks(asm):
    """[(function or None, is it for this unit alone, lines)]"""
    t = [(None, False, [])]
    for l in asm.split('\n'):
        m = re.match(r'\s*\.globl\s+_(\w+)', l) or re.match(r'\s*\.def\s+_(\w+);\s*\.scl\s+3;', l)
        if m: t.append((m[1], '.globl' not in l, ['\t.text']))
        t[-1][2].append(l)
    # constants (LC...) lie before the function that uses them, and several may use one: all of them go first
    first = t[0][2]
    for n, s, lines in t[1:]:
        i = 0
        while i < len(lines):
            if re.match(r'LC\d+:', lines[i]):
                k = i + 1
                while k < len(lines) and re.match(r'\s*\.(long|word|short|byte|ascii|string|space)', lines[k]): k += 1
                if k == i + 1 and not re.match(r'LC\d+:', (lines + [''])[k]): sys.exit('a constant without its contents: ' + repr(lines[i:k + 1]))
                first += ['\t.section .rdata,"dr"', '\t.align 16' if WIDE else '\t.align 4'] + lines[i:k]; del lines[i:k]
            else: i += 1
    return t

# Floor files whose creatures can live on other floors too (port/sdk/creatures.c). They are loaded into memory of our own, and have their functions once more, with the addresses there.
GUESTS = ['BF05_0', 'BF09_2', 'BF12', 'BF14', 'BF17', 'BF20_0', 'BF03', 'BF12F', 'BF15_0', 'TURO']
GUESTS_AT, GUEST_ROOM, FLOOR_AT, FLOOR_END = 0x80c00000, 0x40000, 0x8010e000, 0x80141800

def floor_file(name, places, parts, names, obj, by=0):
    """One floor file: a copy of every function that it has, each with the addresses of this file. parts: {function: (number of its unit, chunks)}"""
    first, functions = places; out = []; rows = []; absent = set(); addresses = set(); units = {}
    for fn, at, _ in functions:
        if fn in parts: units[parts[fn][0]] = parts[fn][1]
        else: absent.add(fn)
    def add(k, lines, own, mine, label):
        def name_of(m):
            n = m[1]
            if n == own: return label
            if n in statics[k]: return '_s_%s_%d_%s' % (name, k, n)
            v = mine.get(n, first.get(n, names.get(n)))
            if v is None and re.match(r'D\d+_8[0-9a-f]{7}$', n): v = int(n[-8:], 16)
            if v is None: return '_' + LIBRARY[n] if WIDE and n in LIBRARY else m[0]
            if v >= 0x81000000: absent.add(n); v = 0
            if by and FLOOR_AT <= v < FLOOR_END: v += by
            addresses.add(v); return '_a_%08x' % v
        for l in lines:
            if re.match(r'\s*\.(ascii|string)', l): out.append(l); continue
            if re.match(r'\s*\.(file|ident|def)', l): continue
            l = re.sub(r'(?<![\w.])L([A-Z]*\d+)\b', lambda m: 'L%s_%s' % ('%s_%d' % (name, k) if m[1][0] == 'C' else label, m[1]), l)
            out.append(re.sub(r'(?<![\w.])_([A-Za-z]\w*)', name_of, l))
    statics = {k: {n for n, s, _ in c if s} for k, c in units.items()}
    for k, c in units.items():
        for n, s, lines in c:
            if n is None: add(k, lines, None, {}, 'c')
            if s and n != 'code_before': add(k, lines, None, {}, 's%d_%s' % (k, n))
    for fn, at, mine in functions:
        if fn not in parts: continue
        k, c = parts[fn]; at += by; label = '_n_%s_%08x_%s' % (name, at, fn)
        for n, s, lines in c:
            if n == fn: add(k, lines, fn, mine, label)
        rows.append((at, label[3:], fn))
    assemble(out, obj)
    return rows, absent, addresses

def global_names(asm):
    return set(re.findall(r'^_(\w+):', asm, re.M)) & set(re.findall(r'^\s*\.globl\s+_(\w+)', asm, re.M)) - {'code_before'}

def game_unit(path, image, names, obj):
    """compiles one unit whose names are the console's"""
    asm = assembly(path)
    own = set(re.findall(r'^_(\w+):', asm, re.M)) | set(re.findall(r'^\s*\.(?:comm|lcomm)\s+_(\w+)', asm, re.M)); used = set(); defined = set()
    if image == 'game' and 'item_steps' in str(path): asm = asm.replace('_bag_item:', '\t.globl\t_bag_item\n_bag_item:')      # (bag_item.h: this copy is the one with an address)
    plain = own - set(re.findall(r'^\s*\.globl\s+_(\w+)', asm, re.M)) | {'code_before'}       # static: stays as it is
    pre = '_n_' if image in ('main', 'sdk') else '_n_%s_' % image
    def name(m):
        n = m[1]
        if WIDE and n in LIBRARY and n not in own and n not in names: return '_' + LIBRARY[n]
        if n in plain or n not in names: return m[0]
        used.add(n); return '_' + console(image, n, names[n])
    out = []
    for l in asm.split('\n'):
        if re.match(r'\s*\.(ascii|string|file|ident)', l): out.append(l); continue
        m = re.match(r'(_(\w+):|\s*\.(?:globl|def|comm|lcomm)\s+_(\w+))(.*)', l)
        if m:
            n = m[2] or m[3]
            if n in plain: pass
            elif n in own and n in names:
                if m[2]: defined.add(n)
                l = re.sub(r'\b_%s\b' % n, pre + n, l, count=1)
            elif n in names: l = re.sub(r'(?<![\w.])_(\w+)', name, l)
            out.append(l); continue
        out.append(re.sub(r'(?<![\w.])_([A-Za-z]\w*)', name, l))
    assemble(out, obj)
    return used, defined

def sides_checked(game, host):
    """64 bits: whatever one side calls on the other must be marked EITHER_SIDE (port/host/low.h). The tables of functions.c only hold addresses."""
    def symbols(objects):
        used, own = set(), set()
        for l in run([NM, *objects]).split('\n'):
            p = l.split()
            if len(p) == 2 and p[0] == 'U': used.add(p[1])
            elif len(p) == 3 and p[1] in 'TDBRC': own.add(p[2])
        return used, own
    marked = {'exact_open', 'options', 'settings', 'port_instead', 'place_fool_flame_away'}     # these are data
    for f in glob.glob(os.path.join(ROOT, 'port', '*', '*.[ch]')):
        for m in re.finditer(r'^\s*EITHER_SIDE\b([^;{]*)', re.sub(r'/\*.*?\*/', '', open(f, encoding='utf-8').read(), flags=re.S), re.M):
            marked |= set(re.findall(r'\b(\w+)\s*\(', m[1]))
    gu, go = symbols(game); hu, ho = symbols([x for x in host if not x.endswith('host_functions.o')])
    bad = {n for n in gu & ho | hu & go if n not in marked and n.replace('stgte_', '') not in marked and not n.startswith(('before_', 'restored_'))}
    if bad: sys.exit('called from the other side, but not marked EITHER_SIDE: ' + ' '.join(sorted(bad)))

def main():
    a = argparse.ArgumentParser(); a.add_argument('--sdl'); a.add_argument('--bits', type=int, default=32, choices=(32, 64)); a.add_argument('--linux', action='store_true'); a = a.parse_args()
    global WIDE, LINUX, CC, NM, OUT, HOST, WIDE_HEADERS
    if a.bits == 64 or a.linux:
        WIDE = True; CC = os.environ.get('SEPHIRAH_CC') or 'x86_64-w64-mingw32-gcc'; NM = CC[:-3] + 'nm'; OUT = os.path.join(ROOT, 'build64'); HOST = [x for x in HOST if x != '-mstackrealign'] + ['-mno-red-zone', '-fno-asynchronous-unwind-tables', '-fno-unwind-tables', '-Werror=int-to-pointer-cast', '-Werror=pointer-to-int-cast']
        # the headers of Linux's C library: all that is missing for x32 is an empty file
        w = os.path.join(OUT, 'headers'); os.makedirs(os.path.join(w, 'gnu'), exist_ok=True); open(os.path.join(w, 'gnu', 'stubs-x32.h'), 'w').close()
        WIDE_HEADERS = ['-isystem', w, '-isystem', '/usr/include/x86_64-linux-gnu']
    if a.linux:                                 # both sides hand over arguments the same way there
        LINUX = True; CC = os.environ.get('SEPHIRAH_CC') or 'gcc'; NM = 'nm'; OUT = os.path.join(ROOT, 'build-linux'); HOST = HOST + ['-fno-pic', '-fno-pie', '-fcf-protection=none', '-D_FILE_OFFSET_BITS=64', '-D_GNU_SOURCE', '-Werror=implicit-function-declaration', '-I' + os.path.join(ROOT, 'port', 'linux')]
        # an older system's C library to build against (its files under this folder), so that the program also runs there
        old = os.environ.get('SEPHIRAH_SYSROOT'); libraries = ['--sysroot=' + old, *[x + os.path.join(old, d, 'x86_64-linux-gnu') for x in ('-B', '-L') for d in ('usr/lib', 'lib')]] if old else []
        HOST = HOST + libraries[:1]
    HOST = HOST + ['-DEITHER_SIDE=' + ('__attribute__((sysv_abi))' if WIDE and not LINUX else ''), '-include', os.path.join(ROOT, 'port', 'host', 'low.h')]
    a.sdl = a.sdl or os.path.join(ROOT, 'third_party', 'SDL3', 'x86_64-linux' if LINUX else '%s-w64-mingw32' % ('x86_64' if WIDE else 'i686'))
    o = os.path.join(OUT, 'obj'); shutil.rmtree(o, ignore_errors=True); os.makedirs(o); jobs = []; have = {i: set() for i in PROGRAMS}; used = {}
    image = {i: dict(kv for f in files for kv in symbols(f).items()) for i, files in PROGRAMS.items()}
    MAIN.update(image['main'])
    for n, v in symbols('game').items():
        if not 0x800cc200 <= v < 0x80110000: image['movie'].setdefault(n, v)        # variables outside GAME.BIN
    # a function that is in several floor files, or twice in one, is in the decompilation once: where else MOVIE has it
    at_moved = {v: n for n, v in symbols_all('overlays').items()}; twins = {}
    for l in open(os.path.join(D, 'config', 'overlays.functions.tsv')):
        c = l.split('\t'); n = at_moved.get(int(c[0], 16)) if c[0][:2] == '0x' else None
        here = [int(x[6:], 16) for x in c[-1].split() if x.startswith('MOVIE:')] if n else []
        if here: twins[image['movie'].setdefault(n, here[0])] = here
    for i in PROGRAMS:
        for f in sorted(glob.glob(os.path.join(D, 'src', 'floor', 'movie*.c') if i == 'movie' else os.path.join(D, 'src', i, '*.c'))):
            if not re.search(r'(^|_)data(_|\.)', os.path.basename(f)): jobs.append((f, i, os.path.join(o, i + '_' + os.path.basename(f)[:-2] + '.o')))
    image['sdk'] = {**image['movie'], **image['game'], **image['bright'], **image['main']}; have['sdk'] = set()
    sdk = [(f, 'sdk', os.path.join(o, 'sdk_' + os.path.basename(f)[:-2] + '.o')) for f in sorted(glob.glob(os.path.join(ROOT, 'port', 'sdk', '*.c')) + (glob.glob(os.path.join(ROOT, 'port', 'wide', '*.c')) if WIDE else []))]
    with concurrent.futures.ThreadPoolExecutor() as ex:
        for (f, i, _), (u, d) in zip(jobs + sdk, ex.map(lambda j: game_unit(j[0], j[1], image[j[1]], j[2]), jobs + sdk)):
            for n in u: used[console(i, n, image[i][n])] = (n, image[i][n], i)
            have[i] |= d
    # what is to be written over the original functions once a program is loaded, and what is still missing
    code = {'main': (0x80010000, 0x8005e454), 'game': (0x800cc200, 0x800f35f4), 'bright': (0x8010e000, 0x8010fb20), 'movie': (0x800cc240, 0x800ddf08)}; t = []; decl = set(); missing = []
    have['main'] |= have['sdk']; ours = {image['sdk' if i == 'main' else i][n] for i in PROGRAMS for n in have[i]}
    for i in PROGRAMS:
        at = image['sdk' if i == 'main' else i]; rows = []
        for n in sorted(have['sdk'], key=lambda n: at.get(n, 0)):     # Sony's functions inside a program file
            if i != 'main' and code[i][0] <= at.get(n, 0) < code[i][1] and n not in MAIN: rows.append('    {0x%08x, (void *)n_%s, "%s"},' % (at[n], n, n)); ours.add(at[n])
        for n in sorted(have[i], key=lambda n: at[n]):
            if i == 'main' and n in have['sdk'] and n not in MAIN and at[n] >= 0x800cc200: decl.add(n); continue
            if any(lo <= at[n] < hi for lo, hi in code.values()): 
                f = n if i == 'main' else i + '_' + n; decl.add(f)
                for v in twins.get(at[n], [at[n]]) if i == 'movie' else [at[n]]: ours.add(v); rows.append('    {0x%08x, (void *)n_%s, "%s"},' % (v, f, n))
        for n, v, by in sorted(used.values(), key=lambda t: t[1]):
            if (i == 'main' or by == i) and code[i][0] <= v < code[i][1] and v not in ours: ours.add(v); rows.append('    {0x%08x, 0, "%s"},' % (v, n)); missing.append(n)
        t.append('const PortFunction port_functions_%s[] = {\n%s\n    {0, 0, 0}\n};' % (i, '\n'.join(rows)))
    # the floor files
    names = floor_names(); places = floor_places(); parts = {}; addresses = set(); floors = []
    with concurrent.futures.ThreadPoolExecutor() as ex:
        for k, asm in enumerate(ex.map(assembly, floor_units())):
            c = chunks(asm); parts.update({n: (k, c) for n, s, _ in c if n and not s})
        work = {f: ex.submit(floor_file, f, places[f], parts, names, os.path.join(o, 'floor_%s.o' % f)) for f in places}
        for f in places:
            rows, absent, a_ = work[f].result(); addresses |= a_; floors.append(os.path.join(o, 'floor_%s.o' % f)); decl |= {l for _, l, _ in rows}
            if absent: print(f, 'lacks', *sorted(absent))
            t.append('const PortFunction port_functions_%s[] = {\n%s\n    {0, 0, 0}\n};' % (f, '\n'.join('    {0x%08x, (void *)n_%s, "%s"},' % r for r in rows)))
        guests = [('%s_G' % f, f, GUESTS_AT + i * GUEST_ROOM) for i, f in enumerate(GUESTS)]
        work = [ex.submit(floor_file, g, places[f], parts, names, os.path.join(o, 'floor_%s.o' % g), at - FLOOR_AT) for g, f, at in guests]
        for (g, f, at), w in zip(guests, work):
            rows, absent, a_ = w.result(); addresses |= a_; floors.append(os.path.join(o, 'floor_%s.o' % g)); decl |= {l for _, l, _ in rows}
            t.append('const PortFunction port_functions_%s[] = {\n%s\n    {0, 0, 0}\n};' % (g, '\n'.join('    {0x%08x, (void *)n_%s, "%s"},' % r for r in rows)))
    t.append('const PortGuest port_guests[] = {\n%s\n    {0, 0, 0}\n};' % '\n'.join('    {"%s", 0x%08x, port_functions_%s},' % (f, at, g) for g, f, at in guests))
    t.append('const PortProgram port_programs[] = {\n%s\n    {0, 0}\n};' % '\n'.join('    {"\\\\%s.BIN;1", port_functions_%s},' % (f.upper(), f) for f in [i for i in PROGRAMS if i != 'main'] + list(places)))
    gen = os.path.join(o, 'functions.c')
    open(gen, 'w').write('/* made by tools/build.py */\n#include "host.h"\n' + ''.join('extern void n_%s(void);\n' % n for n in sorted(decl)) + '\n'.join(t) + '\n')
    _ = '' if WIDE else '_'
    ld = os.path.join(o, 'console.ld'); open(ld, 'w').write(''.join('%s%s = 0x%08x;\n' % (_, k, v[1]) for k, v in sorted(used.items())) + ''.join('%sa_%08x = 0x%08x;\n' % (_, v, v) for v in sorted(addresses)))
    host = [f for d in ('host', 'text', 'render', 'gpu', 'mdec', 'spu') for f in sorted(glob.glob(os.path.join(ROOT, 'port', d, '*.c')))] + [os.path.join(ROOT, 'port', 'gte', 'gte.c'), os.path.join(ROOT, 'port', 'gte', 'libgte.c'), gen] + ([os.path.join(ROOT, 'port', 'linux', 'windows.c')] if LINUX else [])
    def h(f):
        obj = os.path.join(o, 'host_' + os.path.basename(f)[:-2] + '.o')
        other = ['-D%s=stgte_%s' % (n, n) for n in 'rsin rcos ratan2 SquareRoot0 InitGeom MulMatrix TransposeMatrix ApplyMatrix RotMatrix SetTransMatrix'.split()] if f.endswith('libgte.c') else []
        run([CC, *HOST, *other, *(['-w'] if f == gen or os.path.basename(os.path.dirname(f))[0] in 'gms' else []), '-I' + os.path.join(ROOT, 'port', 'host'), '-I' + os.path.join(ROOT, 'port', 'gpu'), '-I' + os.path.join(a.sdl, 'include'), '-c', '-o', obj, f]); return obj
    with concurrent.futures.ThreadPoolExecutor() as ex: hosts = list(ex.map(h, host))
    blob = os.path.join(o, 'english.o'); icon = os.path.join(ROOT, 'port', 'host', 'sephirah.ico').replace('\\', '/')
    assemble(('\t.section .rdata,"dr"\n' + ''.join('\t.globl _text_%s, _text_%s_end\n_text_%s:\n\t.incbin "%s"\n_text_%s_end:\n\t.byte 0\n' % (
        n, n, n, os.path.join(ROOT, 'port', 'text', n + '.txt').replace('\\', '/'), n) for n in ('english', 'dialogue', 'patched', 'voices_japanese'))
        + '\t.globl _text_film_font\n_text_film_font:\n\t.incbin "%s"\n' % os.path.join(ROOT, 'third_party', 'fonts', 'film.ttf').replace('\\', '/')
        + ('\t.globl _text_icon\n_text_icon:\n\t.incbin "%s"\n' % icon if LINUX else '')).split('\n'), blob); hosts.append(blob)
    if not LINUX:                               # the program's icon, which SDL also takes for the window
        rc = os.path.join(o, 'icon.rc'); open(rc, 'w').write('1 ICON "%s"\n' % icon); hosts.append(rc[:-2] + 'o'); run([CC[:-3] + 'windres', rc, hosts[-1]])
    if WIDE and not LINUX: sides_checked([j[2] for j in jobs + sdk] + floors, hosts)
    exe = os.path.join(OUT, 'sephirah.exe')
    if LINUX:
        exe = exe[:-4]
        run([CC, '-o', exe, *[j[2] for j in jobs + sdk], *floors, *hosts, ld, *libraries, '-L' + os.path.join(a.sdl, 'lib'), '-lSDL3', '-lpthread', '-lm', '-static-libgcc', '-no-pie', '-Wl,-Ttext-segment=0x10000000', '-Wl,-z,muldefs', '-Wl,-z,noexecstack',
             '-Wl,-rpath,$ORIGIN', '-Wl,--disable-new-dtags', '-Wl,--allow-shlib-undefined'])
        shutil.copy(os.path.join(a.sdl, 'lib', 'libSDL3.so.0'), OUT)
    else: run([CC, '-o', exe, *[j[2] for j in jobs + sdk], *floors, *hosts, ld, '-L' + os.path.join(a.sdl, 'lib'), '-lSDL3', '-lcomdlg32', '-lwinhttp', '-static-libgcc', '-Wl,--allow-multiple-definition',      # item_text (inline in include/item.h) is in several units
         *(['-Wl,--image-base,0x10000000', '-Wl,--disable-high-entropy-va', '-Wl,--disable-dynamicbase', '-Wl,--disable-reloc-section'] if WIDE else ['-Wl,--large-address-aware', '-Wl,--image-base,0x400000']),
         '-Wl,--disable-dynamicbase', '-Wl,--disable-reloc-section', '-Wl,--stack,0x800000', '-mwindows'])
    if not LINUX: shutil.copy(os.path.join(a.sdl, 'bin', 'SDL3.dll'), OUT)
    print('%s: %d functions, %d used and still missing (build/missing.txt)' % (exe, len(decl), len(missing)))
    open(os.path.join(OUT, 'missing.txt'), 'w').write('\n'.join(missing) + '\n')

if __name__ == '__main__': main()
