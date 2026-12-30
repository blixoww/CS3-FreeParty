#!/usr/bin/env python3
"""Toval, Vita, Randy et Osborne tels que dans Cold Steel IV : lit VOTRE exemplaire du 4 et prepare, pour le 3, leurs modeles, leurs gestes de
combat, leurs crafts, leurs effets, leurs voix, les portraits de plusieurs ennemis et des tenues pour quatre d'entre eux.
  python3 -I cs4_pack.py                 installe le pack dans le jeu
  python3 -I cs4_pack.py retire          l'enleve
  python3 -I cs4_pack.py copie DOSSIER   recopie le pack installe : l'installateur du mod le pose ensuite sur n'importe
                                         quel PC a vous, sans Cold Steel IV
  python3 -I cs4_pack.py scripts DOSSIER ecrit seulement les scripts d'animation (pour les tests)
Aucun fichier du 3 n'est modifie : tout porte un nom nouveau, et la liste est dans bin/x64/CS3FreeParty-cs4/liste.txt.
Rien de ce que cet outil ecrit ne doit etre distribue : ce sont des donnees du jeu, chacun les tire du sien."""
import os, re, shutil, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cs4_camera, cs4_formats, cs4_script, pka, phyre, sen, tbl
from anim import Asm

GAME3, GAME4 = sen.GAME, cs4_script.GAME4
PACK = "bin/x64/CS3FreeParty-cs4"
MARK = b"CS3FreeParty-portrait-c4\0"   # meme longueur que celles de src/portraits.cpp : le mod les garde, le desinstalleur les retire
# Le modele et les gestes du 4 vivent sous un autre nom : le Toval et la Vita de l'histoire gardent les leurs.
# Derniere lettre entre A et O : pour les numeros que le moteur donne aux paquets, P a Y valent 0 a 9 (04R etait 042, voir tests/check_cs4.py).
NEW = {"chr045": "chr04c", "chr046": "chr04b", "equ101": "equ10c", "chr078": "chr07g", "chr042": "chr04l", "equ088": "equ08l", "equ155": "equ15g"}
# Voix : (premier numero, combien, nom, numero du premier nom). Les memes suites sont dans src/tables.cpp (kRanges).
PEOPLE = {"chr045": [(17400, 100, "v18_s%04d", 0)], "chr046": [(17100, 100, "v35_s%04d", 0)],
          "chr042": [(15900, 90, "v28_s%04d", 0), (16050, 3, "v28_s%04d", 150)],
          "chr078": [(19800, 38, "v32_s%04d", 0), (19838, 1, "v32_s0014b", 0), (19839, 1, "v32_s0010b", 0), (19850, 3, "v32_s%04d", 50), (19401, 1, "v46_s0001", 0)]}
