"""Lecture des tables .tbl de Trails of Cold Steel III.
Format : u16 total, u32 nb sections, {nom\\0, u32 nombre}, puis {nom\\0, u16 taille, donnees}."""
import struct

def cstr(d, p):
    e = d.index(0, p)
    return d[p:e].decode("utf-8", "replace"), e + 1

def read(path):
    d = open(path, "rb").read()
    total, nsec = struct.unpack_from("<HI", d)
    p, secs = 6, {}
    for _ in range(nsec):
        n, p = cstr(d, p)
        secs[n], = struct.unpack_from("<I", d, p); p += 4
    out = []
    for _ in range(total):
        n, p = cstr(d, p)
        size, = struct.unpack_from("<H", d, p); p += 2
        out.append((n, d[p:p + size])); p += size
    return secs, out, len(d) - p
