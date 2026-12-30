#!/usr/bin/env python3
"""Rereads the Cold Steel IV pack (tools/cs4_pack.py) the way Cold Steel III does: every package opens, every
name asked by the scripts and the effects exists, nothing of the game is replaced. Needs both games.
Usage: check_cs4.py [folder: also writes the pack there]"""
import collections, os, re, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import cs4_formats, cs4_pack, phyre, pka, sen, tbl
from make_enemies import CS4, ENEMIES

bad = 0
def problem(*a):
    global bad; bad += 1; print('BAD', *a)
out = cs4_pack.build(lambda *a: None); a3 = pka.Archive(sen.GAME + '/data/asset/D3D11/assets.pka')
known = set(cs4_pack.listed())
for f in sorted(known - set(out)): print('  no longer in the pack:', f)
def exists(path): return path in out or os.path.exists(f'{sen.GAME}/{path}')
def asset(name): return name + '.pkg' in a3.pk or exists(f'data/asset/D3D11/{name}.pkg')
for path in out:
    if os.path.exists(f'{sen.GAME}/{path}') and path not in known and not cs4_pack.ours(f'{sen.GAME}/{path}'): problem('replaces a file of the game', path)

# The engine knows a package by a number made from its name, where a letter counts as the character 32 places before it
# (R is 2, V is 6): two packages with the same number take each other's place.
def number(name):
    h = 1973
    for c in name.encode(): h = (h * 33 + (c - 32 if c >= 64 else c) - 32) & 0xFFFFFFFF
    return h
assert number('C_CHR042_DF1') == 0xBCCE40C4 and number('I_BTLFC07V') == 0x0B6E86E5   # read in the game's own log
taken = {number(p[:-4]): p for p in a3.pk}
for path in [*out, 'I_ICONFP.pkg']:
    if path.endswith('.pkg'):
        p = os.path.basename(path); taken.setdefault(number(p[:-4]), p) == p or problem(p, 'has the number of', taken[number(p[:-4])])

# Packages: contents, sizes, description and files agree; models are read whole and ask for shaders they carry.
symbols = {}; bones = {}
def unpack(d):
    n = struct.unpack_from('<2I', d)[1]; r = {}
    for i in range(n):
        name = d[8 + 0x50 * i:72 + 0x50 * i].split(b'\0')[0].decode(); size, zip_, at, kind = struct.unpack_from('<4I', d, 72 + 0x50 * i)
        r[name] = pka.lz4(d[at:at + zip_], size); assert kind == 4
    return r
for path, d in out.items():
    if not path.endswith('.pkg'): continue
    files = unpack(d); xml = files.pop('asset_D3D11.xml').decode(); package = os.path.basename(path)[:-4]
    rows = re.findall(r'<cluster path="([^"]+)" type="(\w+)"', xml); names = {p.split('/')[-1] for p, _ in rows}
    if names != set(files): problem(package, 'description and files differ', names ^ set(files))
    if {k for _, k in rows} - {'binary', 'p_collada', 'p_texture'}: problem(package, 'unknown kind')
    if any(len(f) > 63 for f in files): problem(package, 'name too long')
    for s, inside in re.findall(r'<asset symbol="([^"]+)">(.*?)</asset>', xml, re.S):
        symbols.setdefault(s, []).append(package); here = re.findall(r'path="([^"]+)" type="p_collada"', inside)
        for p in here:
            f = p.split('/')[-1]; m = phyre.Cluster(files[f])
            asked = {(x if isinstance(x, str) else x.decode()).split('/')[-1] + '.phyre' for x in phyre.shaders(files[f])} if '_CLIP_' not in s else set()
            if asked - set(files): problem(package, f, 'shader not carried', asked - set(files))
            if '_CLIP_' not in s:
                raw = files[f]; bones[package] = {b.decode() for b in re.findall(rb'[A-Za-z_][\w]{2,31}', raw)}
                for t in re.findall(rb'assetconv_temp/[\w/]+\.dds', raw):
                    if t.decode().split('/')[-1] + '.phyre' not in files: problem(package, 'texture not carried', t)
for s, p in symbols.items():
    if len(p) > 1: problem('two packages give', s, p)
for n in a3.pk:   # a symbol the game already has would be ambiguous
    if n.startswith('C_') and '_CLIP_' not in n and n[:-4] in symbols: problem('the game has', n)

# Scripts: functions, clips, effects, models, voices, preload lists.
voices = {struct.unpack_from('<H', b)[0] for _, b in tbl.read(sen.GAME + '/data/text/dat_en/t_voice.tbl')[1]}
sounds = {struct.unpack_from('<H', b)[0] for _, b in tbl.read(sen.GAME + '/data/text/dat_en/t_se.tbl')[1]} if os.path.exists(sen.GAME + '/data/text/dat_en/t_se.tbl') else set()
added = set()
for first, number, pattern, start in (r for who in cs4_pack.PEOPLE.values() for r in who):
    for i in range(number):
        f = cs4_pack.voice_file(cs4_pack.voice_name(pattern, start + i)); us, jp = (exists(f'data/{v}/opus/{f}.opus') for v in ('voice_us', 'voice'))
        if first + i in voices | added: problem('voice number taken', first + i)
        added.add(first + i)
        if us or jp: voices.add(first + i)
        if us != jp: problem('voice in one language only', f)