def voice_name(pattern, n): return pattern % n if "%" in pattern else pattern
def voice_file(f): return f.replace("_s0", "_s5") if f[:3] in ("v28", "v32", "v46") else f   # le 3 a deja d'autres voix sous ces noms
# Portraits : numero de modele -> id que le mod donne au personnage.
FACES = {"028": 28, "026_C10": 29, "035": 33, "033": 35, "037": 36, "039": 37, "032": 39, "045": 43, "046": 42, "042": 41, "078": 40}
# Petite icone du combat, la seule image propre a chaque modele : ces tenues n'en ont dans aucun des deux jeux, elles prennent celle du personnage.
ICONS = ("026_C00", "030_C00", "020_C00", "032_C00", "042_C00")
# Tenues que seul le 4 a : un modele de plus pour un personnage qui garde ses gestes du 3 (memes os, sauf des pans de tissu).
OUTFITS = ("C_CHR022_C01", "C_CHR028_C10", "C_CHR031_C00", "C_CHR035_C00", "C_CHR078_C01")
# Shaders que le 3 n'a pas -> le plus proche qu'il a (meme squelette, meme transparence ; perd surtout du brouillard).
SHADERS = {
    "833BE98296B8A939D78080F67754F479": "F03B6BD528CC0D30BF1D3F7E2FC01A87",
    "870385F692E574A99725FE593F975AE6": "375158F10EB97D1D43BE1DB9ABD612F5",
    "01076D896A7C0D8193930ED36C535AB5": "87CD1D5D110FB735254DD5C70A4C2FDD",
    "0D66874ECCD6DBDE2BEDBFF3A6CC317C": "773EED187B9E0CC932816DAF89C30176",
    "278B7529E9F52E0E863C898EDA82E1CA": "CD769F1A8FB34394053D455EFE1092F0",
    "974D3CA0067465A33B7F2C37CEA4A263": "0FBD95C44777C8036AAD1A609AB5FFB8",
    "A9381CBDE2AAE774DB522F005C1BCCAF": "4EB495FEF524E4BCC3EC9999D10A67C3",
    "C0B13B222DB7E290B3B3182473D2076E": "8FD82FA349C94A43D6ECBA8BF2B5DEE4",
    "49FFD0706A1DA94C85DF710ED1BE6DBB": "D7E9974CAA7381A4152B90E6AE827FFA",
    "7E0A97C892B89A813F1CE153639CAE6A": "C35E2EEED87E1B8245840E918789274D",
    "0E0A2AA1E9ED299FA4EA09DF00AEB55B": "B86FEACEF64A3AD75D412B1F8BF1885F",
    "DB0898DBB545B133C7D9D112DA23E458": "55B5111EB204E9C8D93E73EE96B3BBCB",
    "4E346A14A6466721687E1F6FE2E797CA": "1ECAE489E76DB35E313DC35C34E1CC7B",
    "8A95435F7900E30FA8D5D4EE125A6FFF": "1ECAE489E76DB35E313DC35C34E1CC7B",
    "A38185D9732BF04B40DCD97C7054D269": "45EA93252E2D52242D3F1A81B6530111",
    "ED1776AB8372EBE95993EE1C3E2AA97B": "45EA93252E2D52242D3F1A81B6530111",
    "42D35F81AE155DB621F049AD1BB7C661": "C565977177F8C2187CB40AD1E12DF683",
    "57EBA36BDA62C4428D96D987D4F43E9E": "B97D6DB01B037FF22A5B58B7F38F0943",
    "6C9E9E885E69BEAB9D54C45A3E47D58D": "8F79CE24849456D4C7B883FB911CFC77",
    "80FFDC0AA8A757CAB8A99A33B534D9CB": "C565977177F8C2187CB40AD1E12DF683",
    "92B2C173E6B54D1E902F887770362FBE": "2AE2C13B91E095EF84AA7757FBD313D2",
    "95F41747ED1E32F77EFAB1FD0C26D410": "2AE2C13B91E095EF84AA7757FBD313D2",
    "CD3CAE385C5A01317203A3CECCFF68B6": "38F044118DE22879D924209B3D50E28E",
    "DF9ED79C7589D1A5E09D6D77D0DD7F52": "38F044118DE22879D924209B3D50E28E",
    "EEEA3ED9924988B5B3363EB1207FB8DB": "8FD82FA349C94A43D6ECBA8BF2B5DEE4",
    "52256DF86CDDDBD411834EBF74D1305A": "1B15DCAB203F328E299949520952D852",
    "8FB5924C25E16EDFF9200846202D6958": "343A83ADFDEB984657AA5B678556737F",
    "6BD3DE6EB18C59555D7375CA8AEB9710": "45EA93252E2D52242D3F1A81B6530111",
    "F513692020D0A14333054CF39B1DEEDD": "A17CB459BF32E2B891E3E428A45A858B",
    "0AA7D7B61C956146229E50A55229D2F1": "45EA93252E2D52242D3F1A81B6530111",
    "9F2952FACDA22723403D314A415907EB": "45EA93252E2D52242D3F1A81B6530111",
    "A69CBC2BC69A98109D1890FE5FF25BAD": "1ECAE489E76DB35E313DC35C34E1CC7B",
    "F4023AB033863CBFE9DF30FC79526C66": "1ECAE489E76DB35E313DC35C34E1CC7B",
    "0DE1A9BD0D2DF24BAB571225CDF2F428": "6CFB4706DE936ED9218523923EC79BCC",
    "FB6467ECB32F858D61321DB9783F65CE": "788CF40E13CA59185EC06439E100480E",
    "9AEBF619E38F1A3228B07D0E4F11B614": "301B056F0350D11E0BA6ECD3D53AFB04",
    "469040F502F14DDF0AE1F912727EF16F": "1AD40FC3D8905F945349421B84740855",
    "6E87BF3B3B9D9B57504D1DCA731BE63D": "714B6FD2E2705285B41CF0ABFB264BDF",
}

