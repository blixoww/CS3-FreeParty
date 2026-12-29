"""Liste des paquets d'un assets.pka (CS3) sans rien decompresser."""
import re, struct

def packages(path):
    out = {}
    with open(path, "rb") as f:
        magic, n = struct.unpack("<2I", f.read(8))
        assert magic == 0x7FF7CF0D
        for _ in range(n):
            h = f.read(36); name = h[:32].split(b"\0")[0].decode(); k, = struct.unpack_from("<I", h, 32)
            b = f.read(96 * k)
            out[name] = [b[i * 96:i * 96 + 64].split(b"\0")[0].decode() for i in range(k)]
    return out

def lz4(src, usize):
    out = bytearray(); i = 0; n = len(src)
    while i < n:
        t = src[i]; i += 1; l = t >> 4
        if l == 15:
            while True:
                b = src[i]; i += 1; l += b
                if b != 255: break
        out += src[i:i + l]; i += l
        if i >= n: break
        d = src[i] | src[i + 1] << 8; i += 2; m = t & 15
        if m == 15:
            while True:
                b = src[i]; i += 1; m += b
                if b != 255: break
        m += 4; s = len(out) - d
        if d >= m: out += out[s:s + m]
        else:
            for k in range(m): out.append(out[s + k])
    assert len(out) == usize
    return bytes(out)

class Archive:
    """Lecture de fichiers : read(paquet, fichier)."""
    def __init__(self, path):
        self.f = open(path, "rb"); f = self.f
        magic, n = struct.unpack("<2I", f.read(8)); assert magic == 0x7FF7CF0D
        self.pk, self.names = {}, {}
        for _ in range(n):
            h = f.read(36); k, = struct.unpack_from("<I", h, 32); b = f.read(96 * k)
            self.pk[h[:32].split(b"\0")[0].decode()] = {
                b[i * 96:i * 96 + 64].split(b"\0")[0].decode(): b[i * 96 + 64:i * 96 + 96] for i in range(k)}
        m, = struct.unpack("<I", f.read(4)); t = f.read(52 * m)
        self.loc = {t[i * 52:i * 52 + 32]: struct.unpack_from("<Q3I", t, i * 52 + 32) for i in range(m)}
    def clip(self, pkg, name):
        """Fichier d'une animation, ou None. Son nom est dans asset_D3D11.xml : celui du fichier
        differe parfois (BTL_CRAFT00_01 de chr035 est chr035_550.dae.phyre)."""
        if pkg not in self.names:
            files = self.pk.get(pkg, {}); found = self.names[pkg] = {}
            if "asset_D3D11.xml" in files:
                x = self.read(pkg, "asset_D3D11.xml").decode("utf-8", "replace")
                for s, f in re.findall(r'symbol="[^"]*?_CLIP_([^"]+)">\s*<cluster path="(?:[^"]*/)?([^"/]+)"', x):
                    if f in files: found.setdefault(s, f)
        return self.names[pkg].get(name)
    def read(self, pkg, name):
        off, cs, us, ty = self.loc[self.pk[pkg][name]]
        self.f.seek(off); d = self.f.read(cs)
        return lz4(d, us) if ty == 4 else d
