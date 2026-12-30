"""Fichiers PhyreEngine (.phyre) de Cold Steel IV remis au format de Cold Steel III.

Un fichier = en-tete, description des classes, listes d'objets, liens (codes en longueur variable), index et sommets.
Trois differences entre les deux jeux :
  - un membre renomme (PAnimationClipBinding.m_bindingSize) ;
  - trois membres de plus dans PMeshInstance, donc des numeros de membres et des positions a decaler ;
  - la place des reglages de materiau, qui depend du shader. Les shaders du 4 attendent des donnees que le moteur du 3 ne
    fournit pas : on prend toujours ceux du 3, qui contiennent eux-memes la disposition attendue.
Verifie sur les fichiers communs aux deux jeux : le resultat est identique a l'original du 3."""
import struct

CUT, END = 21, 94   # octets de PMeshInstance propres au 4
EXTRA = [b"m_prevWorldMatrix", b"m_prevGlobalMatrixStack", b"m_renderPassAttr"]
ALIGN = {"PParameterBuffer": 16, "PSkeletonJointBounds": 4, "PSkinBoneRemap": 4, "PWorldMatrix": 4}


def _get(b, p):
    v = s = 0
    while True:
        c = b[p]; p += 1; v |= (c & 127) << s; s += 7
        if c < 128: return v, p


def _put(v):
    o = b""
    while v > 127: o += bytes([v & 127 | 128]); v >>= 7
    return o + bytes([v])


def _pick(b, p, how, n):
    """Objets vises par un lien : tous, masque, liste ou intervalle."""
    if how == 0: return range(n), p
    if how == 4:
        w = (n + 7) // 8; return [j for j in range(n) if b[p + j // 8] >> (j % 8) & 1], p + w
    if how == 2:
        c, p = _get(b, p)
        if n < 256: return list(b[p:p + c]), p + c
        out = []
        for _ in range(c): x, p = _get(b, p); out.append(x)
        return out, p
    if how == 6:
        s, p = _get(b, p); step, p = _get(b, p); c, p = _get(b, p); return [s + step * j for j in range(c)], p
    raise ValueError(f"choix d'objets inconnu : {how}")


class Link:
    """Une entree : octet d'options, cle (membre*2 ou position*2+1), puis [(objet, valeurs)]."""
    def __init__(self, b, p, n, array):
        self.at = p; t = b[p]; self.key_at = p + 1; self.key, p = _get(b, p + 1); self.key_end = p; same = None; self.items = []
        if not array and t & 0x20: same, p = _get(b, p)
        def value(p):
            r = {}
            if array:
                if not t & 8: r["n"], p = _get(b, p)
                r["at"], p = _get(b, p); return r, p
            r["obj" if t & 0x10 else "user"], p = _get(b, p)
            if t & 0x10:
                if t & 0x20: r["list"] = same
                else: r["list"], p = _get(b, p)
            if not t & 8: r["n"], p = _get(b, p)
            if t & 0x10 and not t & 0x40: r["off"], p = _get(b, p)
            return r, p
        how = t & 7
        if how == 5:
            c, p = _get(b, p)
            for _ in range(c):
                j = 0
                if n >= 256: j, p = _get(b, p)
                elif n > 1: j = b[p]; p += 1
                r, p = value(p); self.items.append((j, r))
        elif how == 1:   # groupes d'objets de meme valeur, jusqu'a les couvrir tous : le nombre total borne la boucle
            self.items = None; self.group = (b, p, value, n)
        else:
            who, p = _pick(b, p, how, n)
            for j in who: r, p = value(p); self.items.append((j, r))
        self.end = p

    def groups(self, left):
        b, p, value, n = self.group; self.items = []
        while len(self.items) < min(n, left):
            how = b[p]; r, p = value(p + 1); who, p = _pick(b, p, how, n); self.items += [(j, r) for j in who]
        self.end = p