# --- scripts --------------------------------------------------------------------------------
# Le 3 garde ses gestes d'exploration et ses poses de scene ; du 4 vient tout ce qui sert en combat.
SKIP = re.compile(r"PreInit|ReInit|Init|On[A-Z]|AniEv|AniNPC|AniBack|AniResetWorkRun|AniBtlLoad|StopAnime|StopSit|_|AnimeClipTable"
                  r"|Ani(At|De)tach(EQUS50|S50|T22|EQU430|Equ347|EQU327)"   # objets des scenes de l'histoire
                  r"|AniFieldAttack|AniAssaultAttack")   # attaque de terrain : le coup n'est pas donne pareil dans le 3 (enemy_anim.py)
FROM4 = re.compile(r"Ani(At|De)tach|ShowEquip|EraseEquip|SpringO|DefaultFace")   # communes, mais liees au modele ou a l'arme
# Fonctions communes que le 3 n'a pas : reglage de vitesse et attentes de camera ; sans elles le geste est le meme.
DROP = {"AniBtlBurstWait", "AniBtlBluff", "AniBtlWaitInit", "SET_MOVE_SPEED", "RESET_MOVE_SPEED"}
FREE_SLOTS = {157: 137, 158: 140}   # 157 et 158 : le coup de l'attaque de terrain (enemy_anim.py)
BATTLE_PACKS = ("_BT1", "_SC1")


def renamed(b):
    for a, z in NEW.items(): b = b.replace(a.encode(), z.encode()).replace(a.upper().encode(), z.upper().encode())
    return b


def edit(name, i):
    op, a = i[0], list(i[1:])
    if op == 2 and (a[0] == 19 and a[1].decode() in DROP or name == "AniBtlInit" and a[1] == b"AniAttachMainWeapon"): return None   # le mod l'attache une fois
    if op == 0x2C and a[1] == b"BTL_CRAFT02_04": return None   # clip que le 4 lui-meme n'a pas
    if op in (0x2F, 0x30, 0x31): a = [renamed(v) if isinstance(v, bytes) else v for v in a]
    if op == 0x32:
        s = a[2]
        if isinstance(s, tuple): a[2] = (s[0], FREE_SLOTS.get(s[1], s[1]), *s[2:]) if s[0] == 0xFF else s
        else: a[2] = FREE_SLOTS.get(s, s)
    return (op, *a)


def copy3(x, d, table, names):
    """Fonctions du 3, reprises telles quelles ; seules les adresses bougent."""
    for n in names:
        x.fn(n)
        for op, at, r in sen.decode(d, *table[n], raw=True)[0]:
            x.labels[(n, at)] = len(x.b); r = list(r)
            for k in {3: [0], 5: [1], 6: range(3, len(r), 2)}.get(op, ()): r[k] = (n, r[k])
            if op == 6: r[-1] = (n, r[-1]) if not isinstance(r[-1], tuple) else r[-1]
            x.ins(op, *r)
        x.labels.setdefault((n, table[n][1]), len(x.b))


def clip_records(d):
    a = sen.table(d)["AnimeClipTable"][0]; out = []
    while struct.unpack_from("<I", d, a)[0]:
        out.append((struct.unpack_from("<I", d, a)[0], d[a + 4:a + 36].split(b"\0")[0].decode(), d[a + 36:a + 68].split(b"\0")[0].decode())); a += 68
    return out


def raw_table(d, name):
    """Liste « _fonction » de ce qu'une fonction charge : 40 octets par ligne, finie par une ligne FFFF."""
    a, z = sen.table(d)[name]; p = a; out = b""
    while d[p:p + 4] != b"\0\0\xff\xff":
        if b"BTL_CRAFT02_04\0" not in d[p:p + 40]: out += d[p:p + 40]
        p += 40
    return renamed(out + (d[p:z] if z - p < 64 else d[p:p + 53]))


