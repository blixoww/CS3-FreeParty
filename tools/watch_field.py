#!/usr/bin/env python3
"""Logs which words of the field object change while playing (read only), to identify the
'a scene is running' indicator. watch_field.py <seconds>"""
import os, struct, sys, time
sys.argv, a = ['live.py', 'watch', '0'], sys.argv
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'live.py')).read())
R = [(0x43000, 0x100), (0x5A680, 0x880), (0x39F40, 0x40)]
end = time.time() + float(a[1]); old = {}; n = {}; ls = None; oldf = None
while time.time() < end:
    try:
        s = state()
        if s != ls: print(time.strftime('%X'), 'STATE', s, flush=True); ls = s
        g = G(); f = u(g + 0x1CE8) if g else None
        if f != oldf: print(time.strftime('%X'), 'FIELD', hex(f or 0), flush=True); oldf = f; old = {}
        if f:
            for o, size in R:
                b = rd(f + o, size)
                if not b: continue
                w = struct.unpack(f'<{size//4}I', b); p = old.get(o)
                if p:
                    for i, (x, y) in enumerate(zip(p, w)):
                        if x != y:
                            k = o + 4 * i; n[k] = n.get(k, 0) + 1
                            if n[k] <= 25: print(time.strftime('%X'), f'+{k:X} {x:X} -> {y:X}', flush=True)
                old[o] = w
    except (TypeError, struct.error): pass
    except OSError: break
    time.sleep(0.1)
print('noisy:', {hex(k): v for k, v in n.items() if v > 25})
