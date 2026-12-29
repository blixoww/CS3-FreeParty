"""Fonctions d'un script d'animation CS3. En-tete u32[8] : {0x20, 0x20, corps, taille, noms, nb, fin, 0xABCDEF00}."""
import struct

def functions(path):
    d = open(path, "rb").read()
    _, _, fo, _, no, n, _, magic = struct.unpack_from("<8I", d)
    assert magic == 0xABCDEF00, path
    names = []
    for i in range(n):
        o, = struct.unpack_from("<H", d, no + 2 * i)
        names.append(d[o:d.index(0, o)].decode("ascii", "replace"))
    offs = list(struct.unpack_from("<%dI" % n, d, fo))
    ends = {a: b for a, b in zip(sorted(set(offs)), sorted(set(offs))[1:] + [len(d)])}
    return [(nm, d[o:ends[o]]) for nm, o in zip(names, offs)], d