def write_script(name, x, data, clips):
    """Le fichier : en-tete, noms, clips, puis le code et les listes."""
    names = ["AnimeClipTable", *x.names, *data]; at = 32 + len(name) + 1; at += -at % 4
    text = at + 6 * len(names); offs = []; blob = b""
    for n in names: offs.append(text + len(blob)); blob += n.encode() + b"\0"
    end = text + len(blob); table = end + -end % 4; assert end < 0x10000
    records = b"".join(struct.pack("<I", m) + p.encode().ljust(32, b"\0") + c.encode().ljust(32, b"\0") for m, p, c in clips) + bytes(68)
    code = table + len(records); x.link(); body = bytearray(x.b)
    for r in x.rel: struct.pack_into("<I", body, r, struct.unpack_from("<I", body, r)[0] + code)
    where = [table] + [code + a for a in x.names.values()]
    for b in data.values():
        body += bytes(-len(body) % 4); where.append(code + len(body)); body += b
    out = struct.pack("<8I", 32, 32, at, 4 * len(names), at + 4 * len(names), len(names), end, 0xABCDEF00) + name.encode() + b"\0"
    out = out.ljust(at, b"\0") + struct.pack("<%dI" % len(where), *where) + struct.pack("<%dH" % len(offs), *offs) + blob
    return out.ljust(table, b"\0") + records + bytes(body)


def played(ops): return {i[2].decode() for i in ops if i and i[0] == 0x2C and i[1] == 0xFFFE and i[2] and i[2][:1] != b"_"}


def camera_file(name):
    """De quoi lire les cameras animees d'un personnage du 4."""
    a = pka.Archive(GAME4 + "/data/asset/D3D11/assets.pka")
    def read(clip):
        for p in ("C_%s%s.pkg" % (name.upper(), k) for k in ("_SC1", "_BT1")):
            f = p in a.pk and a.clip(p, clip)
            if f: return a.read(p, f)
        raise SystemExit("camera introuvable : %s %s" % (name, clip))
    return read


def merged(name):
    """(script complet, {(paquet du 4, paquet nouveau): clips})."""
    d3 = sen.script(name); t3 = sen.table(d3); d4, f4 = cs4_script.read(name)
    take = {n for n in f4 if n not in t3 and not SKIP.match(n) or n in t3 and FROM4.match(n)}
    called = lambda n: {r[1].decode() for op, _, r in f4[n] if op in (2, 4) and r[0] in (11, 16)}
    while True:   # ce que ces fonctions appellent encore
        more = {c for n in take for c in called(n) if c in f4 and c not in take and c not in t3 and c not in ("AniBtlLoad",)}
        if not more: break
        take |= more
    x = Asm(); copy3(x, d3, t3, [n for n in t3 if n not in take and not n.startswith(sen.DATA)])
    cs4_script.convert(x, {n: f4[n] for n in f4 if n in take}, edit, cs4_camera.Film(camera_file(name)))
    data = {n: d3[slice(*t3[n])] for n in t3 if n.startswith("_") and n[1:] not in take}
    t4 = sen.table(d4); data.update({n: raw_table(d4, n) for n in t4 if n.startswith("_") and n[1:] in take})
    # Clips : ceux de combat du 4 d'abord ; du 3, tout ce qui n'est pas deja la.
    all4 = clip_records(d4) + [(r[2], r[3].decode(), r[4].decode()) for op, _, r in f4["PreInit"] if op == 0x2F and r[0] == 14]
    need = played([edit(n, t) for n in take for op, _, r in f4[n] for t in [cs4_script.translate(op, r)] if t]); clips = []; packs = {}
    old = clip_records(d3); have = {c for _, _, c in old}
    for m, p, c in all4:
        if "_C00_" in p or "CHRX" in p or c.endswith("_GS") or c in {q[2] for q in clips}: continue   # _GS : cameras, voir cs4_camera.py
        if p.endswith(BATTLE_PACKS) or c in need and (c not in have or c.startswith("BTL_")):
            new = renamed(p.encode()).decode(); clips.append((256 if c.startswith("BTL_") and m == 1 else m, new, c)); packs.setdefault((p, new), []).append(c)
    mine = {c for _, _, c in clips}; clips += [q for q in old if q[2] not in mine]
    absent = need - {c for _, _, c in clips} - {"BTL_FLOAT", "BTL_CRUCIFIXION"}   # ces deux-la sont pretes par un membre
    if absent: print("  clips introuvables :", name, sorted(absent))
    return write_script(name, x, data, sorted(clips, key=lambda q: q[2] not in mine)), packs


