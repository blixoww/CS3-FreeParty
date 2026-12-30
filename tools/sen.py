"""Desassembleur des scripts d'animation CS3 : sen.py <script> [fonction...]
Formats : b octet, h u16, i u32, f float, s texte, P adresse, E expression, w/v valeur typee
(v : avec texte). Une entree {sous-code: format} se lit apres un premier octet."""
import glob, os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ani

GAME = (glob.glob(os.path.expanduser("~/.local/share/Steam/steamapps/common/*Cold Steel III")) + ["."])[0]
_V = "vfvffhhffffs" + "h" * 8 + "f"
OPS = {
    0x00: "", 0x01: "", 0x03: "P", 0x04: "bs", 0x05: "EP", 0x08: "E", 0x0A: "bE", 0x0C: "h", 0x0E: "bbb",
    0x07: {0: "w", 1: "w", 2: "w"}, 0x0D: {0: "bE", None: "b"},
    0x10: "h", 0x11: "h", 0x12: "h", 0x13: "i", 0x14: "i", 0x15: "i", 0x16: "h", 0x17: "hh", 0x18: "bE",
    0x1E: "hbbs", 0x2A: {0: "hssb", 1: "hssb", 2: "hssb", 3: "hssb", None: "h"},
    0x2B: {0: "ibbibib", 1: "ibbhhhh", None: "ibb"},
    0x2C: "hsbbbbbffffbb", 0x2D: "hib", 0x2E: {1: "hbffb", 2: "hbb", 3: "hbb", None: "hb"},
    0x2F: {0: "hss", 1: "hss", 2: "hss", 4: "hss", 5: "hss", 6: "hi", 7: "hi", 8: "hb" + "s" * 16, 9: "hb",
           0xA: "hss", 0xB: "hss", 0xC: "hss", 0xE: "hiss", 0xF: "hb", None: "h"},
    0x30: "bhssfffffffff", 0x31: "bs",
    0x32: {0xA: "hbs", 0xB: "hb", 0xC: "hvhiwwwwfffwwwb", 0xD: "hbb", 0xE: "hbb", 0xF: "hhb", 0x10: "hhb",
           0x11: "hb", 0x12: "hh", 0x13: "hbh", 0x14: "hbffffhb", 0x15: "hbffffhb", 0x16: "bs", 0x17: "hbf",
           0x18: "hbh", 0x19: "bff", 0x1A: "s", 0x1B: "h", 0x1C: "is", 0x1D: "i", None: ""},
    0x34: "bffff", 0x35: "bhi",
    0x36: {0: "", 2: "bfffh", 3: "bhsfffh", 0x14: "bhsfffh", 4: "bfffhb", 5: "bfh", 0x16: "bfh", 6: "hh", 7: "h",
           0x17: "h", 8: "bh", 9: "fff", 0xA: "fffhhhhhb", 0xB: "bfh", 0xC: "bfffh", 0xD: "bhsfffh", 0xE: "bhhfh",
           0xF: "hfff", 0x11: "bfffhb", 0x12: "h", 0x13: "hsbfffhb", 0x15: "bfib", 0x1F: "bff", 0x18: "bsfff",
           0x19: "bsfff", 0x1A: "sbfffbbb", 0x1B: "ff", 0x28: "fff", 0x29: "fff", 0x2A: "f", 0x2B: "f", 0x2C: "h",
           0x2D: "h", 0x2E: "b", None: ""},
    0x38: "hbbs", 0x39: "hbsifi", 0x3A: {0: "hffhb", 4: "hffhb", 1: "hb", 2: "b", 3: "fhb", 5: "hh", 6: "h",
                                         8: "hb", 9: "b", None: ""},
    0x3B: {0: _V, 0x32: _V, 1: "vv", 0x33: "vv", 2: "v", 0x34: "v", 3: "vfh", 0x35: "vfh", 4: "vfhb", 0x36: "vfhb",
           5: "hh", 0x37: "hh", 0x65: "iiiiiiifiiiiifi", 0x96: "h", 0x39: "h", 0x3A: "hvvvv", 0x3B: "i", 0x3C: "i", 0x3E: "h", 0x64: "iff", 0xFB: "b",
           0xFD: "b", 0xFE: "h", 0xFF: "fff", None: ""},
    0x45: "hfffhh", 0x46: {1: "hhhfff", 3: "hhhf", None: "hhh"}, 0x60: "hbs", 0x6C: "hf", 0x76: "hsshffff",
    0x80: "f", 0x9A: "hfff", 0xAE: "sh",
    0x33: {0: "hhb", 1: "hvvb", 2: "bh", 3: "h", 4: "b", 5: "bs", 7: "bs", 6: "b", 8: "b", 9: "h", 0xA: "hh",
           0xB: "hi", 0xC: "hi", 0xD: "h", 0xE: "hhi", 0xF: "hh", 0x10: "h", 0x13: "hhhiii", 0x14: "h", 0x15: "hfffff",
           0x17: "hi", 0x19: "i", 0x1A: "i", 0x1E: "hhss", 0x20: "hff", 0x26: "b", 0x27: "bhffff", 0x2D: "h",
           0x2E: "h", 0x2F: "hh", 0x1F: "h", 0x30: "h", 0x32: "hss", 0x35: "hi", 0x36: "hffff", 0x37: "hhfh",
           0x38: "hhfffffb", 0x39: "hhffffbb", 0x3A: "h", 0x3B: "b", 0x3D: "hbfffb", 0x4B: "hb", 0x48: "h",
           0x65: "h", 0x66: "h", 0x6C: "h", 0x46: "fff", 0x4A: "f", 0x3C: "hhff", 0x6B: "h",
           0x33: "hhffffbb", 0x77: "h", 0xB5: "b", 0xBA: "vs", 0xBB: "vv", 0xBC: "bbbb", 0x62: "hb", 0x52: "hb",
           0x5A: "hi", 0x5B: "bi", 0x5C: "b", 0x61: "hbiiii", 0x63: "h", 0x6E: "hhffff", 0x73: "h", 0x74: "h",
           0x78: "hh", 0x7B: "hh", 0x7D: "b", 0x7E: "fhb", 0x83: "hh", 0x89: "h", 0x8E: "hh", 0x8F: "h", 0x90: "b",
           0x91: "hh", 0x92: "ff", 0x94: "hhh", 0x98: "h", 0x9E: "hs", 0xAE: "h", 0xAF: "h", 0xB4: "hvvvv", 0xB6: "ff",
           0xB7: "bhiiib", 0xB8: "hb", 0xBF: "h", 0xC0: "h", 0xC1: "i", 0xC2: "h", None: ""},
    0x84: {3: "hsb", None: "ffff"}, 0x22: "hsb", 0x5D: "hsfffffffffhh", 0x37: "hffff", 0x41: "hb", 0x5C: "hbs", 0x1F: "hb", 0x51: "fffffhffff", 0x52: "bh",
    0x3C: {1: "hss", 3: "hsssss", 4: "hs", None: "h"}, 0x3D: "hffb", 0x3E: "hhfb", 0x3F: "h", 0x42: "bhfffffhb",
    0x43: {0xFF: "hh", 0xFE: "h", 5: "h", 0x69: "h", 6: "h", 0x6A: "h", 0xA: "h", 0xB: "h", 0xC: "h", None: "hfh"},
    0x44: "hbfhf", 0x48: "bhhh", 0x4A: "ffffhb", 0x4B: "hffffhb", 0x4C: "hfffhb", 0x4D: "hb", 0x4E: "ffb",
    0x4F: {0: "hihhii", 2: "hhhh", 3: "hiiiihb", 4: "hh", 5: "hh", None: "h"}, 0x50: "v",
    0x54: {**{k: "i" + "b" * 28 for k in (0, 1, 3, 8)}, 0xA: "b", 0xE: "b", 0xB: "h", 0x18: "hb", 0xD: "sshh",
           0x14: "ssiii", 0x15: "s", 0x17: "ib", 0x30: "v", 0x24: "h", 0x22: "h", 0x28: "h", 0x19: "ss", 0x1C: "si",
           0x21: "hf", 0x23: "hhhf", 0x26: "biis", 0x29: "bh", 0x2C: "bff", 0x34: "i", 0x35: "hisss", 0x37: "hbbb",
           0x38: "bi", 0x39: "h", 0x3A: "hhffffb", 0x3B: "hhff", 0x3C: "b" * 10, 0x3E: "bsi", 0x40: "h", 0x4B: "h",
           0x42: "hh", 0x44: "fff", 0x45: "i", 0x46: "i", 0x47: "bh", 0x48: "hf", 0x49: "hh", 0x4A: "hh", 0x4C: "hhb",
           0x4D: "i", 0x50: "f", 0x51: "hsb", 0x52: "hhb", 0x53: "hh", None: ""},
    0x56: "bbbffff", 0x5A: "hhsbh", 0x5E: {0: "hfhhhfhfff", None: "h"}, 0x62: "", 0x63: "hb",
    0x65: {0: "sh", 1: "sh", 2: "sf", None: "s"}, 0x66: {2: "hi", 3: "h", None: "hh"},
    0x69: {0: "hhbbb", **{k: "h" for k in (1, 4, 7, 8, 9, 0xB, 0x13)}, 2: "hhh", 3: "hhh", 5: "hhh", 0xA: "hhb",
           0xC: "hh", 0xD: "hh", 0x12: "hh", 6: "hhhi", None: ""},
    0x6F: "bhi", 0x70: {0: "hhb", 1: "hb", 7: "hb", 0xB: "hb", 4: "hbb", 9: "hbb", 0xC: "hbb", 2: "hh", 3: "hhbb",
                        5: "hhbb", 6: "hbbbb", 8: "hhh", 0xA: "hii", None: ""},
    0x7A: {0: "s", 1: "hs", 2: "hs", None: ""}, 0x7B: {1: "sbh", None: ""}, 0x7C: {0: "bhhhhhhh", None: ""},
    0x7E: {2: "h", 6: "h", 3: "fff", 4: "h", 5: "f", None: ""}, 0x86: "bhhhhhhiiis", 0x87: "bi", 0x88: "h", 0x89: "h",
    0x8A: {0: "hhss", 1: "hhss", 2: "h", 3: "hfffffffff", 0xFE: "hsf", 0xFF: "hsf", 0x32: "hs", 0x33: "hs", None: ""},
    0x8B: "fffffb", 0x90: "si", 0x92: "bh", 0x94: {0: "i", None: ""}, 0x95: {0: "ssbh", None: ""}, 0x99: "h",
    0x9B: {0: "h", None: ""}, 0x9C: {0: "bhhi", 2: "h", None: ""}, 0x9D: "bb", 0x9E: {0xF: "b", 0x11: "hb", 0x12: "bb", None: ""},
    0xA1: "fffhh", 0xA3: "hh", 0xA6: "hfff", 0xA8: "i", 0xA9: "b",
    0xAC: {0: "b", 1: "i", 2: "i", 3: "v", 4: "v", 5: "h", 7: "h", 9: "h", None: ""}, 0xAD: {2: "f", 0: "b", 1: "b", 3: "b", None: ""},
    0xB1: "bhi", 0xB2: "bh", 0xB3: "ffffi", 0xB4: "", 0xB5: "hbfff", 0xB6: "hb", 0xB7: "bh",
    0xBC: {0: "hv" + "f" * 16, 1: "hv" + "f" * 16, 2: "hvb", 4: "hvhh", 5: "hvhh", 7: "hvffhh", 8: "hvi", 9: "hvffffffhh",
           0xA: "hvff", 0xB: "hvf", 0xC: "hvsff", 0xD: "hvf", 0xE: "hvvf", 0xF: "hvhfs", 0x10: "hviih", 0x11: "hvsii",
           0x12: "hvsii", None: "hv"},
    0xBE: "hbff", 0xC2: "b", 0xC3: {0: "bii", 1: "b", None: ""},
    0xC4: {1: "b", 2: "bh", 3: "h", 4: "bwffff", 5: "bb", None: ""}, 0xC5: {0: "b", None: ""},
    0xC6: {0: "b", 2: "hb", 3: "hb", 4: "hi", 5: "hi", 6: "h", 7: "h", None: ""}, 0xC7: {1: "hi", None: ""}, 0xC8: "bhi",
    0xCA: {0: "i", None: ""}, 0xCC: "b",
}

