"""Cameras des S-crafts de Cold Steel IV. Le 4 les range dans des clips « ..._GS » : la camera, le point vise, l'ouverture
et le point du sol ou se tient le personnage (gamePos0). Le 3 ne sait pas les lire ; il sait placer sa camera par rapport au
personnage (point vise, angles, distance, ouverture) et glisser d'un reglage a l'autre. Chaque plan devient donc une petite
fonction de reglages, jouee a cote du geste comme le jeu le fait lui-meme (chr035, AniBtlSCraft00_Camera)."""
import bisect, math, struct
import motion

ME, OWN, THREAD = 0xFFFE, 11, 1   # les gestes de Randy et d'Osborne se servent des fils 2 et 3


def tracks(d):
    """{(point, "t" deplacement | "q" rotation | "s" echelle): (instants, valeurs)} d'un clip ; un seul instant = fixe."""
    b = motion.blocks(d)
    def body(k): o, n, size, one = b[k]; return o, n, one, o + size
    o, n, one, a = body("PAnimationChannelTarget"); names = []
    while d[a] == 0: a += 1
    while len(names) < n:
        z = d.index(b"\0", a); names.append(d[a:z].decode()); a = z + 1
        while d[a] == 0: a += 1
    o, n, one, _ = body("PAnimationSlotListIndex")
    rows = [(names[struct.unpack_from("<I", d, o + one * i + 5)[0]], d[o + one * i + 1]) for i in range(n)]; seen = set(); keys = []
    for name, turn in rows:   # par point : la rotation ; puis le deplacement, enfin l'echelle
        k = (name, "q" if turn else "t" if (name, "t") not in seen else "s"); seen.add(k); keys.append(k)
    o, n, size, one = b["PAnimationClipBinding"]; head = struct.unpack_from("<3H", d, o); at = o + 16
    order = [struct.unpack_from("<H", d, at + 4 * i)[0] for i in range(head[1] + head[2])]
    assert sorted(order) == list(range(len(rows))), "liste des pistes inattendue"
    moving, still = [keys[i] for i in order[:head[1]]], [keys[i] for i in order[head[1]:]]
    o, n, one, a = body("PAnimationChannelTimes"); times = []
    for i in range(n):
        k, f = struct.unpack_from("<2I", d, o + one * i); times.append(struct.unpack_from("<%df" % k, d, a)); a += 4 * f
    longest = max(times, key=len); o, n, one, a = body("PAnimationChannel"); values = []
    for i in range(n):
        f, = struct.unpack_from("<I", d, o + one * i + 19); k, = struct.unpack_from("<I", d, o + one * i + 24); w = 4 if d[o + one * i + 14] else 3
        v = struct.unpack_from("<%df" % f, d, a); a += 4 * f; values.append((w, k, [v[w * j:w * j + w] for j in range(k)]))
    assert n == len(moving); out = {}
    rank = {k: i for i, k in enumerate(sorted(moving, key=lambda k: (names.index(k[0]), "tqs".index(k[1]))))}   # ordre du fichier
    for k in moving:
        w, count, v = values[rank[k]]; assert (w == 4) == (k[1] == "q") and count == len(longest), "piste inattendue"; out[k] = (longest, v)
    o, n, one, _ = body("PAnimationConstantChannel"); assert n == len(still)
    for i, k in enumerate(still):
        assert (d[o + one * i + 14] != 0) == (k[1] == "q"); out[k] = (longest[:1], [struct.unpack_from("<4f" if k[1] == "q" else "<3f", d, o + one * i + 18)])
    frames = out["gameCamera_fov", "t"][1]; assert all(abs(f[0] - 30 * t) < 0.01 for t, f in zip(longest, frames)), "pistes melangees"
    return out


def value(track, t):
    times, v = track
    if len(times) == 1 or t <= times[0]: return v[0]
    if t >= times[-1]: return v[-1]
    i = bisect.bisect_right(times, t); a = (t - times[i - 1]) / (times[i] - times[i - 1]); return tuple(p + (q - p) * a for p, q in zip(v[i - 1], v[i]))


def look(T, t):
    """Reglages du 3, dans le repere de la scene (le meme dans les deux jeux) : point vise (3), hauteur et cote en degres,
    inclinaison, distance, ouverture, puis la place du personnage (3)."""
    c, a = value(T["gameCamera", "t"], t), value(T["gameCamera_aim", "t"], t); d = [p - q for p, q in zip(c, a)]; r = math.dist(c, a)
    q = value(T["gameCamera_aim", "q"], t) if ("gameCamera_aim", "q") in T else (0, 0, 0, 1)
    return [*a, math.degrees(math.asin(d[1] / r)), math.degrees(math.atan2(d[0], d[2])), math.degrees(2 * math.atan2(q[2], q[3])), r, value(T["gameCamera_fov", "s"], t)[2],
            *(value(T["gamePos0", "t"], t) if ("gamePos0", "t") in T else (0.0, 0.0, 0.0))]


