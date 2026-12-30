#!/usr/bin/env python3
"""Every clip played by the functions the mod adds exists, normal attacks really move when they land,
and poses played once are not still pictures. Usage: check_motion.py <folder> [enemy script ...]
(<folder> is written by tests.exe <game> <folder>). "chr045cs4=<pack>": the sheet that goes with the
Cold Steel IV pack, <pack> being the folder written by check_cs4.py."""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools'))
import cs4_pack, sen
from enemy_anim import BATTLE
from make_enemies import CS4, ENEMIES, clip_table
from motion import STEP, Clips

asked = dict(a.partition('=')[::2] for a in sys.argv[2:]); clips, bad, played = Clips(next(filter(None, asked.values()), None)), 0, 0
def problem(*a):
    global bad; bad += 1; print('BAD', *a)
for e in ENEMIES + CS4:
    file = e.script + 'cs4' * bool(e.model)
    if file not in asked if asked else e.model: continue
    d = open(f'{sys.argv[1]}/{file}_en.dat', 'rb').read(); T, was, table = sen.table(d), sen.table(cs4_pack.merged(e.script)[0] if e.model else sen.script(e.script)), clip_table(d)
    def get(clip): return next((m for _, p in table.get(clip, []) for m in [clips(p, clip)] if m), None)
    for c in BATTLE:
        if not get(c) and (c, e.name) != ('BTL_MOVE', 'McBurn'): problem(e.name, 'missing', c)
    for name, (a, z) in T.items():
        if name.startswith(sen.DATA) or name.endswith('_org') or name in was and was[name][0] == a: continue
        ins = sen.decode(d, a, z)[0]
        for i, (op, _, r) in enumerate(ins):
            if op != 0x2C: continue
            clip = r[1].strip("'"); m = get(clip); played += 1
            if not m: problem(e.name, name, 'missing', clip); continue
            after = next((o for o, _, _ in ins[i + 1:] if o in (0x2C, 0x2D)), None)
            once = not r[2] and after == 0x2D
            if once and name.startswith(('AniBtl', 'OnCostume')) and max(m[2]) < 50: problem(e.name, name, clip, 'hardly moves')
    h = e.hit; m = get(h.clip); start = m[0] if h.start < 0 else h.start
    if not m[0] - .01 <= start < start + h.hit_at / 1000 <= m[1] + .01: problem(e.name, 'hit outside the clip'); continue
    lo = max(0, int((start + h.effect_at / 1000 - .5 - m[0]) / STEP)); hi = int((start + h.hit_at / 1000 + .07 - m[0]) / STEP) + 1
    peak = max(m[2][lo:hi]); when = (m[2].index(peak, lo) * STEP + m[0] - start) * 1000
    print('%-11s %-12s strongest move at %4d ms, hit at %4d ms, %5d degrees' % (e.name, h.clip, when, h.hit_at, peak))
    if peak < 300: problem(e.name, h.clip, 'does not move when it lands')
print(played, 'clips played,', bad, 'problems'); sys.exit(bad > 0)