class Bad(Exception): pass

def typed(t, c):
    """Format de la suite d'une valeur typee, selon son premier octet."""
    return {0x11: "fb", 0x33: "fb", 0x22: "ff", 0x44: "fb" + ("s" if c == "v" else ""), 0xDD: "ss" if c == "v" else "s",
            0xFF: "ib", 0xEE: "fb"}.get(t, "")

def fmt(op, v):
    """Formats des operandes d'une instruction, une lettre a la fois ; `v` : la liste des operandes
    encore a ecrire (ou a lire, voir Reader.ins), dont les premieres choisissent la suite."""
    if op == 2:
        yield "b"; yield "s"; n = v[0]; yield "b"
        for _ in range(n): yield "w"
    elif op == 6:
        yield "E"; n = v[0]; yield "b"
        for _ in range(n): yield "i"; yield "P"
        yield "P"
    elif op == 0x40:
        yield "h"; k = v[0]; yield "h"
        yield from "f" * (3 + (0xFE02 <= k <= 0xFE04)) + "fbh"
    elif op in (0xC0, 0x98):
        h = v[0]; yield "h"
        yield from {0xC0: {2: "f", 3: "sffffff", 4: "sb"}, 0x98: {1: "f", 2: "f", 3: "hb", 0xBB8: "ffhf", 0x3E8: "fb", 0x3E9: "fb"}}[op].get(
            h, "f" if op == 0xC0 else "")
    elif op == 0x75:
        c = v[0]; yield "b"; k = v[0]; yield "b"
        yield from {0: "hii", 1: "si", 2: "bhhb", 4: "b", 5: "hi", 6: "h", 7: "h"}.get(c, "") if k < 4 else ""
    elif op == 0x54 and v[0] in (0x2B, 0x31, 0x4F):
        c = v[0]; yield "b"; k = v[0]; yield "b"
        yield from {0x2B: {0: "sh"}, 0x31: {0: "hhffbb", 1: "h"}, 0x4F: {0: "bh", 1: "b", 2: "hhb", 3: "h", 4: "bhbb", 10: "hbfh"}}[c].get(k, "")
    else:
        f = OPS[op]
        if isinstance(f, dict):
            s = v[0]; yield "b"; f = f.get(s, f.get(None))
        yield from f