def summoned():
    """chr971, l'apparition de Grianos dans un craft de Vita : le 3 n'en a pas."""
    d, f = cs4_script.read("chr971"); f = {n: o for n, o in f.items() if not n.startswith("AniEv")}
    def alone(n, i): return None if i[0] in (2, 4) and i[1] in (11, 16) and isinstance(i[2], bytes) and i[2].decode() not in f else edit(n, i)   # SpringOn : absente du 4 aussi
    x = cs4_script.convert(Asm(), f, alone); t = sen.table(d); clips = [q for q in clip_records(d) if q[1].endswith(("_BT1", "_DF1"))]; packs = {}
    for m, p, c in clips: packs.setdefault((p, p), []).append(c)
    return write_script("chr971", x, {n: raw_table(d, n) for n in t if n.startswith("_") and n[1:] in f}, clips), packs


# --- paquets --------------------------------------------------------------------------------
def stored(d):
    """Bloc LZ4 sans compression : le jeu ne sait lire les paquets libres que sous cette forme."""
    n = len(d); return b"\xf0" + b"\xff" * ((n - 15) // 255) + bytes([(n - 15) % 255]) + d if n >= 15 else bytes([n << 4]) + d


def package(files, mark=b""):
    head = bytearray(struct.pack("<2I", 0, len(files))); body = b""; at = 8 + 0x50 * len(files)
    for name, (size, block) in files.items():
        head += name.encode().ljust(64, b"\0") + struct.pack("<4I", size, len(block), at + len(body), 4); body += block
    return bytes(head) + body + mark


class Source:
    """Les archives des deux jeux, et ou trouver chaque shader du 3."""
    def __init__(s):
        path = "/data/asset/D3D11/assets.pka"; s.a3, s.a4 = pka.Archive(GAME3 + path), pka.Archive(GAME4 + path); s.home = {}
        for p, files in s.a3.pk.items():
            for f in files:
                if ".fx#" in f: s.home.setdefault(f, p)

    def model(s, package4, clips=None, new=None):
        """Paquet du 4 refait pour le 3 ; `clips` : seulement ceux-la (symbole X_CLIP_nom)."""
        name = package4 + ".pkg"; xml = s.a4.read(name, "asset_D3D11.xml").decode(); out = {}; lines = []; new = new or package4; infs = set()
        def shader(n):
            f, h = n.split("#"); h = SHADERS.get(h, h) if n.split("/")[-1] + ".phyre" not in s.home else h
            f += "#" + h; file = f.split("/")[-1] + ".phyre"; d = s.a3.read(s.home[file], file); used[f] = (file, d); return f, d
        for symbol, inside in re.findall(r'<asset symbol="([^"]+)">(.*?)</asset>', xml, re.S):
            if clips is not None and symbol.split("_CLIP_")[-1] not in clips: continue
            used = {}; rows = []
            for path, kind in re.findall(r'<cluster path="([^"]+)" type="([^"]+)"', inside):
                f = path.split("/")[-1]
                if kind == "p_fx": continue   # remplace plus bas par ceux du 3
                d = s.a4.read(name, f)
                if kind == "p_collada": d = phyre.convert(d, shader); infs.add(path.replace("data/D3D11", "data").replace(".dae.phyre", ".inf"))
                path, f = renamed(path.encode()).decode(), renamed(f.encode()).decode(); d = renamed(d)
                out[f] = (len(d), stored(d)); rows.append((path, kind))
            for f, (file, d) in used.items(): out[file] = (len(d), stored(d)); rows.append(("data/D3D11/" + f + ".phyre", "binary"))
            symbol = symbol.replace(package4.rsplit("_", 1)[0] if clips is not None else package4, new.rsplit("_", 1)[0] if clips is not None else new, 1)
            lines += ['\t<asset symbol="%s">' % symbol, *('\t\t<cluster path="%s" type="%s" />' % r for r in rows), "\t</asset>"]
        if clips is not None:
            missing = set(clips) - {m for m in re.findall(r'symbol="[^"]*_CLIP_([^"]+)"', "\n".join(lines))}
            if missing: raise SystemExit("clips absents de %s : %s" % (package4, sorted(missing)))
        x = ('<?xml version="1.0" encoding="utf-8"?>\n<fassets>\n' + "\n".join(lines) + "\n</fassets>\n").encode()
        return package({"asset_D3D11.xml": (len(x), stored(x)), **out}), infs

    def picture(s, package4, symbol, mark=b""):
        """Paquet d'une image du 4 (du 3 si le 4 ne l'a pas), servi sous le nom que le 3 demande."""
        files = {}; a = s.a4 if package4 + ".pkg" in s.a4.pk else s.a3
        for f in a.pk[package4 + ".pkg"]:
            d = a.read(package4 + ".pkg", f)
            if f == "asset_D3D11.xml": d = d.replace(b'symbol="%s"' % package4.encode(), b'symbol="%s"' % symbol.encode()); assert symbol.encode() in d
            files[f] = (len(d), stored(d))
        return package(files, mark)


def inf(d):
    """Fiche d'un modele : sans ce que le 3 ne connait pas (vent, animation jouee d'office)."""
    return re.sub(rb'\s+springJointWind="[^"]*"|<PlayAnime[^>]*/>', b"", d)


# --- le pack --------------------------------------------------------------------------------
def build(say=print):
    """{chemin dans le jeu : contenu} de tout le pack."""
    for g in (GAME3, GAME4):
        if not os.path.exists(g + "/data/asset/D3D11/assets.pka"): raise SystemExit("jeu introuvable : " + g)
    known = set(listed())   # un pack deja installe ne compte pas pour des fichiers du jeu
    s = Source(); out = {}; models = {}; effects = set(); images = set(); asset = "data/asset/D3D11/%s.pkg"
    # Scripts, et les clips qu'ils demandent.
    for name in PEOPLE:
        d, packs = merged(name); out["%s/%s.dat" % (PACK, name)] = d; models.update(packs)
        effects |= {f.decode() for n, (a, z) in sen.table(d).items() if not n.startswith(sen.DATA) for op, _, r in sen.decode(d, a, z, raw=True)[0] if op == 0x32 and r[0] == 0xA for f in [r[3]]}
        models.update({(r[3].decode(),) * 2: None for n, (a, z) in sen.table(d).items() if not n.startswith(sen.DATA) for op, _, r in sen.decode(d, a, z, raw=True)[0]   # objets poses sur le terrain
                       if op == 0x33 and r[0] == 0x1E and r[3].decode() + ".pkg" not in s.a3.pk})
        models["C_" + name.upper(), renamed(("C_" + name.upper()).encode()).decode()] = None
    d, packs = summoned(); models.update(packs); models["C_CHR971", "C_CHR971"] = None
    for lang in os.listdir(GAME3 + "/data/scripts/ani"): out["data/scripts/ani/%s/chr971.dat" % lang] = d
    models.update({(m, m): None for m in OUTFITS})
    for m in ("C_EQU101", "C_EQU175", "C_EQU088", "C_EQU088_S", "C_EQU155", "C_EQU347"): models[m, renamed(m.encode()).decode()] = None
    say("scripts : %d effets demandes" % len(effects))
    # Effets que le 3 n'a pas, avec leurs images et leurs objets.
    for f in sorted(effects):
        if "data/effects/" + f not in known and os.path.exists("%s/data/effects/%s" % (GAME3, f)): continue
        t, _, _, d, _ = cs4_formats.effect(open("%s/data/effects/%s" % (GAME4, f), "rb").read()); out["data/effects/" + f] = d
        objects = {x.decode() for x in re.findall(rb"E_EF(?!FECT)\w+", d)}   # l'en-tete ne les annonce pas
        images |= {x for x in t if x + ".pkg" not in s.a3.pk and x != "STEALTH"}   # STEALTH : l'image de l'ecran, un nom que le moteur connait
        models.update({(x, x): None for x in objects if x + ".pkg" not in s.a3.pk})
    for i in sorted(images): out[asset % i] = s.picture(i, i)
    for (old, new), clips in sorted(models.items()):
        assert new + ".pkg" not in s.a3.pk, new
        out[asset % new], infs = s.model(old, clips, new)
        for f in infs if clips is None else ():
            if os.path.exists(GAME4 + "/" + f): out[renamed(f.encode()).decode()] = inf(open(GAME4 + "/" + f, "rb").read())
        say("  %-14s %s" % (new, "%d clips" % len(clips) if clips else "modele"))
    # Voix : anglais et japonais ne sont pas ranges pareil dans les deux jeux.
    voices = tbl.read(GAME4 + "/data/text/dat_en/t_voice.tbl")[1]; n = 0
    for first, count, pattern, start in (r for who in PEOPLE.values() for r in who):
        for _, b in voices:
            i, = struct.unpack_from("<H", b)
            if not first <= i < first + count: continue
            f = b[3:b.index(0, 3)].decode(); assert f == voice_name(pattern, start + i - first), f
            for old, new in (("voice", "voice_us"), ("voice_jp", "voice")):
                p = "%s/data/%s/opus/%s.opus" % (GAME4, old, f)
                if os.path.exists(p): out["data/%s/opus/%s.opus" % (new, voice_file(f))] = open(p, "rb").read(); n += 1
    say("voix : %d fichiers" % n)
    # Portraits : menu, visages, combat, liens et S-craft, dans le dessin du 4.
    # Ceux du combat portent le numero du modele : les nouveaux modeles ont donc aussi les leurs.
    for model, i in FACES.items():
        numbers = [model[:3], *(z[3:].upper() for a, z in NEW.items() if a == "chr" + model)]
        for old, new in (("I_ST_C" + model, "I_CHR_%03d" % i), ("I_FC_C" + model, "I_CHR_F_%03d" % i), *(("I_BTL%s%s" % (k, model), "I_BTL%s%s" % (k, n)) for k in ("FC", "LFC", "CHC", "CBC", "CEC", "SC") for n in numbers)):
            if old + ".pkg" in s.a4.pk and new + ".pkg" not in s.a3.pk: out[asset % new] = s.picture(old, new, MARK)
    for m in OUTFITS: out[asset % ("I_BTLSC" + m[5:])] = s.picture("I_BTLSC" + m[5:], "I_BTLSC" + m[5:], MARK)
    for m in ICONS: out[asset % ("I_BTLSC" + m)] = s.picture("I_BTLSC" + m[:3], "I_BTLSC" + m, MARK)
    return out


def listed():
    try: return open("%s/%s/liste.txt" % (GAME3, PACK), encoding="utf-8").read().split("\n")[:-1]
    except FileNotFoundError: return []


def ours(path):
    """Un portrait que le mod a fabrique lui-meme : il porte sa marque."""
    with open(path, "rb") as f: f.seek(-min(64, os.path.getsize(path)), 2); return b"CS3FreeParty-portrait-" in f.read()


def remove():
    for f in listed():
        p = GAME3 + "/" + f
        if os.path.isfile(p): os.remove(p)
        while (p := os.path.dirname(p)) != GAME3 and os.path.isdir(p) and not os.listdir(p): os.rmdir(p)
    shutil.rmtree(GAME3 + "/" + PACK, ignore_errors=True)


def copy(folder):
    files = listed()
    if not files: raise SystemExit("aucun pack installe")
    shutil.rmtree(folder + ".neuf", ignore_errors=True)
    for f in [PACK + "/liste.txt", *files]:
        p = folder + ".neuf/" + f; os.makedirs(os.path.dirname(p), exist_ok=True); shutil.copy2(GAME3 + "/" + f, p)
    shutil.rmtree(folder, ignore_errors=True); os.rename(folder + ".neuf", folder)


def install():
    out = build(); known = set(listed())
    foreign = [f for f in out if os.path.exists(GAME3 + "/" + f) and f not in known and not ours(GAME3 + "/" + f)]
    if foreign: raise SystemExit("ces fichiers existent deja et ne viennent pas du mod, rien n'est ecrit :\n  " + "\n  ".join(foreign))
    remove(); os.makedirs(GAME3 + "/" + PACK)
    with open("%s/%s/liste.txt" % (GAME3, PACK), "w", encoding="utf-8", newline="\n") as f: f.write("".join(k + "\n" for k in sorted(out)))
    for f, d in out.items():
        p = GAME3 + "/" + f; os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "wb") as g: g.write(d)
    print("pack installe : %d fichiers, %d Mo" % (len(out), sum(map(len, out.values())) >> 20))
    copy(os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "cs4"))   # pour l'installateur (lignes en commentaire de build.sh et build.bat)


if __name__ == "__main__":
    what = sys.argv[1:]
    if what == ["retire"]: remove(); print("pack retire")
    elif what[:1] == ["copie"] and len(what) == 2: copy(os.path.abspath(what[1])); print("copie faite")
    elif what[:1] == ["scripts"]:
        for name in PEOPLE: open("%s/%s.dat" % (what[1], name), "wb").write(merged(name)[0])
    elif not what: install()
    else: raise SystemExit(__doc__)
