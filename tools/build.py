#!/usr/bin/env python3
"""Builds sephirah.exe (32-bit Windows) with MinGW: python tools/build.py [--sdl DIR]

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
GAME = ('-std=gnu99 -fgnu89-inline -w -O2 -g0 -fno-strict-aliasing -fwrapv -fno-builtin -fno-common -fno-inline -fno-ipa-cp -fno-ipa-sra -fno-ipa-ra -fno-ipa-icf -fno-ipa-pure-const '
        '-fno-ipa-reference -fno-ipa-modref -fno-ipa-vrp -fno-optimize-sibling-calls -fno-tree-loop-distribute-patterns -fno-delete-null-pointer-checks -fno-toplevel-reorder '
        '-mno-ms-bitfields -mstackrealign -fno-asynchronous-unwind-tables').split()
HOST = '-std=gnu99 -Wall -O2 -g0'.split()
# program file -> its list of names; the main program's names count everywhere
PROGRAMS = {'main': ('main',), 'game': ('main', 'game'), 'bright': ('main', 'bright'), 'movie': ('main', 'movie')}
# MOVIE.BIN is among the floor files, whose addresses are moved apart in the decompilation (decomp/tools/overlays.py): from, to, by how much
MOVED = {'movie': (0x81ffc200, 0x8204c200, 0x1f30000)}

MAIN = {}

def run(a, **k):
    r = subprocess.run(a, capture_output=True, text=True, **k)
    if r.returncode: sys.exit(' '.join(a) + '\n' + r.stderr[-6000:])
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
    return '#line 1 "%s"\n' % path.replace('\\', '/') + s

def console(image, n):
    """the name under which the console's address of n is linked; two programs can have different things of one name"""
    return 'c_' + n if image in ('main', 'sdk') or n in MAIN else 'c_%s_%s' % (image, n)

def game_unit(path, image, names, obj):
    """compiles one unit whose names are the console's"""
    asm = run([CC, *GAME, '-D__declspec(x)=', '-I' + os.path.join(ROOT, 'port', 'override'), '-I' + os.path.join(ROOT, 'port', 'override', 'sdk'),
               '-I' + os.path.join(D, 'include'), '-I' + os.path.join(D, 'include', 'sdk'), '-I' + os.path.dirname(path), '-x', 'c', '-S', '-o', '-', '-'], input=source(path))
    own = set(re.findall(r'^_(\w+):', asm, re.M)) | set(re.findall(r'^\s*\.(?:comm|lcomm)\s+_(\w+)', asm, re.M)); used = set(); defined = set()
    if image == 'game' and 'item_steps' in str(path): asm = asm.replace('_bag_item:', '\t.globl\t_bag_item\n_bag_item:')      # (bag_item.h: this copy is the one with an address)
    plain = own - set(re.findall(r'^\s*\.globl\s+_(\w+)', asm, re.M)) | {'code_before'}       # static: stays as it is
    pre = '_n_' if image in ('main', 'sdk') else '_n_%s_' % image
    def name(m):
        n = m[1]
        if n in plain or n not in names: return m[0]
        used.add(n); return '_' + console(image, n)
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
    s = obj[:-2] + '.s'; open(s, 'w').write('\n'.join(out)); run([CC, '-c', '-o', obj, s])
    return used, defined

def main():
    a = argparse.ArgumentParser(); a.add_argument('--sdl', default=os.path.join(ROOT, 'third_party', 'SDL3', 'i686-w64-mingw32')); a = a.parse_args()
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
    sdk = [(f, 'sdk', os.path.join(o, 'sdk_' + os.path.basename(f)[:-2] + '.o')) for f in sorted(glob.glob(os.path.join(ROOT, 'port', 'sdk', '*.c')))]
    with concurrent.futures.ThreadPoolExecutor() as ex:
        for (f, i, _), (u, d) in zip(jobs + sdk, ex.map(lambda j: game_unit(j[0], j[1], image[j[1]], j[2]), jobs + sdk)):
            for n in u: used[console(i, n)] = (n, image[i][n], i)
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
    gen = os.path.join(o, 'functions.c')
    open(gen, 'w').write('/* made by tools/build.py */\n#include "host.h"\n' + ''.join('extern void n_%s(void);\n' % n for n in sorted(decl)) + '\n'.join(t) + '\n')
    ld = os.path.join(o, 'console.ld'); open(ld, 'w').write(''.join('_%s = 0x%08x;\n' % (k, v[1]) for k, v in sorted(used.items())))
    host = [f for d in ('host', 'gpu', 'mdec') for f in sorted(glob.glob(os.path.join(ROOT, 'port', d, '*.c')))] + [os.path.join(ROOT, 'port', 'gte', 'gte.c'), os.path.join(ROOT, 'port', 'gte', 'libgte.c'), gen]
    def h(f):
        obj = os.path.join(o, 'host_' + os.path.basename(f)[:-2] + '.o')
        other = ['-D%s=stgte_%s' % (n, n) for n in 'rsin rcos ratan2 SquareRoot0 InitGeom MulMatrix TransposeMatrix ApplyMatrix RotMatrix SetTransMatrix'.split()] if f.endswith('libgte.c') else []
        run([CC, *HOST, *other, *(['-w'] if f == gen or os.path.basename(os.path.dirname(f))[0] in 'gm' else []), '-I' + os.path.join(ROOT, 'port', 'host'), '-I' + os.path.join(ROOT, 'port', 'gpu'), '-I' + os.path.join(a.sdl, 'include'), '-c', '-o', obj, f]); return obj
    with concurrent.futures.ThreadPoolExecutor() as ex: hosts = list(ex.map(h, host))
    exe = os.path.join(OUT, 'sephirah.exe')
    run([CC, '-o', exe, *[j[2] for j in jobs + sdk], *hosts, ld, '-L' + os.path.join(a.sdl, 'lib'), '-lSDL3', '-lcomdlg32', '-static-libgcc', '-Wl,--large-address-aware', '-Wl,--allow-multiple-definition',      # item_text (inline in include/item.h) is in several units
          '-Wl,--image-base,0x400000',
         '-Wl,--disable-dynamicbase', '-Wl,--disable-reloc-section', '-Wl,--stack,0x800000', '-mwindows'])
    shutil.copy(os.path.join(a.sdl, 'bin', 'SDL3.dll'), OUT)
    print('%s: %d functions, %d used and still missing (build/missing.txt)' % (exe, len(decl), len(missing)))
    open(os.path.join(OUT, 'missing.txt'), 'w').write('\n'.join(missing) + '\n')

if __name__ == '__main__': main()