class Reader:
    def __init__(self, d, a, end, raw=False): self.d, self.a, self.end, self.raw = d, a, end, raw
    def take(self, n):
        if self.a + n > self.end: raise Bad("fin")
        self.a += n; return self.d[self.a - n:self.a]
    def one(self, c):
        a = self.a
        if c == "b": return self.take(1)[0]
        if c == "h": return struct.unpack("<H", self.take(2))[0]
        if c in "iP":
            v = struct.unpack("<I", self.take(4))[0]
            if c == "P": self.ptr.append(a); return v if self.raw else "P:%x" % v
            return v
        if c == "f" and self.raw: return self.take(4)
        if c == "f": return "%g" % struct.unpack("<f", self.take(4))[0] + "f"
        if c == "s":
            z = self.d.index(0, a, self.end); self.a = z + 1; self.str.append(a)
            return self.d[a:z] if self.raw else repr(self.d[a:z].decode("latin1"))
        if c in "wv":
            t = self.take(1)[0]
            f = typed(t, c)
            return (t if self.raw else "%02x" % t, *[self.one(x) for x in f])
        if c == "E":
            out = []
            while True:
                t = self.take(1)[0]; out.append(t if self.raw else "%02x" % t)
                if t == 1: return out
                if t in (0, 0x24): out.append(self.one("i"))
                elif t == 0x1C: i = self.ins(); out.append((i[0], *i[2]) if self.raw else i)
                elif t in (0x1E, 0x25): out.append(self.one("h"))
                elif t in (0x1F, 0x20, 0x23): out.append(self.one("b"))
                elif t == 0x21: out += [self.one("h"), self.one("b")]
    def ins(self):
        a = self.a; op = self.take(1)[0]
        if op == 2:
            r = [self.one("b"), self.one("s")]; n = self.one("b"); return (op, a, r + [n] + [self.one("w") for _ in range(n)])
        if op == 6:
            r = [self.one("E")]; n = self.one("b"); r.append(n)
            for _ in range(n): r += [self.one("i"), self.one("P")]
            return (op, a, r + [self.one("P")])
        if op in (0x40, 0xC0, 0x98):  # la suite depend d'une valeur sur 16 bits
            h = self.one("h"); r = [h]
            if op == 0x40:
                k = self.one("h"); r += [k] + [self.one("f") for _ in range(3 + (0xFE02 <= k <= 0xFE04))]
                return (op, a, r + [self.one("f"), self.one("b"), self.one("h")])
            f = {0xC0: {2: "f", 3: "sffffff", 4: "sb"}, 0x98: {1: "f", 2: "f", 3: "hb", 0xBB8: "ffhf", 0x3E8: "fb", 0x3E9: "fb"}}[op].get(
                h, "f" if op == 0xC0 else "")
            return (op, a, r + [self.one(c) for c in f])
        if op == 0x75:
            c, k = self.one("b"), self.one("b")
            f = {0: "hii", 1: "si", 2: "bhhb", 4: "b", 5: "hi", 6: "h", 7: "h"}.get(c, "") if k < 4 else ""
            return (op, a, [c, k] + [self.one(x) for x in f])
        if op == 0x54 and self.d[self.a] in (0x2B, 0x31, 0x4F):
            c, k = self.one("b"), self.one("b")
            f = {0x2B: {0: "sh"}, 0x31: {0: "hhffbb", 1: "h"}, 0x4F: {0: "bh", 1: "b", 2: "hhb", 3: "h", 4: "bhbb", 10: "hbfh"}}[c].get(k, "")
            return (op, a, [c, k] + [self.one(x) for x in f])
        if op not in OPS: raise Bad("op %02x a %x" % (op, a))
        f = OPS[op]; r = []
        if isinstance(f, dict):
            s = self.one("b"); r.append(s)
            if s not in f and None not in f: raise Bad("op %02x/%02x" % (op, s))
            f = f.get(s, f.get(None))
        return (op, a, r + [self.one(c) for c in f])