class Cluster:
    def __init__(self, d):
        self.d = d; self.h = h = list(struct.unpack_from("<21I", d)); assert d[:4] == b"RYHP" and h[1] == 84, "fichier PhyreEngine inattendu"
        a = h[1]; _, size, nt, nc, nm, ns, self.x, self.y = struct.unpack_from("<8I", d, a); p = a + 32; self.magic = d[a:a + 4]
        self.types = list(struct.unpack_from(f"<{nt}I", d, p)); p += 4 * nt
        self.classes = [list(struct.unpack_from("<9I", d, p + 36 * i)) for i in range(nc)]; p += 36 * nc
        self.members = [list(struct.unpack_from("<6I", d, p + 24 * i)) for i in range(nm)]; p += 24 * nm
        self.names = d[p:p + ns]; p = a + h[2]
        self.lists = [list(struct.unpack_from("<9I", d, p + 36 * i)) for i in range(h[4])]; p += 36 * h[4]
        self.kind = [self.name(self.classes[l[0] - 1][2]).decode() for l in self.lists]
        self.objects, self.arrays = [], []
        for l in self.lists: self.objects.append(d[p:p + l[3]]); self.arrays.append(d[p + l[3]:p + l[2]]); p += l[2]
        end = len(d) - h[18] - h[19] - h[20]; a = end - h[5] - h[7]; self.middle = d[p:a]; self.user = p   # (y compris les liens de tableaux de pointeurs, inchanges)
        self.tail = d[end:]; self.pointers, self.offsets = [], []; p = a
        for out, k in ((self.pointers, 7), (self.offsets, 6)):
            for l in self.lists:
                left = l[k]; L = []
                while left > 0:
                    e = Link(d, p, l[1], k == 6)
                    if e.items is None: e.groups(left)
                    p = e.end; left -= len(e.items); L.append(e)
                assert left == 0, "liens mal lus"; out.append(L)
            assert p == a + h[7] + (h[5] if k == 6 else 0), "liens mal lus"
        self.raw = {}   # listes dont les liens sont recrits : (est un tableau, liste) -> octets

    def name(self, o): return self.names[o:self.names.index(0, o)]

    def text(self, i, at): a = self.arrays[i]; return a[at:a.index(0, at)]

    def user_bytes(self, n):
        """Donnee utilisateur numero n (a partir de 1)."""
        q = self.user + self.h[13] + 12 * (n - 1); _, size, at = struct.unpack_from("<3I", self.d, q); return self.d[self.user + at:self.user + at + size]

    def write(self, key=lambda i, k: k):
        """Recompose le fichier. key : nouvelle cle d'un lien."""
        h = self.h[:]; new = b""; types = [t for t in self.types]
        body = struct.pack(f"<{len(types)}I", *types) + b"".join(struct.pack("<9I", *c) for c in self.classes) + b"".join(struct.pack("<6I", *m) for m in self.members) + self.names
        space = self.magic + struct.pack("<7I", 32 + len(body), len(types), len(self.classes), len(self.members), len(self.names), self.x, self.y) + body
        data = []; at = 0; lists = [l[:] for l in self.lists]
        for i, l in enumerate(lists):
            o, a = self.objects[i], self.arrays[i]; end = at + len(o) + len(a)
            if i + 1 < len(lists): n = ALIGN.get(self.kind[i + 1], 8); a += bytes(-end % n)
            l[2], l[3], l[4] = len(o) + len(a), len(o), len(a); data.append(o + a); at += l[2]
        links = []
        for out, array in ((self.pointers, False), (self.offsets, True)):
            b = b""
            for i, L in enumerate(out):
                if (array, i) in self.raw: b += self.raw[array, i]; continue
                for e in L: b += self.d[e.at:e.at + 1] + _put(key(i, e.key)) + self.d[e.key_end:e.end]
            links.append(b)
        h[2] = len(space); h[7], h[5] = map(len, links); h[8] = sum(l[7] for l in lists); h[6] = sum(l[6] for l in lists); h[14] += at - sum(l[2] for l in self.lists)
        return struct.pack("<21I", *h) + space + b"".join(struct.pack("<9I", *l) for l in lists) + b"".join(data) + self.middle + b"".join(links) + self.tail


