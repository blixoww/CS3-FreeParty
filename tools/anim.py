"""Assembleur d'instructions d'animation CS3, inverse de sen.py (memes formats d'operandes).
`python3 -I anim.py` : relit puis reassemble les fonctions des scripts du jeu, a l'octet pres."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sen

ME, TARGET, SELF_BONE = 0xFFFE, 0xFFFB, 0xFFF4
# Ou chercher la fonction appelee. sen.py affiche ces codes en decimal : 19, 11, 21.
BTLCOM, OWN, SOUND = 19, 11, 21


class Asm:
    """Suite de fonctions : `b` les octets, `rel` les positions des adresses (relatives a `b`)."""
    def __init__(self): self.b, self.rel, self.names, self.labels, self.fix = bytearray(), [], {}, {}, []

    # --- operandes
    def one(self, c, v):
        b = self.b
        if c == "b": b.append(v)
        elif c == "h": b += struct.pack("<H", v & 0xFFFF)
        elif c == "i": b += struct.pack("<I", v & 0xFFFFFFFF)
        elif c == "f": b += v if isinstance(v, bytes) else struct.pack("<f", v)
        elif c == "s": b += (v if isinstance(v, bytes) else v.encode("ascii")) + b"\0"
        elif c == "P":
            self.fix.append((len(b), v)); b += b"\0\0\0\0"
        elif c in "wv":
            if not isinstance(v, tuple): v = (0xFF, v, 0) if isinstance(v, int) else (0xEE, v, 0) if isinstance(v, float) else (0xDD, v, "") if c == "v" else (0xDD, v)
            b.append(v[0])
            f = sen.typed(v[0], c)
            for k, x in zip(f, v[1:]): self.one(k, x)
        elif c == "E":
            it = iter(v)
            for t in it:
                b.append(t)
                if t in (0, 0x24): self.one("i", next(it))
                elif t == 0x1C: self.ins(*next(it))
                elif t in (0x1E, 0x25): self.one("h", next(it))
                elif t in (0x1F, 0x20, 0x23): self.one("b", next(it))
                elif t == 0x21: self.one("h", next(it)); self.one("b", next(it))
        else: raise ValueError(c)

    def ins(self, op, *a):
        self.b.append(op); a = list(a)
        for c in sen.fmt(op, a):
            self.one(c, a.pop(0))
        if a: raise ValueError("operandes en trop pour %02x : %r" % (op, a))

    # --- fonctions et etiquettes
    def fn(self, name):
        while len(self.b) % 4: self.b.append(0)
        self.names[name] = len(self.b); self.cur = name
    def label(self, n): self.labels[(self.cur, n)] = len(self.b)
    def jump(self, n): self.ins(0x03, (self.cur, n))
    def unless(self, expr, n): self.ins(0x05, expr, (self.cur, n))  # saute si l'expression est fausse
    def link(self):
        for at, to in self.fix:
            struct.pack_into("<I", self.b, at, self.labels[to] if isinstance(to, tuple) else to); self.rel.append(at)
        self.fix = []

    # --- raccourcis
    def call(self, name, *a, where=OWN): self.ins(0x02, where, name, len(a), *a)
    def wait(self, ms): self.ins(0x16, int(ms))
    def ret(self): self.ins(0x01)
    def clip(self, name, loop=0, keep=0, blend=-2.0, start=-1.0, end=-1.0, back=-1.0, mid=0):
        self.ins(0x2C, ME, name, loop, keep, mid, 0, 0, blend, start, end, back, 0, 0)
    def clip_end(self): self.ins(0x2D, ME, 0, 0)
    def work(self, n, v): self.ins(0x0A, n, [0, v, 0x13, 1])
    def voice(self, *ids):
        ids = [i for i in ids if i][:4]
        if ids: self.ins(0x3B, 0x3A, ME, *(ids + [0] * (4 - len(ids))))
    def sound(self, i, vol=1.0): self.ins(0x3B, 0, i, vol, 0, 0.0, 0.0, 0, 0xFFFF, 0.0, 0.0, 0.0, 0.0, "", 0, 0, 0, 0, 0, 0, 0, 0, 0.0)
    def effect(self, i, who, flags, bone, slot, size=1.0):
        self.ins(0x32, 0x0C, ME, i, who, flags, bone, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, size, size, size, slot)
    def speed(self, x): self.ins(0x6C, ME, x)


def selftest():
    import glob
    n = bad = 0
    for p in sorted(glob.glob(sen.GAME + "/data/scripts/ani/dat_en/*.dat")):
        d = open(p, "rb").read(); t = sen.table(d)
        for nm, (a, e) in t.items():
            if nm.startswith(sen.DATA): continue
            try: o, _, _ = sen.decode(d, a, e, raw=True)
            except (sen.Bad, ValueError): continue
            x = Asm()
            for op, at, r in o: x.ins(op, *r)
            x.link(); n += 1
            if bytes(x.b) != d[a:a + len(x.b)]: bad += 1; print("different :", os.path.basename(p), nm)
            if bad > 5: return 1
    print(n, "fonctions reassemblees,", bad, "differentes"); return bad


if __name__ == "__main__": sys.exit(1 if selftest() else 0)
