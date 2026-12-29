"""Fonctions d'animation ajoutees aux scripts des ennemis jouables : ce que le jeu appelle pour un
membre de l'equipe et que ces scripts n'ont pas (course, saut, attaque de terrain, victoire,
niveau superieur, objet, liens...). Ecrites ici et assemblees par anim.py ; les clips qui
manquent a l'ennemi sont pris dans les paquets d'un membre de meme carrure."""
from anim import Asm, ME, TARGET, BTLCOM, OWN, SOUND
import sen

IN_BATTLE_STANCE = [0x1C, (0x35, 2, ME, 0), 0, 16, 0x0A, 1]   # etat de l'acteur & 16 : arme au poing
LIGHT = [0x1C, (0x33, 0x87), 1]   # chargement allege : seulement la pose de repos
def work_is(n, v): return [0x1F, n, 0, v, 0x02, 1]
def playing(clip): return [0x1C, (0x7A, 2, ME, clip), 1]
# Le coup de l'attaque de terrain. Assommer un monstre ou casser une caisse, c'est un element d'effet qui
# le fait ; ceux des ennemis n'en ont pas (ou eteint). Celui-ci ne contient que cela, avec un petit eclat.
# Demande sous deux graphies : le jeu en garde une copie par graphie, que le mod regle en memoire
# (src/hiteffect.cpp) : eclat invisible, taille fixe, et la seconde frappe comme une attaque chargee.
HIT, HIT_CHARGED = 157, 158
HIT_EFFECTS = [(HIT, "battle/Atk951_0.eff"), (HIT_CHARGED, "battle/ATK951_0.eff")]
# Campanella flotte dans ses clips de combat, jamais dans ceux d'exploration. Le registre 20 (libre : les
# scripts du jeu s'arretent a 11) vaut 1 quand le mod dit que c'est le joueur (src/hook.cpp, FlyEnemies) ;
# dans une scene de l'histoire il reste a 0 et la mise en scene garde ses poses au sol.
FLYING, FLY = {"chr032"}, 20
def squat(bit): return [0x1C, (0xB4,), 0, bit, 0x0A, 1]

# Clips qu'un membre possede et que les fonctions ci-dessous (ou celles du jeu) jouent.
FIELD = "WAIT WAIT1 WALK RUN STOP_RUN STOP_DASH BTL_STOP_RUN BTL_STOP_DASH SQUAT SQUATa FALL LAND IDLE DISARM LADDER_START LADDER_UP LADDER_END".split()
BATTLE = "BTL_ITEM BTL_FRONTSTEP BTL_BACKSTEP BTL_MOVE BTL_WALK BTL_ARIA BTL_ARTS BTL_ARTSa BTL_ARTSb".split()
RIDE = ("HORSE HORSE_WALK HORSE_RUN HORSE_DASH HORSE_STOP HORSE_TURN_R HORSE_TURN_L BIKE_WAIT BIKE_WAIT_L BIKE_RUN BIKE_TILT "
        "BIKE_TILT_R BIKE_TILT_L BIKE_BACK BIKE_BACK_START BIKE_BACK_END BIKE_HANDLE_WAIT BIKE_HANDLE BIKE_SIDE_WAIT BIKE_SIDE_RUN").split()

# Poses de victoire et de niveau : chaque modele a son propre enchainement, le dernier clip tourne en
# boucle. Joues dans un autre ordre, certains ne montrent qu'une pose figee. (clip, boucle, fondu,
# duree en ms ; None = jusqu'au bout du clip.) Releve dans AniBtlWin et AniBtlLevelUp des joueurs.
WIN = {"": [("BTL_WIN", 0, 0.2, None), ("BTL_WINa", 1, 0.0, 0)],
       "chr003": [("BTL_WINa", 0, 0.0, None), ("WAIT", 1, 0.2, 0)]}
LEVEL = {"": [("BTL_LEVELUP", 0, 0.0, None), ("BTL_LEVELUPa", 1, 0.2, 0)],
         "chr003": [("BTL_LEVELUP", 0, 0.0, None), ("WAIT", 1, 0.2, 0)],
         "chr016": [("BTL_LEVELUP", 1, 0.0, 100), ("BTL_LEVELUPa", 0, 0.2, None), ("BTL_LEVELUPb", 1, 0.2, 0)],
         "chr018": [("BTL_LEVELUP", 0, 0.0, 400), ("BTL_LEVELUPa", 0, 0.1, None), ("BTL_LEVELUP", 1, 0.0, 0)],
         "chr024": [("BTL_LEVELUP", 1, 0.0, 600), ("BTL_LEVELUPa", 0, 0.2, None), ("BTL_LEVELUPb", 1, 0.2, 0)]}


