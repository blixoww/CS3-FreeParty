#!/usr/bin/env python3
"""Compares every signature of the mod (addresses.h, hook.cpp) with the game's exe, and the kits
of characters.h with the game's item and craft tables. Reads only."""
import glob, hashlib, os, re, struct, sys
root = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(root, 'tools'))
import tbl
game = sys.argv[1] if len(sys.argv) > 1 else glob.glob(os.path.expanduser(
    '~/.local/share/Steam/steamapps/common/*Trails of Cold Steel III'))[0]
exe = open(game + '/bin/x64/ed8_3_PC.exe', 'rb').read()
print('md5', hashlib.md5(exe).hexdigest())
pe, = struct.unpack_from('<I', exe, 0x3C)
n, = struct.unpack_from('<H', exe, pe + 6)
opt, = struct.unpack_from('<H', exe, pe + 20)
secs = [struct.unpack_from('<8s4I', exe, pe + 24 + opt + 40 * i) for i in range(n)]
def at(va, size):
    rva = va - 0x140000000
    for _, vs, v, rs, ro in secs:
        if v <= rva < v + rs: return exe[ro + rva - v:ro + rva - v + size]
bad = 0
h = open(root + '/src/addresses.h').read()
addr = {k: int(v, 16) for k, v in re.findall(r'(k\w+) = (0x[0-9A-F]+)', h)}
sigs = re.findall(r'\{(k\w+), "([^"]+)", (\d+)\}', h)
for name, s, size in sigs:
    b = bytes(int(x, 16) for x in re.findall(r'\\x(..)', s))
    ok = len(b) == int(size) and at(addr[name], len(b)) == b
    bad += not ok
    if not ok: print('MISMATCH', name, len(b), size, at(addr[name], len(b)).hex())
missing = set(addr) - {s[0] for s in sigs} - {'kGameObjectPtr', 'kLanguage', 'kModelLockOwner'}
print(len(sigs), 'signatures, addresses without one:', missing or 'none'); bad += bool(missing)
hk = open(root + '/src/hook.cpp').read()
for arr, name in re.findall(r'uint8_t kSyncPrologue\[19\] = \{([^}]+)\}()', hk):
    b = bytes(int(x, 16) for x in re.findall(r'0x(..)', arr)); bad += at(addr['kSyncPartyActors'], 19) != b
b = bytes(int(x, 16) for x in re.findall(r'0x(..)', re.search(r'kPrologue\[15\] = \{([^}]+)\}', hk)[1]))
bad += at(addr['kDebugPrintf'], 15) != b
items = {}
for sec, d in tbl.read(game + '/data/text/dat_en/t_item_en.tbl')[1]:
    if sec.startswith('item'): items.setdefault(struct.unpack_from('<H', d)[0], d)
magic = {}
for sec, d in tbl.read(game + '/data/text/dat_en/t_magic.tbl')[1]:
    if sec == 'magic': magic.setdefault(struct.unpack_from('<H', d)[0], d)
from make_enemies import ENEMIES
female = {e.id: e.female for e in ENEMIES}
c = open(root + '/src/characters.h').read()
rows = re.findall(r'\{(\d+), L"(\w+)", \w+, (\d+), (\d+), (\d+), (\w+), (\w+), (\d+), (\d+),\s*\{(.*?)\}\},', c, re.S)
for i, name, w, a, bo, mq, mq2, s, o, q in rows:
    enemy = int(i) >= 28  # weapon and crafts of the mod: only their ids must be free in the game
    if enemy and (int(w) in items or any(k in magic for k in range(3500 + 50 * (int(i) - 28), 3550 + 50 * (int(i) - 28)))): bad += 1; print('BAD', name, 'id taken')
    need = ([] if enemy else [int(w)]) + [int(a), int(bo)] + [int(m) for m in (mq, mq2) if m.isdigit()] + [int(x) for x in re.findall(r', (\d+)', q)]
    gone = [x for x in need if x not in items]
    # wearer, u16 +2: 0xFFFF = anybody, 0xF100 = men, 0xF101 = women, else one character only
    if enemy: gone += [x for x in need if x in items and struct.unpack_from('<H', items[x], 2)[0] not in (0xFFFF, 0xF100 + female[int(i)])]
    owner = int(i)
    if not enemy: owner, = struct.unpack_from('<H', items[int(w)], 2)
    for m in () if enemy else (int(s), int(o)):
        if m and (m not in magic or struct.unpack_from('<H', magic[m], 2)[0] != int(i)): gone.append(m)
    if gone or owner != int(i): bad += 1; print('BAD', name, gone, 'weapon owner', owner)
print(len(rows), 'characters checked'); bad += len(rows) != 39
print('OK' if not bad else f'{bad} PROBLEMS'); sys.exit(bool(bad))
