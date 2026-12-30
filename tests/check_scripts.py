#!/usr/bin/env python3
"""Rereads the animation scripts extended by the mod (tests.exe <game> <folder>) the way the game
does: every function decodes, every function called and every clip played exists, the originals are
untouched. Usage: check_scripts.py <folder>"""
import glob, os, struct, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(root, 'tools'))
import cs4_pack, pka, sen
from anim import BTLCOM, ME, OWN, SOUND
from make_enemies import CS4, ENEMIES, clip_table

packs = pka.Archive(sen.GAME + '/data/asset/D3D11/assets.pka')
common = {n for s in ('common', 'btlcom') for n in sen.table(sen.script(s))}
bad = functions = 0
# Codes the game's own scripts use for each operand: one it never uses is a mistake (0x11 written for
# 11 made every call inside the added functions do nothing, without any error).
# Not in the game's scripts, but its code only compares the number (0x1403DD6D5, then 0x1403DD0FE):
# aim the effect started in slot 3, as it does for slot 2.
READ_IN_THE_CODE = {(0x32, 0x17, 2, 3)}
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
btlcom = sen.script('btlcom'); SHARED_CLIPS = {}
for name, (a, z) in sen.table(btlcom).items():
    if name.startswith(sen.DATA): continue
    try: ins = sen.decode(btlcom, a, z)[0]
    except (sen.Bad, ValueError): continue
    SHARED_CLIPS[name] = {r[1].strip("'") for op, _, r in ins if op == 0x2C and r[0] == ME and r[1].strip("'")[:1] not in ('', '_')}
CALLED = {OWN: None, BTLCOM: common, SOUND: {'SE_LINK_STEP'}}
def problem(*a):
    global bad; bad += 1; print('BAD', *a)

for e in ENEMIES + [e for e in CS4 if os.path.exists(f'{sys.argv[1]}/{e.script}cs4_en.dat')]:
    base, made = cs4_pack.merged(e.script) if e.model else (None, {}); made = {(new, c) for (_, new), l in made.items() for c in l or ()}
    for lang in ('en', 'fr'):
        # The mod sends their calls to the shared battle walk to AniBtlPace: the only bytes it changes.
        old = (base or sen.script(e.script, lang)).replace(b'\x02\x13AniBtlMove\0', b'\x02\x0bAniBtlPace\0'); new = open(f'{sys.argv[1]}/{e.script}{'cs4' * bool(e.model)}_{lang}.dat', 'rb').read()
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
                if (p, name) not in made and not packs.clip(p + '.pkg', name): problem(e.script, 'no asset', p, name)
        # Field attack: a blow (tools/enemy_anim.py) in slot 2, loaded with the character.
        for name, i in (('AniFieldAttack', 157), ('AniFieldAttack2', 157), ('AniAssaultAttack', 158)):
            if not any(op == 0x32 and r[0] == 12 and r[2][1] == i and r[-1] == 2 for op, _, r in sen.decode(new, first[name], T[name][1])[0]): problem(e.script, name, 'does not hit')
        if {r[2] for op, _, r in sen.decode(new, first['Init'], T['Init'][1])[0] if op == 0x32 and r[0] == 10} < {157, 158}: problem(e.script, 'blow not loaded')
        # Whoever has a weapon receives it when created, once (Toval and Vita fought bare-handed).
        def attached(name, deep=0):
            given = []
            for op, _, r in sen.decode(new, first[name], T[name][1])[0]:
                to = r[1].strip("'") if op in (2, 4) and r[0] == OWN else None
                if op == 0x30 and not r[0]: given.append((r[2], r[3]))
                elif to in first and to != 'AniWait' and deep < 3: given += attached(to, deep + 1)
            return given
        given = attached('Init')
        for w in attached('AniAttachMainWeapon') if 'AniAttachMainWeapon' in first and e.name != 'McBurn' else ():   # he draws his sword for some crafts only
            if given.count(w) != 1: problem(e.script, 'weapon', *w, 'given', given.count(w), 'times by Init')
        # Whatever opens an S-craft must close it: the shared ending puts everyone back where they stood.
        def shares(name, seen_):
            out = set()
            for op, _, r in sen.decode(new, first[name], T[name][1])[0]:
                if op not in (2, 4): continue
                to = r[1].strip("'")
                if r[0] == BTLCOM: out.add(to)
                elif r[0] == OWN and to in first and to not in seen_: seen_.add(to); out |= shares(to, seen_)
            return out
        for name in first:
            if name.startswith(sen.DATA) or 'SCraft' not in name: continue
            try: used = shares(name, {name})
            except (sen.Bad, ValueError): continue
            if 'AniBtlSCraftBegin' in used and 'AniBtlSCraftFinish' not in used: problem(e.script, name, 'never ends its S-craft')
        # A shared function played with a clip they do not have shows a frozen character.
        for name, (a, z) in T.items():
            if name.startswith(sen.DATA): continue
            try: ins = sen.decode(new, a, z)[0]
            except (sen.Bad, ValueError): continue
            for op, _, r in ins:
                shared = r[1].strip("'") if op in (2, 4) and r[0] == BTLCOM else None
                for clip in SHARED_CLIPS.get(shared, ()):
                    if clip not in clips: problem(e.script, name, 'calls', shared, 'which plays', clip)
        for name, a in first.items():
            if name in was and a == was[name][0] or name.startswith(sen.DATA) or name.endswith('_org'): continue
            functions += 1
            ops = [op for op, _, _ in sen.decode(new, a, T[name][1])[0]]
            if (0x80, 4) in zip(ops, ops[1:]): problem(e.script, name, 'sets a blend time, then loses it (04 resets the script)')
            for op, _, r in sen.decode(new, a, T[name][1])[0]:
                t = [x[1:-1] if isinstance(x, str) and x[:1] == "'" else x for x in r]
                where, what = {2: (0, 1), 4: (0, 1), 0xAE: (1, 0), 0x1E: (2, 3)}.get(op, (None, None))
                if where is not None:
                    names = CALLED.get(t[where], ())
                    if t[what] not in (first if names is None else names): problem(e.script, name, 'calls', t[where], t[what])
                if op not in FREE:
                    for c in codes(op, r) - seen - READ_IN_THE_CODE: problem(e.script, name, 'code never used by the game', c)
                if op == 0x2C and t[1] not in clips: problem(e.script, name, 'plays', t[1])
print(functions, 'added functions reread'); print('OK' if not bad else f'{bad} PROBLEMS'); sys.exit(bool(bad))