class Hit:
    """Attaque normale : clip, instants (ms) de l'effet et du coup, effet (operandes apres le personnage)."""
    def __init__(s, effect_at, hit_at, effect, clip="BTL_ATTACK", start=-1.0, speed=2.0, shot=False, field=None):
        s.effect_at, s.hit_at, s.effect, s.clip, s.start, s.speed, s.shot = effect_at, hit_at, effect, clip, start, speed, shot
        s.field = field   # effet sur le terrain, s'il differe


def build(e, have, voices):
    """e : fiche ; have : fonctions deja presentes ; voices : {fonction: [voix]}. Rend (Asm, remplacements)."""
    x, over = Asm(), set()
    def new(name, override=False):
        if name in have and not override: return False
        if name in have: over.add(name)
        x.fn(name); return True
    h, y = e.hit, e.height
    fly = e.script in FLYING
    attack = voices.get("AniBtlAttack", [])
    def hover(blend): x.ins(0x80, blend); x.clip("BTL_WAIT", 1); x.clip_end(); x.ret()
    def reset(*regs):
        for r in regs: x.work(r, 0)
    def strike(slot, effect=None):
        i, *a = effect or h.effect
        flags, bone, px, py, pz, rx, ry, rz, size = a
        x.ins(0x32, 0x0C, ME, i, ME, flags, bone, px, py, pz, rx, ry, rz, size, size, size, slot)
    def place():
        """Recale le personnage sur sa position (pas de decalage laisse par une animation precedente)."""
        x.ins(0x45, ME, 0.0, 0.0, 0.0, 0, 1); x.ins(0x45, ME, 0.0, 0.0, 0.0, 0, 0); x.ins(0x46, 0, ME, 0xFFFF, 0)
    def camera(side, tilt, dist, ty, ms=0):
        x.ins(0x36, 0x14, 3, ME, "", 0.0, ty, 0.0, 0); x.ins(0x36, 0x13, ME, "", 3, tilt, side, 0.0, 0, 1)
        x.ins(0x36, 5, 3, dist, ms); x.ins(0x36, 0x0B, 3, 40.0, 0)

    # --- creation du personnage : ses clips de combat, ses effets, son arme
    def load(weapon):
        x.ins(0x2F, 6, ME, 256)
        for i, f in e.effects + HIT_EFFECTS: x.ins(0x32, 0x0B, ME, i); x.ins(0x32, 0x0A, ME, i, f)
        for model, point, on in e.extra if weapon else ():
            x.ins(0x31, 0, model); x.ins(0x30, 0, ME, model, point, *[0.0] * 6, 1.0, 1.0, 1.0)
            x.ins(0x2A, 0, ME, "", point, on); x.ins(0x76, ME, point, "equip", 256, 0.0, -1.0, -1.0, -1.0)
        if weapon: x.call("AniAttachMainWeapon")
    new("Init", True); load(e.own_init)
    if e.own_init: x.ins(0x04, OWN, "AniWait")
    else: x.ins(0x04, OWN, "Init_org")
    x.ret()
    if e.battle_effects is not None:   # l'original attache l'arme a chaque combat
        new("AniBtlInit", True); x.call("AniBtlInit", where=BTLCOM)
        for i, f in e.battle_effects: x.ins(0x32, 0x0B, ME, i); x.ins(0x32, 0x0A, ME, i, f)
        x.ret()
    if new("AniBtlLoad"):
        x.unless(LIGHT, "charge"); x.ret(); x.label("charge"); x.ins(0x2F, 6, ME, 256); x.ret()
    # --- repos : arme rangee hors combat
    # Le registre 6 dit d'ou l'on vient (1 course, 2 sprint, pose par gait) : comme les membres, le
    # personnage freine avant de se tenir debout. Sans cela il passait d'un coup a la pose de repos.
    # Le clip de freinage est celui d'un membre et finit dans la pose de repos de CE membre (9 a 29 degres
    # d'ecart en moyenne) : joue jusqu'au bout, il etait suivi d'un a-coup. On glisse donc vers sa propre
    # pose pendant que le freinage bouge encore.
    # L'original est appele (02), pas rejoint (04) : 04 remet le script a zero (0x14019A3F0), duree du
    # fondu (80) comprise, et la pose de repos arrivait d'un coup.
    new("AniWait", True)
    def brake(prefix, *more):
        for state, clip, blend in ((1, "STOP_RUN", 0.15), (2, "STOP_DASH", 0.1)):
            x.unless(work_is(6, state), prefix + clip); reset(6); x.ins(0x80, blend)
            if state == 2: x.ins(0xAD, 2, 0.1)
            x.clip(prefix + clip); x.wait(250); reset(*more); x.ins(0x80, 0.5); x.call("AniWait_org"); x.ret()
            x.label(prefix + clip)
    if fly:
        x.call("SpringOn"); x.unless(IN_BATTLE_STANCE, "range"); x.call("ShowEquip"); x.jump("vol")
        x.label("range"); x.unless(work_is(FLY, 1), "repos"); x.call("EraseEquip")
        x.label("vol"); reset(6, 7); hover(0.4)
    else:
        x.call("SpringOn"); x.unless(IN_BATTLE_STANCE, "repos"); x.call("ShowEquip"); brake("BTL_")
        x.ins(0x80, 0.2); x.call("AniWait_org"); x.ret()
    x.label("repos"); x.call("EraseEquip"); brake("", 7); reset(6, 7); x.ins(0x80, 0.2); x.call("AniWait_org"); x.ret()

    if fly:   # lancee par le mod quand il met le registre : quitte le sol sans attendre un deplacement
        new("AniFly"); x.unless(playing("WAIT"), "fin"); x.clip("BTL_WAIT", 1, 0, 0.6); x.label("fin"); x.ret()

    # --- deplacements
    # Course et sprint : sa propre foulee, jouee plus ou moins vite. Celle d'un autre personnage se
    # voyait au passage de l'une a l'autre ; et un clip deja en cours n'est pas repris au debut.
    def gait(name, state, speed, override):
        if not new(name, override): return
        x.call("SpringOff"); x.work(7, 1); x.ins(0x80, 0.2)
        x.unless(IN_BATTLE_STANCE, "libre")
        x.call("ShowEquip"); x.label("vol"); x.unless(playing("BTL_MOVE"), "arme"); x.jump("suite")
        x.label("arme"); x.clip("BTL_MOVE", 1); x.jump("suite")
        x.label("libre")
        if fly: x.unless(work_is(FLY, 1), "sol"); x.jump("vol"); x.label("sol")
        x.unless(playing("RUN"), "main"); x.jump("suite")
        x.label("main"); x.clip("RUN", 1)
        x.label("suite"); x.speed(speed); x.work(6, state); x.clip_end(); x.ret()
    gait("AniRun", 1, 1.2, True); gait("AniDash", 2, 1.55, False)
    new("AniWalk", True)
    if fly:
        x.unless(IN_BATTLE_STANCE, "range"); x.call("ShowEquip"); x.jump("vol")
        x.label("range"); x.unless(work_is(FLY, 1), "sol")
        x.label("vol"); x.call("SpringOff"); reset(6); x.unless(playing("BTL_MOVE"), "lance"); x.jump("suite")
        x.label("lance"); x.ins(0x80, 0.3); x.clip("BTL_MOVE", 1)
        x.label("suite"); x.speed(0.8); x.clip_end(); x.ret(); x.label("sol")
    reset(6); x.ins(0x80, 0.2); x.call("AniWalk_org"); x.ret()
    if new("AniBack"):
        x.ins(0x80, 0.2); x.clip("WALK", 1, 0, -2.0, -1 / 30, -1 / 30, -1 / 30, mid=1)
        x.wait(166); reset(6, 7); x.clip_end(); x.ret()
    if new("AniSquat"):
        x.call("SpringOff"); x.unless(squat(1), "a"); x.ins(0x80, 0.0); x.clip("SQUATa", 1); x.jump("fin")
        x.label("a"); x.unless(squat(2), "b"); x.ins(0x80, 0.2)
        x.clip("SQUAT", 0, 1, -2.0, -1 / 30, -1 / 30, -1 / 30, mid=1); x.clip_end(); x.call("SpringOn")
        x.clip("WAIT", 1, 1, 0.2, -1 / 30, -1 / 30, 0.0); x.jump("fin")
        x.label("b"); x.ins(0x80, 0.2); x.clip("SQUAT"); x.clip_end(); x.clip("SQUATa", 1, 0, 0.2)
        x.label("fin"); x.ret()
    if new("AniFall"): x.ins(0x80, 0.2); x.clip("FALL", 1); x.clip_end(); x.ret()
    if new("AniLand"):
        x.ins(0x80, 0.05); x.clip("LAND"); x.clip_end(); reset(7, 6); x.ins(0x38, ME, 0, 0, "AniWait"); x.ret()
    if new("AniIdle"):
        if fly: x.unless(work_is(FLY, 1), "sol"); hover(0.4); x.label("sol")
        x.work(7, 0); x.ins(0xAE, "DefaultFace", OWN); x.ins(0x80, 0.2); x.clip("IDLE"); x.clip_end()
        x.call("DefaultFace"); x.clip("WAIT", 1, 1, 0.2, -1 / 30, -1 / 30, 0.0); x.ret()
    if new("AniDamage"):
        x.voice(*voices.get("AniBtlDamageVoice", [])[-2:]); x.ins(0x80, 0.2); x.clip("BTL_DAMAGE"); x.wait(1)
        x.clip_end(); x.call("AniReset"); x.ret()
    if new("AniResetWorkRun"): x.work(6, 0); x.ret()
    if new("AniNPCWaitMotionLoad"): x.ret()

    # --- attaque sur le terrain : l'effet de l'ennemi pour l'oeil, le coup lui-meme dans l'emplacement 2
    def blow(charged):
        # Une sphere devant soi, comme les membres ; un tireur en pose trois, de plus en plus loin.
        for i, far in enumerate((0.5, 3.5, 6.5) if h.shot else (0.5,)):
            if i: x.wait(66)
            x.ins(0x32, 0x0C, ME, HIT_CHARGED if charged else HIT, ME, 35, "", 0.0, 1.0, far, 0.0, 0.0, 0.0, 1.0, 1.0, 1.0, 2)
    def swing(speed, dash):
        reset(6, 7)
        if not dash: place()
        x.call("ShowEquip"); x.ins(0x35, 0, ME, 16); x.ins(0xAE, "BtlDefaultFace", OWN)
        if dash:   # se porte sur l'ennemi pris pour cible
            x.ins(0x4C, ME, 0.5, 0.7, 1.0, 0, 3); x.ins(0x4C, ME, 0.0, 0.0, 0.0, 300, 3); x.sound(4032)
        x.ins(0x3C, 3, ME, "6", "1", "", "#b", "0")
        x.ins(0x80, 0.1); x.clip(h.clip, 0, 1, -2.0, h.start); x.speed(speed)
        if not h.shot and not dash: x.ins(0x40, ME, 0xFE00, 0.0, 0.0, 0.7, 6.0, 0, 0)
        x.voice(*attack[:3])
        if h.effect_at: x.wait(h.effect_at / speed)
        if h.shot: x.ins(0x32, 0x17, ME, 3, 8.0)   # hauteur de la cible ; oublie des qu'un effet part
        strike(3, h.field); x.sound(4020); x.ins(0x36, 0x0A, 0.0, 0.1, 1.0, 30, 100, 30, 0, 0, 0)
        if h.hit_at > h.effect_at: x.wait((h.hit_at - h.effect_at) / speed)
        blow(dash); x.wait(200); x.ins(0x41, ME, 1)
        x.ins(0xAD, 1, 1); x.wait(300); x.ins(0xAD, 0, 1); x.call("BtlDefaultFace"); x.clip_end()
        x.clip("BTL_WAIT", 1, 1, 0.2, -1 / 30, -1 / 30, 0.0); x.ret()
    if new("AniFieldAttack"): swing(h.speed, False)
    if new("AniFieldAttack2"): swing(h.speed * 1.15, False)
    if new("AniAssaultAttack"): swing(h.speed * 1.2, True)
    away = ("BTL_WAIT", 1, 0, 0.3) if fly else ("DISARM",)   # range son arme : pose d'un autre, au sol
    if new("AniFieldAttackEnd"):
        x.work(6, 0); x.ins(0xAE, "AniFieldAttackEnd_endHook", OWN); x.clip(*away); x.wait(500); x.ins(0xAD, 0, 1)
        x.ins(0x35, 1, ME, 16); x.sound(30006, 0.4); x.wait(700); x.call("EraseEquip")
        if not fly: x.clip_end(); x.clip("WAIT", 1, 0, 0.2)
        x.ret()
    if new("AniFieldAttackEndShort"):
        x.ins(0xAE, "AniFieldAttackEnd_endHook", OWN); x.work(6, 0); x.ins(0x35, 1, ME, 16); x.clip(*away); x.speed(1.0 if fly else 1.5)
        x.sound(30006, 0.4); x.wait(500); x.call("EraseEquip"); x.call("DefaultFace"); x.ret()
    if new("AniFieldAttackEnd_endHook"): x.call("EraseEquip"); x.call("DefaultFace"); x.ins(0x35, 1, ME, 16); x.ret()
    if new("AniFieldChange"): reset(7, 6); x.voice(*attack[:3]); x.ret()

    # --- menus et tenues
    def menu(name, arms, anim):
        if not new(name): return
        reset(7, 6); x.work(3, 2); x.call("ShowEquip" if arms else "EraseEquip"); x.call("DefaultFace")
        x.ins(0x38, ME, 1, 0, ""); x.ins(0x38, ME, 0, 0, anim); x.ret()
    menu("OnCampIn", True, "AniWait"); menu("OnCostumeIn1", False, "AniWait"); menu("OnCostumeIn2", False, "AniIdle")
    menu("OnCostumeIn3", False, "OnCostumeIn3_2")
    def level_up():
        for clip, loop, blend, ms in e.level:
            x.clip(clip, loop, 0 if loop else 1, blend)
            if ms: x.wait(ms)
            else: x.clip_end()
    if new("OnCostumeIn3_2"): level_up(); x.ret()
    if new("OnChangeSkin"):   # le jeu vient de retirer clips et arme
        load(True); x.unless(IN_BATTLE_STANCE, "range"); x.ret(); x.label("range"); x.call("EraseEquip"); x.ret()

    # La marche en combat est commune (btlcom) : elle joue BTL_DASH pour un membre de l'equipe, clip que ces
    # ennemis n'ont pas ; ils glissaient sans bouger. Le mod envoie ici leurs appels a cette fonction.
    if new("AniBtlPace"):
        x.clip("BTL_MOVE" if "BTL_MOVE" in e.clips else "BTL_MOVE1", 1, 0, 0.2); x.ins(0x33, 0x34); x.call("AniBtlWait"); x.ret()

    # --- combat : victoire, niveau, objet, changement de membre
    if new("AniBtlWin"):
        x.ins(0x36, 0); camera(-26.0, 6.0, 3.9 * y, 0.98 * y); x.ins(0x36, 5, 2, 2.6 * y, 600); place()
        x.call("DefaultFace"); x.call("ShowEquip"); x.voice(voices["AniBtlStart"][0])
        x.clip(e.win[0][0], 0, 0, 0.2); x.wait(1200); camera(-8.0, 2.0, 1.9 * y, 1.33 * y)
        x.ins(0x3B, 0x39, ME); x.clip_end(); x.ins(0x43, 0x65, 250, 1.0, 0); x.ins(0x43, 0xFE, 0)
        camera(14.0, 0.0, 2.9 * y, 1.3 * y); x.clip(e.win[1][0], 1, 1, e.win[1][2]); x.wait(1000); x.ret()
    if new("AniBtlWinWait"):
        x.call("EraseEquip"); x.call("DefaultFace"); x.clip("WAIT", 1, 0, 0.2); x.ret()
    if new("AniBtlWin_eraseEquip"):
        x.call("ShowEquip"); x.ins(0x80, 0.2); x.clip("DISARM"); x.wait(533); x.sound(30006, 0.4); x.wait(800)
        x.call("EraseEquip"); x.ins(0x35, 1, ME, 16); x.clip_end(); x.clip("WAIT", 1, 0, 0.5); x.ret()
    if new("AniBtLevelUp_Call"): x.wait(500); x.call("AniBtlShowLevelUp", where=BTLCOM); x.ret()
    if new("AniBtlLevelUp"):
        x.call("AniBtlStartLevelUp", where=BTLCOM); x.ins(0x1E, ME, 2, OWN, "AniBtLevelUp_Call"); x.ins(0x33, 0x47)
        x.ins(0x36, 0); camera(8.0, 2.0, 2.0 * y, 1.3 * y); x.call("EraseEquip"); x.call("DefaultFace")
        level_up(); x.ret()
    if new("AniBtlItem"):
        x.ins(0x33, 2, 255, ME); x.ins(0x36, 0); x.ins(0x33, 0x47); x.ins(0x33, 0x48, ME); x.ins(0x33, 0x46, 0.25, 6.0, 15.0)
        x.call("AniBtlPace"); x.ins(0x33, 0x3C, ME, TARGET, 0.0, 0.5); x.wait(300)
        x.clip("BTL_ITEM", 0, 0, 0.2); x.wait(533); x.ins(0x2A, 0, ME, "", "L_arm_point", 0); x.wait(666)
        x.effect(1015, ME, 3, "NODE_L_ARM", 255); x.sound(35712); x.wait(333); x.call("BtlDefaultFace"); x.clip_end()
        x.ins(0x2A, 0, ME, "", "L_arm_point", 1); x.clip("BTL_WAIT", 1, 0, 0.2); x.wait(300)
        x.ins(0x33, 7, 0, ""); x.ins(0x33, 8, 0); x.ins(0x32, 0x12, ME, 1015); x.ret()
    for n in ("AniBtlStepIn", "AniBtlStepOut"):
        if new(n): x.call(n, 0, where=BTLCOM); x.ret()
    for n in ("AniBtlBraveOrder00", "AniBtlBraveOrderCancel"):
        if new(n): x.call(n, where=BTLCOM); x.ret()
    if new("AniBtlBraveOrderAnime"):
        x.clip("BTL_ARTS", 0, 0, 0.2); x.wait(600); x.clip("BTL_ARTSa", 1, 0, 0.25); x.wait(1333); x.ret()
    if new("AniBtlBraveOrderVoice"): x.voice(voices["AniBtlStart"][0]); x.ret()
    if new("AniBtlChain"): x.ret()
    for i in range(3):
        if new("AniBtlEscapeVoice%d" % i): x.ret()
    if new("AniBtlCrucifixion"): x.clip("BTL_CRUCIFIXION", 1); x.clip_end(); x.ret()
    if new("AniBtlFloat"):
        x.ins(0x45, ME, 0.0, 60.0, 0.0, 300, 0); x.ins(0xAE, "AniBtlFloat_End", OWN); x.clip("BTL_FLOAT", 1); x.clip_end(); x.ret()
    if new("AniBtlFloat_End"): place(); x.ret()
    if e.arts:   # l'original incante comme un monstre, avec un clip que son paquet n'a pas
        new("AniBtlAria", True); x.call("AniBtlAria", 0, 0, -1.0, 0.0, where=BTLCOM); x.ret()
        new("AniBtlArts", True); x.call("AniBtlArts", 0, 0, "NODE_L_ARM", where=BTLCOM); x.ret()

    # --- liens de combat : poursuite et ruee avec son attaque normale
    def step(clip, dist):
        x.clip(clip, 0, 0, 0.2); x.ins(0x33, 0x39, ME, 0xFFF4, 0.0, 0.0, dist, 0.0, 0, 1)
        x.call("SE_LINK_STEP", where=SOUND); x.ins(0x33, 0x3A, ME)
    pace = min(1.5, h.speed)
    def link_swing(ids):
        """Joue l'attaque jusqu'au coup, effet compris."""
        x.clip(h.clip, 0, 1, 0.2, h.start); x.speed(pace)
        if h.effect_at: x.wait(h.effect_at / pace)
        x.voice(*ids); strike(255); x.sound(4020); x.wait(max(66, (h.hit_at - h.effect_at) / pace))
    def impact(): x.effect(1017, TARGET, 12, "NODE_CENTER", 255); x.sound(35824); x.ins(0x36, 9, 0.02, 0.02, 0.5)
    if new("AniBtlLinkChase"):
        x.call("AniBtlLinkChaseBegin", where=BTLCOM); x.ins(0x33, 2, 255, ME); x.ins(0x33, 0x3C, ME, TARGET, 0.0, 0.5)
        step("BTL_FRONTSTEP", -4.0); x.wait(200); x.ins(0x33, 0x39, ME, 0xFFF4, 0.0, 0.0, -0.1, 2.0, 0, 1); x.ins(0x33, 0x3A, ME)
        link_swing(attack[:3]); x.ins(0x33, 0, TARGET, ME, 100); x.ins(0x33, 1, TARGET, 0.0, 0.0, 1); impact()
        x.call("AniBtlLinkAttackBlurStart", 0, where=BTLCOM); x.wait(60); x.call("AniBtlLinkAttackSlow", where=BTLCOM); x.wait(666)
        x.clip("BTL_BACKSTEP", 0, 1, 0.1, -1 / 30, -1 / 30, 0.1); x.ins(0x33, 0x39, ME, 0xFFF4, 0.0, 0.0, -4.0, 2.0, 0, 1)
        x.call("SE_LINK_STEP", where=SOUND); x.ins(0x4B, ME, 1.0, 1.0, 1.0, 0.0, 200, 3)
        x.call("AniBtlLinkAttackBlurEnd", where=BTLCOM); x.wait(200); x.ins(0x33, 0x3A, ME)
        x.call("AniBtlLinkChaseFinish", where=BTLCOM); x.ret()
    if new("AniBtlLinkRushStart"): x.clip("BTL_WAIT", 1, 0, 0.2); x.ret()
    if new("AniBtlLinkRush"):
        x.ins(0x33, 4, 0); x.ins(0x33, 2, 0, ME)
        for f, bit in ((1, 64), (1, 32), (0, 32)): x.ins(0x35, f, ME, bit)
        for turn, ms in ((1, 200), (2, 400), (3, 1200)):   # chacun son tour
            x.unless([0x1C, (0x33, 15, ME, 1), 0, turn, 0x02, 1], "t%d" % turn); x.wait(ms); x.label("t%d" % turn)
        x.clip("BTL_MOVE" if "BTL_MOVE" in e.clips else "BTL_MOVE1", 1, 0, 0.2); x.ins(0x33, 0x39, ME, 0xFFF4, 0.0, 0.0, -0.5, 4.0, 0, 1)
        x.call("SE_LINK_STEP", where=SOUND); x.ins(0x33, 0x3A, ME); x.ins(0x33, 0x48, TARGET)
        link_swing(voices.get("rush") or attack[:3]); x.ins(0x33, 0, TARGET, ME, 100); x.ins(0x33, 1, TARGET, 0.0, 0.0, 1); impact()
        x.wait(666); x.clip("BTL_BACKSTEP", 0, 1, 0.1, -1 / 30, -1 / 30, 0.1); x.ins(0x4B, ME, 1.0, 1.0, 1.0, 0.0, 200, 3)
        x.call("SE_LINK_STEP", where=SOUND); x.ins(0x33, 0x33, ME, 0xFFF4, 0.0, 0.0, -4.0, 0.2, 0, 17)
        x.clip("BTL_WAIT", 1, 0, 0.5); x.ret()
    if new("AniBtlLinkBurst"): x.call("AniBtlLinkRush"); x.ret()
    for n in ("AniBtlLinkLastAttack", "AniBtlLinkMomentChase", "AniBtlLinkCounter", "AniBtlLinkRageCounter"):
        if new(n): x.call("AniBtlLinkChase"); x.ret()
    if new("AniBtlLinkAttackVoice"): x.voice(*(voices.get("AniBtlCounter") or attack)[:1]); x.ret()

    # --- cheval et moto
    for act, bit in (("Load", 6), ("Release", 7)):
        if new("Ani_HS_" + act):
            x.ins(0x2F, bit, ME, 4)
            if act == "Release": x.call("SpringOn")
            x.ret()
    if new("AniHorse"): x.call("EraseEquip"); x.call("SpringOff"); x.clip("HORSE", 1); x.ret()
    for n, c in (("Walk", "WALK"), ("Run", "RUN"), ("Dash", "DASH")):
        if new("AniHorse" + n): x.clip("HORSE_" + c, 1); x.clip_end(); x.ret()
    if new("AniHorseStop"): x.clip("HORSE_STOP"); x.clip_end(); x.ret()
    for n, c in (("Right", "R"), ("Left", "L")):
        if new("AniHorseTurn" + n): x.clip("HORSE_TURN_" + c); x.clip_end(); x.clip("HORSE", 1, 0, 0.2); x.ret()
    for n in ("AniHorseVoice", "AniHorseDashVoice", "AniRideBikeVoice"):
        if new(n): x.ret()
    for n, c, loop in (("Wait", "WAIT", 1), ("WaitLeft", "WAIT_L", 1), ("Run", "RUN", 1), ("Tilt", "TILT", 0), ("TiltR", "TILT_R", 1),
                       ("TiltL", "TILT_L", 1), ("HandleWait", "HANDLE_WAIT", 0), ("Handle", "HANDLE", 0), ("SideWait", "SIDE_WAIT", 1),
                       ("SideRun", "SIDE_RUN", 1)):
        if new("AniBike" + n): x.call("EraseEquip"); x.call("SpringOff"); x.clip("BIKE_" + c, loop); x.clip_end(); x.ret()
    if new("AniBikeBack"): x.call("SpringOff"); x.clip("BIKE_BACK_START"); x.clip_end(); x.clip("BIKE_BACK", 1, 0, 0.2); x.clip_end(); x.ret()

    # --- memes actions, demandees par une scene ou un mini-jeu
    def act(name, *clips, speed=0, spring=True):
        """(clip, boucle, fondu)... : chacun jusqu'au bout, sauf le dernier s'il tourne en boucle."""
        if not new("AniEv" + name): return
        if not spring: x.call("SpringOff")
        for clip, loop, blend in clips:
            x.clip(clip, loop, 0, blend)
            if speed: x.speed(speed)
            if not loop: x.clip_end()
        x.clip_end(); x.ret()
    stand, ready, move = ("WAIT", 1, 0.2), ("BTL_WAIT", 1, 0.2), "BTL_MOVE" if "BTL_MOVE" in e.clips else "BTL_MOVE1"
    act("Wait", stand); act("Walk", ("WALK", 1, 0.2)); act("Run", ("RUN", 1, 0.2), speed=1.2); act("Dash", ("RUN", 1, 0.2), speed=1.55)
    act("BtlDash", (move, 1, 0.2), speed=1.5); act("Fall", ("FALL", 1, 0.2)); act("Land", ("LAND", 0, 0.05), stand)
    act("Idle", ("IDLE", 0, 0.2), stand); act("Item", ("BTL_ITEM", 0, 0.2), ready)
    act("FrontStep", ("BTL_FRONTSTEP", 0, 0.2), ready); act("BackStep", ("BTL_BACKSTEP", 0, 0.2), ready)
    act("HorseWait", ("HORSE", 1, 0.2), spring=False); act("HorseStop", ("HORSE_STOP", 0, 0.2), ("HORSE", 1, 0.2), spring=False)
    for n in ("Walk", "Run", "Dash"): act("Horse" + n, ("HORSE_" + n.upper(), 1, 0.2), spring=False)
    for n, c in (("Right", "R"), ("Left", "L")): act("HorseTurn" + n, ("HORSE_TURN_" + c, 0, 0.2), ("HORSE", 1, 0.2), spring=False)
    if new("AniEvSquat"): x.ins(0x04, OWN, "AniSquat"); x.ret()
    if new("AniEvFieldAttackEnd"): x.ins(0x04, OWN, "AniFieldAttackEnd"); x.ret()
    if new("AniEvWin"): x.clip(e.win[0][0], 0, 0, 0.2); x.clip_end(); x.clip(e.win[1][0], 1, 1, e.win[1][2]); x.ret()
    if new("AniEvLevelUp"): level_up(); x.ret()
    for n, bit in (("Ani_MG_", 32), ("Ani_SC_", 16)):
        if new(n + "Load"): x.ins(0x2F, 6, ME, bit); x.ret()
        if new(n + "Release"): x.ins(0x2F, 7, ME, bit); x.call("SpringOn"); x.ret()
    for n in ("AniStartRainMode", "AniEndRainMode"):
        if new(n): x.ins(0x04, OWN, "AniWait"); x.ret()
    if new("AniBtlLevelUpVoice"): x.voice(voices["AniBtlStart"][0]); x.ret()

    # --- reglages de deplacement : les memes valeurs pour tous les membres
    if new("FieldMonsterData"): x.b += bytes.fromhex("00000000640068010000803f0000004000000041000000410000803f01000000")
    if new("FieldFollowData"): x.b += bytes.fromhex("0000803f0000344300000040000000400000104101000000")
    # Clips a charger a la demande : le jeu lit la liste « _ » + nom de la fonction.
    for n, clips in (("AniBtlFloat", ["BTL_FLOAT"]), ("AniBtlCrucifixion", ["BTL_CRUCIFIXION"])):
        if n in x.names and "_" + n not in have:
            x.fn("_" + n)
            for c in clips: x.b += b"\x09\0\xfe\xff" + bytes(4) + c.encode().ljust(32, b"\0")
            x.b += b"\0\0\xff\xff" + bytes(36) + b"\x01" + bytes(15)
    x.link()
    return x, over
