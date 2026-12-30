"""Mouvement contenu dans un clip d'animation du jeu : de quoi verifier, sans lancer le jeu, qu'une
attaque ou une pose bouge vraiment au moment voulu.
`python3 -I motion.py chr031 BTL_ATTACKa ...` : degres parcourus par les os, par tranche de 1/15 s."""
import math, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pka, sen

STEP = 1 / 15

def blocks(d):
    """{classe: (position, nombre, taille des objets, taille d'un objet)} d'un fichier .phyre."""
    h = struct.unpack_from("<21I", d, 0); at = h[1]
    _, _, types, classes, members, _ = struct.unpack_from("<6I", d, at)
    c = at + 32 + 4 * types; names = c + 36 * classes + 24 * members
    kinds = [struct.unpack_from("<4I", d, c + 36 * i) for i in range(classes)]
    p = h[1] + h[2]; data = p + 36 * h[4]; out = {}
    for i in range(h[4]):
        k, n, _, objects, arrays = struct.unpack_from("<5I", d, p + 36 * i); o = names + kinds[k - 1][2]
        out[d[o:d.index(b"\0", o)].decode()] = (data, n, objects, kinds[k - 1][1] & 0xFFFF); data += objects + arrays
    return out

def motion(d):
    """(debut, fin, [degres par tranche]) : positions en secondes sur la ligne de temps du clip."""
    b = blocks(d); times = {}
    o, n, size, one = b["PAnimationChannelTimes"]; a = o + size
    for i in range(n):
        keys, floats = struct.unpack_from("<2I", d, o + one * i); times.setdefault(keys, struct.unpack_from("<%df" % keys, d, a)); a += 4 * floats
    start, end = min(t[0] for t in times.values()), max(t[-1] for t in times.values())
    turn = [0.0] * (int(round((end - start) / STEP)) + 1)
    o, n, size, one = b["PAnimationChannel"]; a = o + size
    for i in range(n):
        floats, = struct.unpack_from("<I", d, o + one * i + 19); keys, = struct.unpack_from("<I", d, o + one * i + 24)
        if keys > 1 and 4 * keys <= floats <= 4 * keys + 4:   # rotation : un quaternion par cle
            v, t = struct.unpack_from("<%df" % (4 * keys), d, a), times[keys]
            for k in range(keys - 1):
                q = abs(sum(v[4 * k + j] * v[4 * k + 4 + j] for j in range(4)))
                turn[min(len(turn) - 1, int((t[k] - start) / STEP))] += math.degrees(2 * math.acos(min(1.0, q)))
        a += 4 * floats
    return start, end, turn

class Clips:
    def __init__(self, pack=None):
        """`pack` : dossier ou tests/check_cs4.py a ecrit le pack de Cold Steel IV."""
        self.a, self.seen, self.pack = pka.Archive(sen.GAME + "/data/asset/D3D11/assets.pka"), {}, pack
    def loose(self, package, clip):
        """Fichier du clip dans un paquet du pack, ou None."""
        path = "%s/data/asset/D3D11/%s.pkg" % (self.pack, package)
        if not self.pack or not os.path.exists(path): return None
        with open(path, "rb") as f:
            n = struct.unpack("<2I", f.read(8))[1]; rows = [struct.unpack("<64s4I", f.read(80)) for _ in range(n)]
            def get(r): f.seek(r[3]); return pka.lz4(f.read(r[2]), r[1])
            files = {r[0].split(b"\0")[0].decode(): r for r in rows}
            m = re.search(r'<asset symbol="[^"]*_CLIP_%s">.*?path="([^"]+)" type="p_collada"' % re.escape(clip), get(files["asset_D3D11.xml"]).decode(), re.S)
            return get(files[m[1].split("/")[-1]]) if m else None
    def __call__(self, package, clip):
        """Le mouvement du clip, ou None si le paquet ne le contient pas."""
        if (package, clip) not in self.seen:
            if package + ".pkg" in self.a.pk: f = self.a.clip(package + ".pkg", clip); d = self.a.read(package + ".pkg", f) if f else None
            else: d = self.loose(package, clip)
            self.seen[package, clip] = motion(d) if d else None
        return self.seen[package, clip]

if __name__ == "__main__":
    clips = Clips()
    for c in sys.argv[2:]:
        m = clips("C_%s_BT1" % sys.argv[1].upper(), c); print(c, "absent" if not m else "%.2f a %.2f s %s" % (m[0], m[1], [round(x) for x in m[2]]))