def _materials(c):
    """[(liste PParameterBuffer, premiere definition, nombre, {position: lien})] ; la derniere definition nomme chaque reglage."""
    out = []
    for i, k in enumerate(c.kind):
        if k == "PParameterBuffer":
            assert c.lists[i][1] == 1; f = {e.key: e.items[0][1] for e in c.pointers[i]}; out.append((i, f[41]["obj"], f[41]["n"], f))
    return out


def _definitions(c):
    """(numero de la liste, [(nom, 13 octets)])"""
    i = c.kind.index("PShaderParameterDefinition"); name = {j: r["at"] for e in c.offsets[i] for j, r in e.items}; o = c.objects[i]
    return i, [(c.text(i, name[j]), o[13 * j:13 * j + 13]) for j in range(c.lists[i][1])]


def _field(rec): return struct.unpack_from("<xxBBBHHI", rec)   # genre, type, ?, place, taille, place dans le shader


def shaders(d):
    """Empreintes des shaders dont un modele a besoin."""
    c = Cluster(d); i = c.kind.index("PAssetReferenceImport") if "PAssetReferenceImport" in c.kind else None
    if i is None: return []
    return [n for e in c.offsets[i] for j, r in e.items for n in [c.text(i, r["at"])] if n.startswith(b"shaders/")]


def convert(d, shader=None):
    """Fichier du 4 -> fichier du 3. shader(nom du 4) -> (nom du 3, contenu du .fx.phyre du 3), necessaire pour un modele."""
    c = Cluster(d); first = None; i = 0; gone = []
    for k in c.classes:
        n = k[3]
        if c.name(k[2]) == b"PMeshInstance" and k[1] & 0xFFFFFF == 228:
            gone = [j for j in range(i, i + n) if CUT <= c.members[j][2] < END]; first = gone[0]; assert [c.name(c.members[j][0]) for j in gone] == EXTRA
            for j in range(i, i + n):
                if c.members[j][2] >= END: c.members[j][2] -= END - CUT
            k[1] -= END - CUT; k[3] -= 3
        i += n
    drop = {c.members[j][0] for j in gone}; c.members = [m for j, m in enumerate(c.members) if j not in gone]; at = {}; new = b""; o = 0
    while o < len(c.names):
        s = c.name(o)
        if o not in drop: at[o] = len(new); new += (b"m_spuBindingSize" if s == b"m_bindingSize" else s) + b"\0"
        o += len(s) + 1
    c.types = [at[t] for t in c.types]; c.names = new
    for k in c.classes: k[2] = at[k[2]]
    for m in c.members: m[0] = at[m[0]]
    if gone:
        for i, k in enumerate(c.kind):
            if k == "PMeshInstance":
                b = c.objects[i]; b = b"".join(b[228 * j:228 * j + CUT] + b[228 * j + END:228 * j + 228] for j in range(c.lists[i][1])); c.objects[i] = b + bytes(-len(b) % 4)
                extra = [e for e in c.pointers[i] if e.key & 1 and CUT <= e.key >> 1 < END]   # matrices de l'image precedente
                c.pointers[i] = [e for e in c.pointers[i] if e not in extra]; c.lists[i][7] -= sum(len(e.items) for e in extra)
                spans = sorted(((r["list"], r["obj"], r["n"]) for e in extra for _, r in e.items), reverse=True)
                for m, start, n in spans:   # retirees quand elles terminent leur liste ; sinon elles restent, inutilisees
                    size = len(c.objects[m]) // c.lists[m][1]
                    if start + n == c.lists[m][1] and c.kind[m] == "PMatrix4": c.lists[m][1] = start; c.objects[m] = c.objects[m][:start * size]
            elif k in ("PNode", "PShaderParameterDefinition"):   # textes : le bourrage final depend de la place, on le refait
                ends = [r["at"] + len(c.text(i, r["at"])) + 1 for e in c.offsets[i] for j, r in e.items]
                if ends: n = max(ends); c.arrays[i] = c.arrays[i][:n + n % 2]
    def key(i, v):
        if not gone: return v
        if v & 1 == 0:
            assert v // 2 not in gone; return v - 6 if v // 2 > first else v
        return v - 2 * (END - CUT) if c.kind[i] == "PMeshInstance" and v >> 1 >= END else v
    if shader and "PParameterBuffer" in c.kind: _retarget(c, shader, first)
    return c.write(key)