rows = re.search(r'kRanges\[\] = \{(.*?)\};', open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'src', 'tables.cpp')).read(), re.S).group(1)
for _, first, number, pattern, start in re.findall(r'\{(\d+), (\d+), (\d+), "([^"]+)", (\d+)\}', rows):   # the mod gives these numbers the same files
    for i in range(int(number)):
        f = pattern.replace('%04u', '%04d') % (int(start) + i) if '%' in pattern else pattern
        if int(first) + i in voices and not exists(f'data/voice/opus/{f}.opus'): problem('src/tables.cpp names no file', first, i, f)
        added.discard(int(first) + i)
if any(v in voices for v in added): problem('voices the mod does not add', sorted(v for v in added if v in voices))
common = set(sen.table(sen.script('btlcom'))) | set(sen.table(sen.script('common'))); count = collections.Counter()
for path, d in out.items():
    if not path.endswith('.dat') or 'dat_en' in path or '/dat_fr' in path: continue
    T = sen.table(d); clips = {}; name = os.path.basename(path)
    for mask, p, c in cs4_pack.clip_records(d):
        clips.setdefault(c, []).append(p); symbol = f'{p.rsplit("_", 1)[0]}_CLIP_{c}'
        if symbol not in symbols and not a3.clip(p + '.pkg', c) and p.startswith(('C_CHR04C', 'C_CHR04B', 'C_CHR04L', 'C_CHR07G', 'C_CHR971')): problem(name, 'clip without file', p, c)
        if symbol in symbols and symbols[symbol] != [p]: problem(name, 'clip in another package', p, c, symbols[symbol])
    for op, _, r in sen.decode(d, *T['PreInit'], raw=True)[0] if 'PreInit' in T else ():   # clips of an outfit or of a story chapter
        if op == 0x2F and r[0] == 14:
            p, c = r[3].decode(), r[4].decode(); clips.setdefault(c, []).append(p)
            if not a3.clip(p + '.pkg', c) and f'{p.rsplit("_", 1)[0]}_CLIP_{c}' not in symbols: problem(name, 'PreInit asks for', p, c)
    for f, (a, z) in T.items():
        if f == 'AnimeClipTable': continue
        if f.startswith('_'):
            p = a
            while d[p:p + 4] != b'\0\0\xff\xff':
                kind, actor = struct.unpack_from('<2H', d, p); what = d[p + 8:p + 40].split(b'\0')[0].decode(); count['preload'] += 1
                if kind == 2 and not asset(what) or kind == 3 and not exists('data/effects/' + what) and not exists('data/effects/' + what + '.eff') or kind == 9 and actor == 0xFFFE and what not in clips and what not in ('BTL_FLOAT', 'BTL_CRUCIFIXION'): problem(name, f, 'preloads', kind, what)
                p += 40
            continue
        for op, at, r in sen.decode(d, a, z, raw=True)[0]:
            count['instructions'] += 1
            if op in (2, 4) and r[0] in (11, 16) and r[1].decode() not in T and r[1] != b'': problem(name, f, 'calls', r[1])
            if op in (2, 4) and r[0] == 19 and r[1].decode() not in common: problem(name, f, 'calls btlcom', r[1])
            if op == 0x2C and r[0] == 0xFFFE and r[1] and r[1].decode() not in clips and r[1] not in (b'BTL_FLOAT', b'BTL_CRUCIFIXION') and r[1][:1] != b'_': problem(name, f, 'plays', r[1])
            if op == 0x32 and r[0] == 0xA and not exists('data/effects/' + r[3].decode()): problem(name, f, 'effect', r[3])
            if op == 0x31 and r[0] == 0 and not asset(r[1].decode()): problem(name, f, 'model', r[1])
            if op == 0x33 and r[0] == 0x1E and not asset(r[3].decode()): problem(name, f, 'actor', r[3:])
            if op == 0x3B and r[0] in (0x32, 0x3A):
                for v in [x[1] for x in r[1:6] if isinstance(x, tuple) and x[0] == 0xFF]:
                    if v and (17000 < v < 17600 or 15900 <= v < 20000): count['voices'] += 1; v in voices or v in sounds or problem(name, f, 'voice', v)
for path, d in out.items():   # effects: their images and objects
    if not path.endswith('.eff'): continue
    textures, *_ = cs4_formats.effect(d); count['effects'] += 1
    for t in [*(x for x in textures if x != 'STEALTH'), *(x.decode() for x in re.findall(rb'E_EF(?!FECT)\w+', d))]:
        if not asset(t): problem(path, 'asks for', t)
for e in ENEMIES + CS4:   # the small icon of the fight, asked for each model: missing, nobody is drawn beside the turn bar
    for m in [getattr(e, 'model', None) or 'C_' + e.script.upper(), *(o[0] for o in e.outfits)]:
        count['icons'] += 1; asset('I_BTLSC' + m[5:]) or problem(e.name, 'icon of', m)
if sys.argv[1:]:
    for path, d in out.items():
        p = f'{sys.argv[1]}/{path}'; os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(d)
print(len(out), 'files,', len(symbols), 'symbols,', dict(count)); print('OK' if not bad else f'{bad} PROBLEMS'); sys.exit(bool(bad))
