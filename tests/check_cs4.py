#!/usr/bin/env python3
"""Rereads the Cold Steel IV pack (tools/cs4_pack.py) the way Cold Steel III does: every package opens, every
name asked by the scripts and the effects exists, nothing of the game is replaced. Needs both games.
Usage: check_cs4.py [folder: also writes the pack there]"""
import collections, os, re, struct, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import cs4_formats, cs4_pack, phyre, pka, sen, tbl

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
for who, d in {'chr045': (17400, 'v18_s%04d'), 'chr046': (17100, 'v35_s%04d')}.items():
    for i in range(100):
        us, jp = (exists(f'data/{v}/opus/{d[1] % i}.opus') for v in ('voice_us', 'voice'))
        if us or jp: voices.add(d[0] + i)
        if us != jp: problem('voice in one language only', d[1] % i)
common = set(sen.table(sen.script('btlcom'))) | set(sen.table(sen.script('common'))); count = collections.Counter()
for path, d in out.items():
    if not path.endswith('.dat') or 'dat_en' in path or '/dat_fr' in path: continue
    T = sen.table(d); clips = {}; name = os.path.basename(path)
    for mask, p, c in cs4_pack.clip_records(d):
        clips.setdefault(c, []).append(p); symbol = f'{p.rsplit("_", 1)[0]}_CLIP_{c}'
        if symbol not in symbols and not a3.clip(p + '.pkg', c) and p.startswith(('C_CHR04V', 'C_CHR04T', 'C_CHR971')): problem(name, 'clip without file', p, c)
        if symbol in symbols and symbols[symbol] != [p]: problem(name, 'clip in another package', p, c, symbols[symbol])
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
                    if v and 17000 < v < 17600: count['voices'] += 1; v in voices or problem(name, f, 'voice', v)
for path, d in out.items():   # effects: their images and objects
    if not path.endswith('.eff'): continue
    textures, *_ = cs4_formats.effect(d); count['effects'] += 1
    for t in [*textures, *(x.decode() for x in re.findall(rb'E_EF\d\w+', d))]:
        if not asset(t): problem(path, 'asks for', t)
if sys.argv[1:]:
    for path, d in out.items():
        p = f'{sys.argv[1]}/{path}'; os.makedirs(os.path.dirname(p), exist_ok=True); open(p, 'wb').write(d)
print(len(out), 'files,', len(symbols), 'symbols,', dict(count)); print('OK' if not bad else f'{bad} PROBLEMS'); sys.exit(bool(bad))
