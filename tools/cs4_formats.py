"""Fichiers de Cold Steel IV remis au format de Cold Steel III : effets (.eff) et fichiers PhyreEngine."""
import struct


def u32(d, a): return struct.unpack_from("<I", d, a)[0]


def effect(d):
    """Parcourt un .eff (lecteurs du jeu : 0x1402940D0 dans le 3, 0x14026F0F0 dans le 4) ; rend
    (textures, modeles, taille lue (8 octets la suivent toujours), fichier au format 0x6C). Les deux versions ne different que par
    l'en-tete (nom de 16 ou 32 octets) et par une piste, le bit 0x1B, que le 3 ne lirait pas."""
    version = u32(d, 0); assert version in (0x6C, 0x6D), hex(version)
    n = u32(d, 8) if version == 0x6D else 16
    at = 12 if version == 0x6D else 8
    name = d[at:at + n].split(b"\0")[0]; p = at + n; body = p
    def text(a, size): return d[a:a + size].split(b"\0")[0].decode("latin1")
    k = u32(d, p); textures = [text(p + 4 + 20 * i, 20) for i in range(k)]; p += 4 + 20 * k
    k = u32(d, p); models = [text(p + 4 + 36 * i, 36) for i in range(k)]; p += 4 + 36 * k
    elements = u32(d, p); p += 4; cut = []   # morceaux que le 3 ne connait pas ; (position, longueur, drapeau)
    for _ in range(elements):
        flags_at = p + 0x34; flags = u32(d, flags_at)
        p += 0x30 + 0x10 + 0x20 + 8 + 0x30 + 0x24 + 0x10 + 0x20   # le compte de la premiere piste termine le bloc
        def track(size=0x30):
            nonlocal p
            c = u32(d, p); p += 4 + size * c
        for _ in range(6): track()
        for bit in (0x18, 0x1A, 0x1B):
            if flags >> bit & 1:
                a = p; track()
                if bit == 0x1B: cut.append((a, p - a, flags_at))
        if flags >> 0x19 & 1:
            c = u32(d, p); p += 4
            for _ in range(c): track()
        track()
        if flags & 2: p += 0x40
        if flags & 1: track(0x48)
        p += 0x10 * (flags >> 4 & 1) + 0x20 * (flags >> 2 & 1) + 0x60 * (flags >> 3 & 1)
        track(12)
        p += 0x18 * (flags >> 5 & 1) + 0x10 * (flags >> 6 & 1) + 0x20 * (flags >> 7 & 1) + 8 * (flags >> 8 & 1) + 0x34 * (flags >> 9 & 1)
        assert p <= len(d), "effet tronque"
    out = bytearray(d[:p])
    for a, size, flags_at in reversed(cut):
        struct.pack_into("<I", out, flags_at, u32(d, flags_at) & ~(1 << 0x1B)); del out[a:a + size]
    out = struct.pack("<I", 0x6C) + d[4:8] + name[:15].ljust(16, b"\0") + bytes(out[body:]) + d[p:]
    return textures, models, p, bytes(out), len(cut)