def _retarget(c, shader, first):
    imp = c.kind.index("PAssetReferenceImport"); names = {j: r["at"] for e in c.offsets[imp] for j, r in e.items}
    where, defs = _definitions(c); out = []; edits = {}; shared = {}
    for i, start, count, links in _materials(c):
        old = defs[start:start + count]; variant = next(v["user"] for k, v in links.items() if k & 1 == 0)
        n = int.from_bytes(c.user_bytes(variant)[-2:], "big"); at = names[n]; mine = c.text(imp, at)
        target, data = shader(mine.decode()); target = target.encode()
        if target != mine: assert len(target) == len(mine); edits[at] = target
        s = Cluster(data); (si, a, m, _), = _materials(s); _, theirs = _definitions(s); theirs = theirs[a:a + m]
        have = {n: _field(r) for n, r in old}; src = c.objects[i]; layout = [(n, r[:9]) for n, r in old] == [(n, r[:9]) for n, r in theirs]
        begin = shared.setdefault((start, count, target), len(out))   # deux materiaux de meme shader partagent leurs definitions
        if begin == len(out): out += theirs
        if layout and begin == start: continue   # meme disposition : seule la place dans le shader a pu changer
        dst = bytearray(s.objects[si]); keep = {41: dict(obj=begin, list=where, n=m)}; low = {}
        for n, r in theirs:
            kind, t, _, place, size, _ = _field(r)
            if n not in have:
                assert kind not in (0x42,), f"texture absente du modele : {n.decode()}"
                if kind == 0x47: low[place] = have[b"LinearWrapSamplerState"][3], kind
                continue
            assert have[n][4] == size, n; p = have[n][3]; low[place] = p, kind
            if kind not in (0x42, 0x47): dst[place:place + size] = src[p:p + size]
            else: dst[place:place + size] = src[p:p + size]
        for place, (p, kind) in low.items():
            for k, v in links.items():
                if k & 1 and k != 41 and p <= k >> 1 < p + 24: keep[(place + (k >> 1) - p) * 2 + 1] = v
        enc = b"".join(bytes([0x48]) + _put(k - 6 if first is not None and k // 2 > first else k) + _put(v["user"]) for k, v in links.items() if k & 1 == 0)
        for k, v in sorted(keep.items()):
            if "n" in v: enc += b"\x50" + _put(k) + _put(v["obj"]) + _put(v["list"]) + _put(v["n"])
            elif "user" in v: enc += b"\x48" + _put(k) + _put(v["user"])
            else: assert "off" not in v; enc += b"\x58" + _put(k) + _put(v["obj"]) + _put(v["list"])
        c.raw[False, i] = enc; c.lists[i] = c.lists[i][:]; c.lists[i][7] = len(keep) + sum(k & 1 == 0 for k in links)
        c.objects[i] = bytes(dst); c.arrays[i] = b""
    a = bytearray(c.arrays[imp])
    for at, t in edits.items(): a[at:at + len(t)] = t
    c.arrays[imp] = bytes(a); c.objects[where] = b"".join(r for _, r in out); c.objects[where] += bytes(len(c.objects[where]) % 2)
    if [n for n, _ in out] != [n for n, _ in defs]:
        table = b""; pos = {}
        for n in sorted({n for n, _ in out}): pos[n] = len(table); table += n + b"\0" + b"\0" * ((len(n) + 1) % 2)
        c.arrays[where] = table; c.raw[True, where] = b"\x08" + _put(c.offsets[where][0].key) + b"".join(_put(pos[n]) for n, _ in out)
        c.lists[where][1] = len(out); c.lists[where][6] = len(out)
