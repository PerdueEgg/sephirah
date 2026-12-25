#!/usr/bin/env python3
"""Where the floor files have their things: writes port/floor_places.tsv, from the disc's files and the decompilation.

    python tools/places.py [--decomp DIR]       DIR = the decompilation with retail/ in it (its tools/extract.py)

The 66 floor files share most of their code, and the decompilation has each function once, with the addresses of the first file that has it. This finds the
same things in every other file, by comparing what the instructions of the copies refer to. Needed again only when the decompilation has new names there.
"""
import argparse, collections, concurrent.futures, os, sys
import build
ROOT = build.ROOT

def main():
    a = argparse.ArgumentParser(); a.add_argument('--decomp', default=build.D); a = a.parse_args()
    sys.path.insert(0, os.path.join(a.decomp, 'tools')); import overlays as ov
    world = ov.World(); by = dict(zip(ov.ORDER, world.files))
    refs = {}
    def ref(f, at, z):
        if (f, at) not in refs: refs[f, at] = by[f].refs(at, z)
        return refs[f, at]
    # what most functions say about an address of file j: where file k has it
    votes = collections.defaultdict(lambda: collections.defaultdict(collections.Counter))
    for z, c in world.functions.values():
        n = collections.Counter(f for f, _ in c); one = [(f, at) for f, at in c if n[f] == 1]
        for f, at in one:
            for g, bt in one:
                if f == g: continue
                for (_, p), (_, q) in zip(ref(f, at, z), ref(g, bt, z)): votes[g][p + by[f].moved][q] += z
    names = build.floor_names(); units = build.floor_units(); lost = collections.Counter(); out = []; n = 0
    with concurrent.futures.ThreadPoolExecutor() as ex: parts = list(ex.map(lambda f: build.floor_parts(f, names), units))
    default = collections.defaultdict(lambda: collections.defaultdict(collections.Counter)); each = []
    for f, part in zip(units, parts):
        for fn, used in part.items():
            v = names[fn]
            if v not in world.functions: v = world.home.get(v)
            if v is None: print('no such function on the disc:', fn); continue
            z, copies = world.functions[v]
            for g, at in copies:
                if g in ('MOVIE', 'STEST', 'TRAIN'): continue
                here = {}
                for u in used:
                    x = names[u]
                    if x < ov.BASE: continue
                    j = ov.ORDER[(x - ov.BASE) // ov.STEP]; y = None
                    known = [(j, x - by[j].moved)] + (world.functions[world.home[x]][1] if x in world.home else [])
                    # the same instruction in a copy whose file has the thing under a known address
                    t = collections.Counter(q for h, b in copies for h2, w in known if h == h2 for (_, p), (_, q) in zip(ref(h, b, z), ref(g, at, z)) if p == w)
                    if t:
                        y = min((q for q in t if t[q] == max(t.values())), key=lambda q: abs(q - at)); here[u] = y; default[g][u][y] += 1; n += 1; continue
                    if x in world.home:
                        t = [b for h, b in world.functions[world.home[x]][1] if h == g]
                        if t: y = min(t, key=lambda b: abs(b - at))
                    if y is None and j == g: y = x - by[g].moved
                    if y is None and votes[g].get(x): y = votes[g][x].most_common(1)[0][0]
                    if y is None:                       # inside something that is known
                        near = [k for k in votes[g] if 0 < abs(k - x) < 0x400]
                        if near:
                            k = min(near, key=lambda k: abs(k - x)); y = votes[g][k].most_common(1)[0][0] + x - k; lost['guessed'] += 1; print('guess', g, fn, u, hex(x - k))
                        else: lost['lost'] += 1; print('lost', g, fn, u); continue
                    here[u] = y; default[g][u][y] += 1; n += 1
                each.append((g, at, fn, here))
    with open(os.path.join(ROOT, 'port', 'floor_places.tsv'), 'w', newline='\n') as t:
        t.write('# made by tools/places.py. For each floor file: where its things are; its functions, with what is elsewhere for them alone\n')
        for g in ov.ORDER:
            if g not in default: continue
            d = {u: c.most_common(1)[0][0] for u, c in default[g].items()}
            t.write('file\t%s\t%x\n' % (g, by[g].base))
            for u in sorted(d): t.write('%s\t%x\n' % (u, d[u]))
            for h, at, fn, here in sorted(each):
                if h == g: t.write('%s\t%x\t()%s\n' % (fn, at, ''.join('\t%s=%x' % (u, y) for u, y in sorted(here.items()) if d[u] != y)))
    print(len(each), 'functions in the files,', n, 'references,', dict(lost))

if __name__ == '__main__': main()
