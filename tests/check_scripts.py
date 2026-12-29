#!/usr/bin/env python3
"""Rereads the animation scripts extended by the mod (tests.exe <game> <folder>) the way the game
does: every function decodes, every function called and every clip played exists, the originals are
untouched. Usage: check_scripts.py <folder>"""
import glob, os, struct, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(root, 'tools'))
import pka, sen
from anim import BTLCOM, OWN, SOUND
from make_enemies import ENEMIES, clip_table

packs = pka.Archive(sen.GAME + '/data/asset/D3D11/assets.pka')
common = {n for s in ('common', 'btlcom') for n in sen.table(sen.script(s))}
bad = functions = 0
# Codes the game's own scripts use for each operand: one it never uses is a mistake (0x11 written for
# 11 made every call inside the added functions do nothing, without any error).
FREE = (0x02, 0x03, 0x04, 0x05, 0x16, 0x3B)   # addresses, times, voices; calls are checked apart
def codes(op, r):
    flat = [x for x in r if not isinstance(x, (list, tuple))]
    sub = flat[0] if flat and isinstance(flat[0], int) and op not in (0x2C, 0x2D, 0x6C, 0x8A, 0x0A) else None
    return {(op, sub, i, x) for i, x in enumerate(flat) if isinstance(x, int)}
seen = set()
for path in glob.glob(sen.GAME + '/data/scripts/ani/dat_en/*.dat'):
    d = open(path, 'rb').read()
    for name, (a, z) in sen.table(d).items():
        if name.startswith(sen.DATA): continue
        try: ins = sen.decode(d, a, z)[0]
        except (sen.Bad, ValueError): continue
        for op, _, r in ins: seen |= codes(op, r)
CALLED = {OWN: None, BTLCOM: common, SOUND: {'SE_LINK_STEP'}}
def problem(*a):
    global bad; bad += 1; print('BAD', *a)

for e in ENEMIES:
    for lang in ('en', 'fr'):
        old = sen.script(e.script, lang); new = open(f'{sys.argv[1]}/{e.script}_{lang}.dat', 'rb').read()
        h = struct.unpack_from('<8I', new); n = h[5]
        names = [new[o:new.index(b'\0', o)].decode() for o in struct.unpack_from(f'<{n}H', new, h[4])]
        first = {}
        for i, name in enumerate(names):
            if name in first: problem(e.script, 'twice', name)
            first.setdefault(name, struct.unpack_from('<I', new, h[2] + 4 * i)[0])
        T, was, clips = sen.table(new), sen.table(old), clip_table(new)
        for name, (a, z) in was.items():
            now = T.get(name + '_org', T.get(name)) if name != 'AnimeClipTable' else None
            if now and (new[a:z] != old[a:z] or now[0] != a): 
                if not (name in first and name + '_org' not in first and first[name] == a): problem(e.script, 'original moved', name)
        for name, l in clip_table(old).items():
            if clips.get(name, [])[:len(l)] != l: problem(e.script, 'clip lost', name)
        for name, l in clips.items():
            for m, p in l:
                if name in clip_table(old): continue
                if not packs.clip(p + '.pkg', name): problem(e.script, 'no asset', p, name)
        for name, a in first.items():
            if name in was and a == was[name][0] or name.startswith(sen.DATA) or name.endswith('_org'): continue
            functions += 1
            for op, _, r in sen.decode(new, a, T[name][1])[0]:
                t = [x[1:-1] if isinstance(x, str) and x[:1] == "'" else x for x in r]
                where, what = {2: (0, 1), 4: (0, 1), 0xAE: (1, 0), 0x1E: (2, 3)}.get(op, (None, None))
                if where is not None:
                    names = CALLED.get(t[where], ())
                    if t[what] not in (first if names is None else names): problem(e.script, name, 'calls', t[where], t[what])
                if op not in FREE:
                    for c in codes(op, r) - seen: problem(e.script, name, 'code never used by the game', c)
                if op == 0x2C and t[1] not in clips: problem(e.script, name, 'plays', t[1])
print(functions, 'added functions reread'); print('OK' if not bad else f'{bad} PROBLEMS'); sys.exit(bool(bad))
