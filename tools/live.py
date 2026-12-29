#!/usr/bin/env python3
"""Reads the running game (Linux, Proton) to check the mod's offsets. Never writes to it.
live.py            one full report
live.py watch [s]  prints what changes in the field / event / battle state for s seconds (50)"""
import glob, os, struct, sys, time
def find():
    for d in glob.glob('/proc/[0-9]*'):
        try:
            if open(d + '/comm').read().strip() == 'ed8_3_PC.exe': return d
        except OSError: pass
    sys.exit('game not running')
P = find()
mem = open(P + '/mem', 'rb', 0)
def rd(a, n):
    try: mem.seek(a); return mem.read(n)
    except (OSError, ValueError, OverflowError): return None
def u(a, f='<Q'):
    b = rd(a, struct.calcsize(f)); return struct.unpack(f, b)[0] if b and len(b) == struct.calcsize(f) else None
u16 = lambda a: u(a, '<H'); u32 = lambda a: u(a, '<I'); u8 = lambda a: u(a, '<B')
def st(a, n=0x30):
    b = rd(a, n); return b.split(b'\0')[0].decode('latin1') if b else None
def arr(a):
    n, own, p = u32(a), u32(a + 4), u(a + 8)
    return (list(struct.unpack(f'<{n}H', rd(p, 2 * n))) if n and n < 64 else [], own)
G = lambda: u(0x140C53290)
def state():
    g = G()
    if not g: return ('no G',)
    f = u(g + 0x1CE8); r = [('party', arr(g + 0x34E220)), ('reserve', arr(g + 0x34E230)), ('lock', hex(u32(g + 0x368C)))]
    if not f: return tuple(r + [('field', None)])
    b = u(f + 0x5A778); p = u(f + 0x39F48)
    r += [('battle', u32(b + 0xC) if b else None), ('leader', u16(f + 0x5A6A0)), ('ctl', u16(p + 0x7D8) if p else None),
          ('name', st(f + 0x4305C)), ('ev', [hex(u16(f + o)) for o in (0x5A694, 0x5A6A2, 0x5A6A4, 0x5A6A6, 0x5A6C8)]),
          ('ae20', u8(f + 0x5AE20)), ('actors', u32(f + 0xDD0))]
    return tuple(r)
def report():
    g = G(); print('G', hex(g or 0))
    for x in state(): print(' ', x)
    f = u(g + 0x1CE8)
    if f:
        n = u32(f + 0xDD0); l = u(f + 0xDD8)
        for i in range(min(n, 300)):
            a = u(l + 8 * i)
            if a and (u8(a + 0x7DC) == 1 or u16(a + 0x7D8) < 200):
                s = u(a + 0xA50); print('  actor', i, 'id', u16(a + 0x7D8), 'kind', u8(a + 0x7DC), 'flags', hex(u32(a + 0x7E8)), 'script', st(s + 0x14) if s else None)
    for i in range(48):
        s = g + 0x3566F0 + i * 0x5C
        print(f'{i:2} lv{u16(s+0x38):3} hp{u32(s)}/{u32(s+4)} ep{u16(s+8)}/{u16(s+10)} eq', *[x for x in struct.unpack("<10H", rd(g+0x3596F0+i*0x14, 20)) if x != 9999],
              '| orb', *struct.unpack('<9H', rd(g+0x35AAD0+i*0x12, 18)), '| lv', *struct.unpack('<9H', rd(g+0x35A3B0+i*0x12, 18)),
              '| crafts', arr(g+0x359AB0+i*0x10)[0], '| s', u16(g+0x35AE90+i*2), '| fl', hex(u32(g+0x35C4F8+i*4)))
if len(sys.argv) > 1 and sys.argv[1] == 'watch':
    end = time.time() + float(sys.argv[2] if len(sys.argv) > 2 else 50); last = {}
    while time.time() < end:
        for k in state():
            if len(k) == 2 and last.get(k[0], '?') != k[1]: print(f'{time.strftime("%X")} {k[0]} {k[1]}', flush=True); last[k[0]] = k[1]
        time.sleep(0.05)
else: report()
