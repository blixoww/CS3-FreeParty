"""Scripts d'animation de Cold Steel IV relus, puis reecrits pour Cold Steel III.
Les deux jeux ont presque les memes instructions ; les ecarts ci-dessous viennent de la comparaison des
fonctions que leurs scripts ont en commun (memes gestes, instruction par instruction)."""
import contextlib, struct
import sen
from anim import Asm

GAME4 = sen.GAME.replace("Cold Steel III", "Cold Steel IV")
_SOUND = "vvvfvhhfffvsvvhhhhhhf"
_FORMATS = {   # (instruction, sous-code ou None) : operandes dans le 4
    (0x33, 0x00): "hhh", (0x33, 0x32): "", (0x33, 0x34): "b", (0x33, 0x37): "hhffffbb", (0x33, 0x38): "", (0x33, 0x3A): "hi",
    (0x33, 0x3E): "hhffffbb", (0x33, 0x3F): "h", (0x33, 0x41): "hhff", (0x33, 0x48): "hh", (0x33, 0x65): "h", (0x33, 0x66): "h",
    (0x3B, 0x00): _SOUND, (0x3B, 0x32): _SOUND, (0x46, 3): "hhhfb", (0x5E, 0): "hfhhhfhbfff", (0x5D, None): "hs" + "f" * 9 + "hh",
    # Camera animee des S-crafts du 4 (fichiers ..._GS) : charger, accrocher, jouer, arreter.
    **{(0xCE, s): f for s, f in {1: "bfb", 2: "bsfffib", 3: "bb", 4: "bhffffb", 5: "bhsb", 0xA: "bsb", 0xB: "bfb", 0x14: "bhsb", 0x28: "bsb"}.items()}}
_FORMATS3 = {(0x5E, 0): "hfhhhfhfff", (0x5D, None): "hs" + "f" * 9 + "hh", (0x33, 0x65): "h", (0x33, 0x66): "h"}   # ce que sen.py lisait par morceaux
_SUB33 = {0x37: 0x33, 0x38: 0x34, 0x3A: 0x35, 0x3E: 0x39, 0x3F: 0x3A, 0x41: 0x3C}
# Verifies identiques dans les deux jeux (ou absents du 3 et decrits au-dessus). Le reste est refuse.
_SAME33 = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0xB, 0xC, 0x13, 0x17, 0x18, 0x1E, 0x1F, 0x46, 0x47, 0x48, 0x4B, 0x52, 0x65, 0x66, 0x6B, 0x6C, 0x8A}


@contextlib.contextmanager
def formats(which):
    saved = dict(sen.OPS)
    for (op, sub), f in which.items():
        if sub is None: sen.OPS[op] = f
        else: sen.OPS[op] = {**sen.OPS.get(op, {}), sub: f}
    try: yield
    finally: sen.OPS.clear(); sen.OPS.update(saved)


def slot(n): return n + 96 if 32 <= n <= 63 else n - 2 if 1017 <= n <= 1019 else n
def number(v):
    """Valeur simple d'un operande que le 4 a rendu variable."""
    if v[0] not in (0xEE, 0xFF): raise ValueError("valeur calculee : %r" % (v,))
    return v[1] if v[0] == 0xEE else struct.pack("<f", v[1])


def translate(op, r):
    """Une instruction du 4 -> la meme dans le 3 ; None = sans equivalent, omise."""
    r = list(r)
    if op == 0xCE or op == 0x98 and r[0] == 0xBB8: return None   # camera animee (voir cs4_camera.py), flou de mouvement : le 3 ne les a pas
    if op == 0x46 and r[0] in (6, 7): return None   # deux reglages de plus dans le 4
    if op == 0xC0 and r[0] == 1: r[0] = 2
    if op == 0x33:
        s = r[0]
        if s in (0x34, 0x32): return None   # eclaire les cibles d'un S-craft ; 32, sans operande, precede l'appel de la fin du S-craft
        if s in _SUB33: r[0] = _SUB33[s]
        elif s not in _SAME33: raise ValueError("33/%02x" % s)
        if s == 0x48: r = r[:2]
        if s == 0x41 and r[2] == 0xFFF9: r[2] = 0xFFEA   # le 3 ne sait pas se tourner vers un groupe et ne bouge pas : centre de la scene
        if s == 0x52: r[2] = slot(r[2])
        if s == 0: r[3] &= 0xFF
    elif op == 0x32:
        if r[0] == 0x1B: return None   # reglage d'effet propre au 4
        elif r[0] in (0xA, 0xB, 0xD, 0xE, 0xF, 0x10, 0x12, 0x13, 0x14): r[2] = slot(r[2])
        elif r[0] == 0xC: r[2] = (0xFF, slot(r[2][1]), r[2][2]) if r[2][0] == 0xFF else r[2]
        elif r[0] == 0x17: r[2] = slot(r[2])
        else: raise ValueError("32/%02x" % r[0])
    elif op == 0x3B and r[0] in (0, 0x32):
        s, i, vol, a, fade, b, h1, h2, f1, f2, f3, c, text, i1, i2, *rest = r
        r = [s, i, number(vol), a, fade, number(b), h1, 0xFFFF if h2 == 0xFFFE and s == 0 else h2, f1, f2, f3, number(c), text, i1[1] & 0xFFFF, i2[1] & 0xFFFF, *rest]
    elif op == 0x46 and r[0] == 3: r = r[:5]
    elif op == 0x5E and r[0] == 0: r = r[:8] + r[9:]
    return (op, *r)


def read(name, lang="dat"):
    d = open(f"{GAME4}/data/scripts/ani/{lang}/{name}.dat", "rb").read(); out = {}
    with formats(_FORMATS):
        for n, (a, e) in sen.table(d).items():
            if n.startswith(sen.DATA): continue
            try: out[n] = sen.decode(d, a, e, raw=True)[0]
            except sen.Bad:
                if not n.startswith("AniEv"): raise   # quelques scenes ont une instruction de plus ; on ne les reprend pas
    return d, out


def convert(x, functions, edit=None, film=None):
    """Ajoute a l'Asm `x` les fonctions {nom: instructions du 4}. `edit(nom, instruction)` peut les retoucher ;
    `film` (cs4_camera.Film) refait les cameras animees."""
    with formats(_FORMATS3):
        for n, ops in functions.items():
            x.fn(n); todo = []
            for op, at, r in ops:
                x.labels[(n, at)] = len(x.b)
                if op == 0xCE and film:
                    for i in film(r): x.ins(*i)
                    continue
                if op == 0x32 and r[0] == 0xC and r[3] == 0xFE13:   # effet pose sur un point du plan
                    r = list(r); r[6:9] = [(0xEE, struct.pack("<f", v), 0) for v in film.spot(r[5][1].decode())]; r[3], r[4], r[5] = 0xFFFF, 0, (0xDD, b"")
                i = translate(op, r)
                if i and edit: i = edit(n, i)
                if not i: continue
                f, a = i[0], list(i[1:])
                if f == 3: a[0] = (n, a[0])
                elif f == 5: a[1] = (n, a[1])
                elif f == 6:
                    for k in (*range(3, len(a) - 1, 2), len(a) - 1): a[k] = (n, a[k])
                x.ins(f, *a)
            x.labels.setdefault((n, "fin"), len(x.b))
        if film: film.write(x)
    return x