def decode(d, a, end, raw=False):
    """Instructions [(op, adresse, operandes)], positions des adresses, positions des textes."""
    r = Reader(d, a, end, raw); r.ptr, r.str = [], []; out = []
    while r.a < end:
        if out and out[-1][0] == 1 and not any(d[r.a:end]): break
        out.append(r.ins())
    starts = {i[1] for i in out}
    for p in r.ptr:
        t = struct.unpack_from("<I", d, p)[0]
        if t not in starts and not a <= t <= end: raise Bad("saut hors fonction %x" % t)
        if t not in starts: raise Bad("saut entre deux instructions %x" % t)
    return out, r.ptr, r.str

def table(d):
    fo, no, n = struct.unpack_from("<I", d, 8)[0], *struct.unpack_from("<2I", d, 16)
    names = []
    for i in range(n):
        o, = struct.unpack_from("<H", d, no + 2 * i); names.append(d[o:d.index(0, o)].decode("latin1"))
    offs = struct.unpack_from("<%dI" % n, d, fo); s = sorted(set(offs)) + [len(d)]
    return {nm: (o, s[s.index(o) + 1]) for nm, o in zip(names, offs)}

def script(name, lang="en"): return open(f"{GAME}/data/scripts/ani/dat_{lang}/{name}.dat", "rb").read()

DATA = ("_", "AnimeClipTable", "FieldMonsterData", "FieldFollowData", "PTN_TABLE", "FC_auto")
if __name__ == "__main__":
    d = script(sys.argv[1]); t = table(d); bad = {}; ok = 0
    for nm, (a, e) in t.items():
        if nm.startswith(DATA) or (sys.argv[2:] and nm not in sys.argv[2:]): continue
        try:
            o, _, _ = decode(d, a, e); ok += 1
            if sys.argv[2:]:
                print("==", nm, hex(a))
                for op, at, r in o: print("  %x %02x" % (at, op), *r)
        except (Bad, ValueError) as x: bad.setdefault(str(x)[:8], []).append(nm)
    print(ok, "lues ;", {k: (len(v), v[:3]) for k, v in bad.items()})
