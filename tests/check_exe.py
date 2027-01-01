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
# The faces of the sub-menus ask kCampList: the instruction before the return address calls it.
a = addr['kFacesReserve']; call = at(a - 5, 5)
if call[0] != 0xE8 or a + struct.unpack('<i', call[1:])[0] != addr['kCampList']: bad += 1; print('NOT A CALL')
# The space between these faces, 60, where menu.cpp changes it: imul r, r/m, 60 four times, then mov dword [rdi+2FC], 60.
a = addr['kFacesWidth']; spaces = [int(x, 16) for x in re.search(r'kSpaces\[\] = \{([^}]+)\}', open(root + '/src/menu.cpp').read())[1].split(',')]
for i, k in enumerate(spaces):
    want = b'\xC7\x87\xFC\x02\x00\x00\x3C\x00\x00\x00' if i == 4 else None
    b = at(a + k - 6, 10) if want else at(a + k - 3 - (i == 0), 4 + (i == 0))
    if (b != want) if want else (b[-1] != 60 or 0x6B not in b[:2 + (i == 0)]): bad += 1; print('NOT A SPACE', i, b.hex())
# Prologues the mod replaces in menu.cpp: the same as in addresses.h.
menu = open(root + '/src/menu.cpp').read()
for arr, fn in (('kList', 'kCampList'), ('kSwap', 'kSwapMembers')):
    b = bytes(int(x, 16) for x in re.findall(r'0x(..)', re.search(arr + r'\[\d+\] = \{([^}]+)\}', menu)[1]))
    if at(addr[fn], len(b)) != b: bad += 1; print('MISMATCH', arr)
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
from make_enemies import CS4, ENEMIES
female = {e.id: e.female for e in ENEMIES + CS4}
donor = {e.id: e.donor for e in ENEMIES + CS4}
lines = {}  # character -> its orbment lines, each with its slots
for sec, d in tbl.read(game + '/data/text/dat_en/t_orb.tbl')[1]:
    if sec == 'OrbLineList': lines.setdefault(struct.unpack_from('<H', d)[0], []).append([x for x in struct.unpack_from('<%dH' % ((len(d) - 4) // 2), d, 4) if x < 9])
def kind(item):  # 1 = inflicts an ailment, 2 = lowers a statistic, 0 = neither; one of each per line (0x1403389C0)
    d = items[item]; return d[d.index(b'\xC8\0\0\0') + 10]
assert [kind(x) for x in (3440, 3526, 3437)] == [1, 2, 0]
for e in ENEMIES + CS4:  # what tables.cpp copies: a missing model keeps the character out of the party
    gone = [e.weapon[0]] if e.weapon[0] not in items else []
    gone += [k for k in [c.base for c in e.crafts] + [e.order.base] if k not in magic]
    if gone: bad += 1; print('BAD', e.name, 'copied from nothing', gone)
c = open(root + '/src/characters.h').read()
rows = re.findall(r'\{(\d+), L"(\w+)", \w+, (\d+), (\d+), (\d+), (\w+), (\w+), (\d+), (\d+),\s*\{(.*?)\}\},', c, re.S)
for i, name, w, a, bo, mq, mq2, s, o, q in rows:
    enemy = int(i) >= 28  # weapon and crafts of the mod: only their ids must be free in the game
    if enemy and (int(w) in items or any(k in magic for k in range(3500 + 50 * (int(i) - 28), 3550 + 50 * (int(i) - 28)))): bad += 1; print('BAD', name, 'id taken')
    need = ([] if enemy else [int(w)]) + [int(a), int(bo)] + [int(m) for m in (mq, mq2) if m.isdigit()] + [int(x) for x in re.findall(r', (\d+)', q)]
    gone = [x for x in need if x not in items]
    if enemy and not gone:
        quartz = {int(p): int(x) for p, x in re.findall(r'\{(\d+), (\d+)', q)}; at_pos = 2
        if sorted(quartz) != list(range(2, 9)) or len(set(quartz.values())) != 7: bad += 1; print('BAD', name, 'quartz twice or missing')
        for line in lines[donor[int(i)]]:
            kinds = [k for k in (kind(quartz[p]) for p in range(at_pos, at_pos + len(line))) if k]; at_pos += len(line)
            if len(kinds) != len(set(kinds)): bad += 1; print('BAD', name, 'two quartz of the same kind on a line')
    # wearer, u16 +2: 0xFFFF = anybody, 0xF100 = men, 0xF101 = women, else one character only
    if enemy: gone += [x for x in need if x in items and struct.unpack_from('<H', items[x], 2)[0] not in (0xFFFF, 0xF100 + female[int(i)])]
    owner = int(i)
    if not enemy: owner, = struct.unpack_from('<H', items[int(w)], 2)
    for m in () if enemy else (int(s), int(o)):
        if m and (m not in magic or struct.unpack_from('<H', magic[m], 2)[0] != int(i)): gone.append(m)
    if gone or owner != int(i): bad += 1; print('BAD', name, gone, 'weapon owner', owner)
names = {k: int(v) for k, v in re.findall(r'(k\w+) = (6\d\d)', c)}
for i, *pair in re.findall(r'\{(\d+), (k[A-Z]\w+), (k[A-Z]\w+)\}', c):  # accessories: the three of each family exist, for anybody
    for x in (names[f] + tier for f in pair for tier in range(3)):
        if x not in items or struct.unpack_from('<H', items[x], 2)[0] != 0xFFFF: bad += 1; print('BAD accessory', i, x)
print(len(rows), 'characters checked'); bad += len(rows) != 41
print('OK' if not bad else f'{bad} PROBLEMS'); sys.exit(bool(bad))