def place(s):
    """Ou se trouve la camera pour ces reglages."""
    x, y, z, up, side, _, r, *_ = s; up, side = math.radians(up), math.radians(side)
    return x + r * math.sin(side) * math.cos(up), y + r * math.sin(up), z + r * math.cos(side) * math.cos(up)


def shot(T, near=0.03):
    """[(instant en s, reglages)] : le moins possible de reglages, chacun a moins de `near` (part de la distance) du vrai plan."""
    times = T["gameCamera_fov", "t"][0]; start, all_ = times[0], [look(T, t) for t in times]
    for a, b in zip(all_, all_[1:]):   # toujours par le plus court chemin
        for k in (4, 5): b[k] += 360 * round((a[k] - b[k]) / 360)
    def fits(i, j):
        for k in range(i + 1, j):
            f = (times[k] - times[i]) / (times[j] - times[i]); s = [p + (q - p) * f for p, q in zip(all_[i], all_[j])]; w = all_[k]
            if math.dist(place(s), place(w)) > near * w[6] or math.dist(s[:3], w[:3]) > near * w[6] or abs(s[5] - w[5]) > 1.5 or abs(s[7] - w[7]) > 1 or math.dist(s[8:], w[8:]) > near * w[6]: return False
        return True
    out = [0]
    while out[-1] < len(times) - 1:
        i = out[-1]; out.append(max(j for j in range(i + 1, len(times)) if j == i + 1 or fits(i, j)))
    return [(times[i] - start, all_[i]) for i in out]


def write(x, name, keys, near=False):
    """Ajoute a l'Asm la fonction qui joue ces reglages et deplace le personnage avec le sol du plan.
    `near` : plan filme la ou se trouve le personnage, qui ne bouge pas (hors de la scene des S-crafts)."""
    x.fn(name); now = 0; here = keys[0][1][8:]
    if not near: x.ins(0x37, ME, *here, 0.0)
    for i, (t, s) in enumerate(keys):
        ms = round(1000 * t) - now
        if i > 1: x.wait(last)   # le reglage precedent est atteint
        turn = [q % 360 for q in s[3:6]]
        for ops in ([0x14, 0, ME, "", *s[:3], ms] if near else [2, 0, *s[:3], ms], [0x13, ME, "", 0, *turn, ms, 1] if near else [4, 0, *turn, ms, 1], [5, 0, s[6], ms], [0x0B, 0, s[7], ms]): x.ins(0x36, *ops)
        far = math.dist(here, s[8:])
        if ms and far > 0.002 and not near: x.ins(0x33, 0x39, ME, 0xFFFF, *s[8:], 1000 * far / ms, 0, 0)
        last = ms; now += ms; here = s[8:]
    x.wait(last); x.ret()


class Film:
    """Traduit les instructions CE d'un personnage ; `clip(nom)` donne le contenu d'un fichier de camera."""
    def __init__(self, clip): self.clip, self.shots, self.now, self.near, self.at = clip, {}, None, set(), 0
    def name(self, clip): return "AniBtlCam_" + clip.replace("BTL_", "").replace("_GS", "")
    def tracks(self, clip):
        if clip not in self.shots: self.shots[clip] = tracks(self.clip(clip))
        return self.shots[clip]
    def __call__(self, r):
        """Instructions du 3 pour `CE r` : lancer un plan, attendre sa fin, tout arreter. Le reste ne sert qu'au 4."""
        if r[0] == 4: self.at = r[2]   # repere : la scene (0xFFFF) ou le personnage
        if r[0] == 2:
            self.now = r[2].decode(); self.tracks(self.now)
            if self.at == ME: self.near.add(self.now)
            return [(0x1F, ME, THREAD), (0x1E, ME, THREAD, OWN, self.name(self.now))]
        if r[0] == 3: return [(0x4D, ME, THREAD)]
        if r[0] in (1, 0xB): return [(0x1F, ME, THREAD)]
        return []
    def spot(self, point):
        """Place, dans la scene, d'un point qui n'existe que dans le plan en cours (pas, epee plantee)."""
        T = self.shots[self.now]; return value(T[point, "t"], T["gameCamera_fov", "t"][0][0])
    def write(self, x):
        for clip, T in self.shots.items(): write(x, self.name(clip), shot(T), clip in self.near)
