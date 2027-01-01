#!/usr/bin/env python3
"""Ecrit src/enemies_data.cpp : les fiches des ennemis jouables, leurs crafts et leurs fonctions
d'animation. Il lit les fichiers du jeu installe (noms de clips, voix), mais n'en recopie aucun code.
  python3 -I make_enemies.py          ecrit le fichier
  python3 -I make_enemies.py verifie  verifie seulement que le fichier est a jour"""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cs4_pack, pka, sen
from cs4_pack import OUTFITS
from anim import ME, TARGET
from enemy_anim import BATTLE, FIELD, LEVEL, RIDE, STORY, WIN, Hit, Spell, build

def up(n, turns=3, size=3): return (n, 999990 + size, turns, 0)
STR, DEF, ATS, ADF, SPD, MOV = range(65, 71)
STR_DOWN, DEF_DOWN, ATS_DOWN, ADF_DOWN, SPD_DOWN = range(30, 35)
MOV_DOWN, BALANCE, IMPEDE, VANISH, CP_REGEN = 35, 26, 25, 29, 115
SEAL, MUTE, SLEEP, BURN, FREEZE, PETRIFY, FAINT, CONFUSE, KO, NIGHTMARE, DELAY = 11, 12, 14, 15, 16, 17, 18, 19, 20, 21, 22
INSIGHT, ACCEL, CP, HP, BARRIER = 71, 73, 102, 103, 170

class C:
    """Craft : modele (meme forme), forme, portee, zone, effets, PC, desequilibre, casse, delai, textes."""
    def __init__(s, base, ani, en, fr, shape, rng, area, fx, cp, ten, tfr, brk=100, unb=10, delay=30, s_craft=False):
        s.__dict__.update({k: v for k, v in locals().items() if k != "s"})
class O:
    """Ordre de bravoure : modele (meme effet principal), valeur, tours, cout, textes, puis effets immediats.
    Valeur : degats +n%, casse +n%, critique +n% ; degats recus, delai et incantation : ce qu'il en reste."""
    def __init__(s, base, value, turns, cost, en, fr, ten, tfr, fx): s.__dict__.update({k: v for k, v in locals().items() if k != "s"})
ATTACK, BREAK_, GUARD, SPEED, CRITICAL, REFLECT, EVADE, CAST, EP = 3080, 2430, 2130, 2380, 2730, 2630, 3180, 2032, 104   # ordres du jeu
def P(p): return (1, p, 0, 0)   # degats physiques
def M(p): return (2, p, 0, 0)   # degats magiques

YES = "oui"   # desequilibre : chance ordinaire

class E:
    """gid : numero de l'ennemi dans le jeu ; donor : orbement, liens et cout des emplacements ;
    stats : statistiques ; field : portee de l'attaque de terrain ; anims : membres qui pretent leurs clips."""
    arts = False; own_init = False; story = False; spells = (); extra = (); outfits = (); battle_effects = None; model = None; fan = False
    def __init__(s, id, name, script, **k): s.id, s.name, s.script = id, name, script; s.__dict__.update(k); s.num = script[3:]

# Ce que le mod ajoute au niveau 60 aux statistiques copiees : PV, FOR, DEF, ATM, DFM. Mesure sur les sauvegardes
# d'une partie finie : sans cela, ils restent 20 a 40 % sous la defense des membres de l'histoire au dernier chapitre.
MIGHT = {28: (2400, 240, 210, 60, 210), 29: (1800, 240, 240, 60, 210), 30: (2700, 300, 270, 240, 270), 31: (1200, 210, 210, 60, 210),
         32: (1200, 240, 210, 60, 210), 33: (1800, 240, 210, 60, 210), 34: (5400, 420, 300, 420, 330), 35: (3000, 420, 330, 180, 360),
         36: (1800, 180, 270, 60, 150), 37: (2700, 240, 210, 180, 270), 38: (600, 210, 210, 0, 150), 39: (3000, 150, 300, 300, 300),
         40: (4800, 420, 330, 330, 330), 41: (3000, 330, 240, 90, 240),
         42: (2400, 180, 150, 120, 150), 43: (3000, 90, 210, 270, 240)}

# --- S-crafts des quatre ennemis a qui le jeu n'en donne aucun : leurs gestes, leurs voix et leurs effets, puis
# un effet d'art majeur du jeu (memes instants que dans btlmagic). Les noms d'effets sont ceux de data/effects/battle.
def FX(f, *a): return ("fx", f, *a)
INES_S = [("hands", 1, 0), ("face", "3", "0"), ("cam", -25.0, 6.0, 3.6, 1.05, 8.0, 3.0, 2.4, 2000),
    ("clip", "BTL_CRAFT03_00", 0, 0, 0.2), FX("cr037_02_1", "NODE_CENTER", (0.0, 0.0, 0.0), 1.0, 3, 4), ("sound", 36665, 0.7), ("wait", 1133),
    ("voice", 6808), ("clip", "BTL_CRAFT03_01", 0, 0, 0.1), ("wait", 500), ("sound", 36704, 0.9), ("end",),
    ("cam", 12.0, 2.0, 1.8, 1.4, 6.0, 0.0, 1.5, 2000), ("cutin", "cic037_0"),
    ("cam", 40.0, 4.0, 2.6, 0.9, 20.0, 9.0, 3.4, 1300), FX("cr037_00_0", "", (0.0, 0.0, 0.0), 1.0, 3, 2), FX("cr037_01_0", "NODE_R_ARM", (0.0, 0.0, 1.75), 1.0, 3, 3), ("sound", 36698),
    ("face", "6", "0"), ("clip", "BTL_CRAFT02_00", 0, 1, 0.5), ("speed", 0.3), ("wait", 1000), ("voice", 6806), ("sound", 36725, 0.8), ("speed", 1.0), ("wait", 150),
    ("cam", -140.0, 6.0, 5.5, 1.3, -138.0, 10.0, 7.0, 1000), ("wait", 170),
    FX("cr037_00_2", "", (0.0, 1.5, -1.0), 2.0, 3, 4), FX("cr037_01_1", "", (0.0, 0.0, 2.0), 1.0, 3, 5), ("sound", 4036), ("sound", 4340), ("sound", 4283, 0.8), ("shake", 0.25, 1.0), ("wait", 900)]
ENNEA_S = [("cam", 35.0, 7.0, 3.4, 1.1, 12.0, 3.0, 2.3, 2300), FX("cr039_00_5", "", (0.0, 0.0, 0.0), 1.0, 259, 5), ("sound", 4320),
    ("clip", "BTL_CRAFT00_01", 0, 0, 0.2), ("wait", 833), FX("cr039_00_2", "NODE_R_ARM", (0.0, 0.0, 0.0), 1.0, 259, 2), ("sound", 4339), ("wait", 166), ("arrow", 1), ("end",),
    ("clip", "BTL_CRAFT00_02", 0, 0, 0.0), ("wait", 166), ("sound", 30007), ("wait", 500), ("bow", "equ094c1"), ("end",),
    ("clip", "BTL_CRAFT00_03", 1, 0, 0.2), ("bow", "equ094c2"), ("voice", 6907), ("cam", -30.0, 2.0, 1.9, 1.35, -48.0, -2.0, 1.5, 2200),
    FX("cr039_00_0", "NODE_R_ARM", (0.0, 0.0, 0.95), 1.0, 259, 2), ("sound", 4331, 0.8), ("sound", 4199, 0.8), ("wait", 700),
    FX("cr039_01_0", "NODE_R_ARM", (0.0, 0.0, 0.95), 1.0, 259, 3), ("sound", 4199, 0.8), ("wait", 700),
    FX("cr039_02_0", "NODE_R_ARM", (0.0, 0.0, 0.95), 1.0, 259, 4), ("sound", 4199, 0.8), ("wait", 800),
    ("cutin", "cic039_0"),
    ("voice", 6904), ("face", "6", "0"), ("cam", 165.0, 5.0, 3.4, 1.3, 160.0, 2.0, 5.0, 900), ("stop", "cr039_00_0"), ("stop", "cr039_01_0"), ("stop", "cr039_02_0"),
    ("arrow", 0), ("bow", "equ094c3"), FX("cr039_00_1", "", (-0.19, 1.3, -0.14), 1.0, 259, 2), ("sound", 4344), ("sound", 4243), ("shake", 0.12, 0.6), ("wait", 1000)]
WALLACE_S = [("cam", 22.0, 5.0, 3.4, 1.05, -12.0, 3.0, 2.4, 2200), ("face", "3", "0"), ("clip", "BTL_POWERUP", 0, 0, 0.2), ("speed", 0.6), ("voice", 7713),
    FX("cr020_02_0"), ("sound", 36665, 0.8), ("sound", 36673, 0.8), ("wait", 1200), ("sound", 36736), ("shake", 0.1, 1.0), ("end",), ("speed", 1.0),
    ("cutin", "cic020_0"),
    ("face", "6", "0"), ("cam", 33.0, 12.0, 3.0, 0.9, 40.0, 10.0, 4.0, 900), ("clip", "BTL_CRAFT02_00", 0, 1, 0.1, 66.6667, 67.5), ("sound", 36723), ("wait", 333), ("speed", 1.2), ("end",),
    ("voice", 7708), ("clip", "BTL_CRAFT02_00a", 1, 0, 0.0), FX("cr020_01_0"), ("sound", 36647), ("sound", 36712), ("cam", 28.0, -3.0, 4.2, 1.26, -100.0, 6.0, 5.2, 1500), ("speed", 1.45), ("wait", 1500), ("speed", 1.0),
    ("cam", -20.0, 20.0, 2.6, 1.3, -30.0, 14.0, 3.0, 1100), ("clip", "BTL_CRAFT02_01", 0, 0, 0.2), ("wait", 266), FX("cr020_01_1", "", (0.0, 1.0, 0.0), 0.7), ("sound", 36776), ("end",),
    ("clip", "BTL_CRAFT02_02", 0, 0, 0.2), FX("cr020_01_2", "R_arm_point:NODE_EFFECT01", (0.0, 0.0, -0.5)), ("sound", 36715, 0.5), ("wait", 900), ("voice", 7710),
    ("cam", 150.0, 6.0, 4.6, 1.2, 156.0, 10.0, 6.2, 900), ("wait", 450), FX("cr020_01_3"), ("sound", 36706), ("sound", 36742, 0.9), ("shake", 0.25, 1.0), ("wait", 700)]
CAMPANELLA_S = [("stop", 130), ("cam", -35.0, 7.0, 4.4, 1.25, -14.0, 3.0, 2.8, 2600), ("face", "1", "0"), ("clip", "BTL_CRAFT00_00", 1, 0, 0.5), ("voice", 7218), ("wait", 1500),
    ("clip", "BTL_CRAFT01_00", 0, 0, 0.2), ("sound", 36634), ("wait", 300), ("end",), ("clip", "BTL_CRAFT01_00a", 1, 0, 0.2), FX("cr032_01_0", "", (0.0, 1.2, 0.0), 1.0, 12), ("sound", 4331, 0.8), ("wait", 900),
    ("cutin", "cic032_0"),
    ("cam", 26.0, 2.0, 2.2, 1.4, 12.0, 0.0, 1.6, 1500), ("face", "2", "0"), ("clip", "BTL_CRAFT02_00", 0, 0, 0.2), ("end",), ("voice", 7207), ("clip", "BTL_CRAFT02_01", 0, 0, 0.2), ("wait", 350),
    ("sound", 36780, 0.7), ("shake", 0.05, 0.5), ("end",), ("clip", "BTL_CRAFT02_01a", 1, 0, 0.2), ("wait", 400)]

def eff(i, flags=3, bone="", p=(0.0, 0.0, 0.0), r=(0.0, 0.0, 0.0), size=1.0): return (i, flags, bone, *p, *r, size)
def fx(n, name): return (n, "battle/%s.eff" % name)
CHARGE = fx(128, "moncharge")
def on(who, name, ms=0, flags=12, bone="", p=(0.0, 0.0, 0.0), place=255): return (ms, name, who, flags, bone, p, place)

ENEMIES = [
 E(28, "Siegfried", "chr028", gid=103, donor=24, stats=24, field=23, anims=("chr024", "chr010"), height=1.05, own_init=True,
   effects=[fx(130, "atk028_0")], extra=[("C_EQU310", "megane_point", 1)], arts=False,
   hit=Hit(566, 931, eff(130, 0x200000C, "L_arm_point:NODE_EFFECT02"), shot=True),
   weapon=(1390, 575, 0x0A, 5.0, 1, "Azure Twins", "Jumeaux d'azur", "Twin orbal guns carried by Siegfried of the Gnomes.", "Deux pistolets orbaux, armes de Siegfried des Gnomes."),
   female=0, kit=(418, 518, 3213, 3220), quartz=(3437, 3438, 3520, 3559, 3482, 3512, 3390),
   outfits=[("C_CHR028_C10", "Traveler's Coat", "Manteau de voyage", "A long coat, and no mask any more.", "Un long manteau, et plus de masque.")],
   order=O(CRITICAL, 50, 6, 3, "Azure Fate", "Destin d'azur", "Every shot finds its mark.", "Chaque balle trouve sa cible.", [up(STR, 2, 2), up(SPD, 2, 2), (CP, 20, 0, 0)]),
   crafts=[
   C(2500, "AniBtlCraft00", "Quick Burst", "Explosion rapide", 0x0C, 4, 7, [P(110), up(SPD_DOWN, 3, 1)], 30, "Riddles an area with a rapid burst of gunfire.", "Crible une zone d'une rafale de balles.", 150, 10),
   C(2652, "AniBtlCraft01", "Nemesis Bullet", "Balles némésis", 0x0B, 100, 1, [P(160), (CONFUSE, 25, 2, 0), (NIGHTMARE, 25, 2, 0)], 40, "A single shot that clouds the target's mind.", "Un tir unique qui trouble l'esprit de sa cible.", 200, 30),
   C(2103, "AniBtlCraft02", "Eye of Balor", "Œil de Balor", 0x0F, 100, 5, [M(130), (KO, 20, 0, 0)], 50, "The gaze of a demon god that snuffs out life.", "Le regard d'un dieu démon, qui souffle les vies.", 100, 10),
   C(2902, "AniBtlCraft03", "Enhanced", "Exaltation", 0x0B, 0, 1, [up(STR), up(SPD)], 30, "Unleashes his fighting spirit.", "Libère son esprit combatif."),
   C(2170, "AniBtlSCraft00", "Cross Rebellion", "Croix de la Rébellion", 0x1F, 100, 100, [P(275), (BALANCE, 100, 3, 0)], 100, "Rains bullets on every enemy, then ends it in a cross of light.", "Une pluie de balles sur tous les ennemis, achevée en croix.", 0, 0, 40, True)]),
 E(29, "Victor", "chr026", gid=102, donor=16, stats=16, field=3, anims=("chr016", "chr010"), height=1.08, own_init=True, arts=True,
   effects=[fx(130, "atk026"), fx(131, "atk026_1")], battle_effects=[fx(130, "atk026"), CHARGE],
   hit=Hit(750, 900, eff(130, 3, "", (0.188, 1.215, 0.947), (-10.9, -0.76, 152.0))),
   weapon=(1450, 605, 0x0A, 3.0, 1, "Ganlazarus", "Gàlazarus", "The treasured blade of the Arseid family.", "L'épée ancestrale de la famille Arseid."),
   female=0, kit=(413, 513, 3208, 3226), quartz=(3437, 3438, 3520, 3559, 3337, 3443, 3390),
   outfits=[("C_CHR026_C00", "Traveler's Outfit", "Tenue de voyage", "The Viscount's hat and traveling clothes.", "Le chapeau et les habits de voyage du vicomte.")],
   order=O(ATTACK, 40, 8, 4, "Radiant Vanguard", "Avant-garde radieuse", "The Radiant Blademaster leads the way.", "Le Maître-lame radiant ouvre la voie.", [up(STR, 2, 3), (INSIGHT, 0, 2, 0)]),
   crafts=[
   C(2151, "AniBtlCraft00", "Radiant Cleaver", "Épée prompte", 0x14, 100, 3, [P(140), up(SPD_DOWN, 3, 2)], 40, "Sends a wave of light along the ground.", "Envoie une vague de lumière au ras du sol.", 100, 20),
   C(2152, "AniBtlCraft01", "Radiant Spin", "Vrille radiante", 0x10, 0, 7, [P(160), (DELAY, 100, 10, 0), (FAINT, 50, 2, 0)], 50, "Spins the great sword around, dragging enemies in.", "Fait tournoyer son épée et happe les ennemis.", 200, 15),
   C(2153, "AniBtlCraft02", "True Radiant Wings", "Lame du Phénix rad.", 0x0B, 0, 1, [up(STR), up(SPD), (CP_REGEN, 20, 3, 0)], 40, "The secret art of the Arseid school.", "L'art secret de l'école Arseid."),
   C(2170, "AniBtlSCraft00", "Radiant Phoenix Slash", "Lame Phénix radiante", 0x1F, 100, 100, [P(300)], 100, "The Radiant Blademaster's ultimate slash.", "L'ultime taillade du Maître-lame radiant.", 0, 0, 40, True)]),
 E(30, "Rufus", "chr022", gid=101, donor=24, stats=24, field=6, anims=("chr006", "chr010"), height=1.05,
   effects=[fx(130, "atk022_0")], hit=Hit(999, 999, eff(130, 12, "", (0.0, 1.25, 0.9), (7.0, 0.0, -2.0), 0.9)),
   weapon=(1470, 585, 0x0C, 3.0, 3, "Isnard", "Ishnad", "The holy sword of the Albarea family.", "L'épée sacrée de la famille Albarea."),
   female=0, kit=(413, 513, 3221, 3217), quartz=(3437, 3599, 3520, 3391, 3481, 3596, 3587),
   outfits=[("C_CHR022_C01", "White Coat", "Manteau blanc", "What he wears once his plans are revealed.", "Sa tenue une fois ses plans dévoilés.")],
   order=O(GUARD, 30, 8, 3, "Checkmate", "Échec et mat", "Every enemy move is foreseen.", "Chaque coup de l'ennemi est prévu.", [up(STR, 2, 2), up(ATS, 2, 2), (EP, 20, 0, 0)]),
   crafts=[
   C(2500, "AniBtlCraft00", "Soul Slicer", "Trancheur d'âme", 0x0C, 2, 4, [P(130), (SEAL, 100, 3, 0), up(STR_DOWN)], 40, "A slash that breaks the will to fight.", "Une taillade qui brise l'envie de combattre.", 100, 10),
   C(2653, "AniBtlCraft01", "Arc Blade", "Lame d'Arkh", 0x0C, 1, 8, [M(130), (MUTE, 100, 3, 0), up(ATS_DOWN)], 40, "Cuts through the target with a blade full of mana.", "Tranche la cible d'une lame saturée de mana.", 100, 10),
   C(2653, "AniBtlCraft12", "Holy Sword Isnard", "Épée sacrée Ishnad", 0x0C, 4, 7, [P(170)], 50, "Calls on the power sealed in the holy sword.", "Libère le pouvoir scellé dans l'épée sacrée.", 200, 20),
   C(2153, "AniBtlCraft14", "Enhanced", "Exaltation", 0x0B, 0, 1, [up(STR), up(ATS), up(SPD)], 40, "Lets nothing cloud his judgment.", "Ne laisse rien troubler son jugement."),
   C(2170, "AniBtlSCraft10", "Agrios Caliber", "Agrios Calibur", 0x1F, 100, 100, [P(275)], 100, "A flawless finishing stroke from the Albarea heir.", "Le coup de grâce parfait de l'héritier Albarea.", 0, 0, 40, True)]),
 E(31, "Rutger", "chr030", gid=104, donor=16, stats=17, field=17, anims=("chr016", "chr010"), height=1.1, own_init=True, arts=True,
   effects=[fx(130, "atk030_0")], battle_effects=[CHARGE, fx(130, "atk030_0")],
   hit=Hit(1133, 1133, eff(130, 12)),
   weapon=(1400, 605, 0x0C, 3.0, 3, "Bardiche", "Bardiche", "The War God's enormous battle ax.", "La hache démesurée du Dieu de la guerre."),
   female=0, kit=(418, 518, 3222, 3205), quartz=(3437, 3338, 3345, 3563, 3390, 3561, 3520),
   outfits=[("C_CHR030_C00", "Casual Outfit", "Tenue décontractée", "The War God off duty.", "Le Dieu de la guerre en permission.")],
   order=O(BREAK_, 250, 8, 4, "March of the War God", "Marche du Dieu de la guerre", "Zephyr advances, and nothing stands.", "Zephyr avance, et rien ne tient debout.", [up(STR, 2, 3), up(DEF, 2, 3), (CP, 30, 0, 0)]),
   crafts=[
   C(2003, "AniBtlCraft00", "Ragna Driver", "Conducteur Laguna", 0x0E, 2, 3, [P(150), (SEAL, 50, 2, 0), (FAINT, 50, 2, 0)], 40, "Slams the ax down in a crash of thunder.", "Abat sa hache dans un fracas de tonnerre.", 200, 20),
   C(2151, "AniBtlCraft01", "Blast Storm", "Tempête explosive", 0x14, 100, 3, [M(130), up(DEF_DOWN, 3, 2), up(ADF_DOWN, 3, 2), up(SPD_DOWN, 3, 2)], 40, "A shock wave that sweeps away everything ahead.", "Une onde de choc qui balaie tout devant elle.", 100, 20),
   C(2500, "AniBtlCraft02", "Mjolnir", "Marteau de Thor", 0x0C, 4, 7, [P(170), (SEAL, 50, 2, 0), (DELAY, 100, 10, 0)], 60, "Crushes a wide area from above.", "Écrase une large zone depuis les airs.", 250, 10),
   C(2902, "AniBtlCraft03", "Titus Rage", "Rage de Titus", 0x0B, 0, 1, [up(STR), up(DEF), (CP_REGEN, 20, 3, 0)], 40, "The war cry of the greatest jaeger alive.", "Le cri de guerre du plus grand des jaegers."),
   C(2170, "AniBtlSCraft00", "Gilgamesh Breaker", "Briseur Gilgamesh", 0x1F, 100, 100, [P(300), (FAINT, 100, 2, 0)], 100, "The War God's unstoppable final charge.", "L'ultime assaut, imparable, du Dieu de la guerre.", 0, 0, 40, True)]),
 E(32, "Shirley", "chr031", gid=105, donor=15, stats=15, field=14, anims=("chr017", "chr011"), height=0.98, own_init=True, arts=True,
   effects=[fx(130, "atk031_0"), fx(131, "atk031_1")], battle_effects=[fx(130, "atk031_0"), fx(131, "atk031_1"), CHARGE],
   hit=Hit(667, 767, eff(130, 12), clip="BTL_ATTACKa", start=8.5, speed=1.5),   # ATTACKb n'est que la prise d'elan
   weapon=(1280, 590, 0x0C, 3.0, 3, "Testa Rossa", "Testa-Rossa", "A monstrous chainsaw rifle with a taste for blood.", "Un fusil-tronçonneuse monstrueux, assoiffé de sang."),
   female=1, kit=(415, 515, 3226, 3216), quartz=(3437, 3438, 3440, 3390, 3482, 3427, 3507),
   outfits=[("C_CHR031_C00", "Dress Uniform", "Tenue habillée", "For the days when she has to look respectable.", "Pour les jours où il faut être présentable.")],
   order=O(CRITICAL, 50, 4, 3, "Blood Feast", "Festin sanglant", "The hunt begins, and everyone is invited.", "La chasse commence, et tout le monde est invité.", [up(STR, 2, 3), (CP, 50, 0, 0)]),
   crafts=[
   C(2052, "AniBtlCraft00", "Murder Strafe", "Querelle mortelle", 0x0E, 5, 7, [P(130), (KO, 20, 0, 0)], 40, "Sprays an area with bullets, laughing.", "Arrose une zone de balles, en riant.", 100, 10),
   C(2753, "AniBtlCraft01", "Flame Charge", "Charge de flammes", 0x0E, 5, 7, [M(130), (BURN, 100, 3, 0)], 40, "Bathes an area in flames.", "Noie une zone sous les flammes.", 100, 10),
   C(2901, "AniBtlCraft02", "Bloody Cross", "Croix sanglante", 0x0A, 4, 2, [P(180)], 40, "Tears the target apart with the chainsaw.", "Déchire sa cible à la tronçonneuse.", 300, 40),
   C(3200, "AniBtlCraft03", "Deadly Storm", "Tempête mortelle", 0x12, 100, 3, [P(160), (KO, 20, 0, 0)], 50, "Charges through the enemy line, blade roaring.", "Traverse les lignes ennemies, lame hurlante.", 150, 20),
   C(2902, "AniBtlCraft04", "Ogre Cry", "Pleurs d'ogre", 0x0B, 0, 1, [up(STR), up(SPD), (CP_REGEN, 20, 3, 0)], 40, "The war cry of the Orlando family.", "Le cri de guerre de la famille Orlando."),
   C(2170, "AniBtlSCraft00", "Macha's Curse", "Malédiction de Macha", 0x1F, 100, 100, [P(275), (BURN, 100, 3, 0)], 100, "A bloodthirsty dance that spares nobody.", "Une danse sanguinaire qui n'épargne personne.", 0, 0, 40, True)]),
 E(33, "Duvalie", "chr035", gid=109, donor=3, stats=15, field=3, anims=("chr003", "chr011"), height=0.95, arts=True,
   effects=[fx(130, "atk035_0")], hit=Hit(666, 766, eff(130, 12, "", (0.1, 0.0, 0.25), (0.0, 0.0, 15.0), 0.6)),
   weapon=(1340, 585, 0x0A, 2.0, 1, "Swift Blade", "Lame véloce", "The sword and shield of Duvalie the Swift.", "L'épée et le bouclier de Duvalie la Véloce."),
   female=1, kit=(414, 514, 3202, 3218), quartz=(3481, 3520, 3482, 3421, 3546, 3443, 3422),
   outfits=[("C_CHR035_C00", "Casual Outfit", "Tenue de ville", "The Swift, without her armor.", "La Véloce, sans son armure.")],
   order=O(SPEED, 40, 4, 3, "Godspeed Formation", "Formation véloce", "Keep up, if you can!", "Suivez, si vous le pouvez !", [up(SPD, 2, 2), up(MOV, 2, 2), (INSIGHT, 0, 2, 0)]),
   crafts=[
   C(2500, "AniBtlCraft00", "Flame Brand", "Lame de feu", 0x0C, 3, 6, [P(130), (BURN, 50, 3, 0)], 30, "A swift slash wrapped in flames.", "Une taillade véloce, nimbée de flammes.", 100, 10),
   C(2500, "AniBtlCraft01", "Ice Brand", "Lame de glace", 0x0C, 3, 6, [P(130), (FREEZE, 50, 3, 0)], 30, "A swift slash wrapped in ice.", "Une taillade véloce, nimbée de glace.", 100, 10),
   C(2500, "AniBtlCraft02", "Lightning Brand", "Lame de foudre", 0x0C, 3, 6, [P(130), (SEAL, 50, 3, 0)], 30, "A swift slash wrapped in lightning.", "Une taillade véloce, nimbée de foudre.", 100, 10),
   C(2151, "AniBtlCraft03", "Shadow Brand", "Lame d'ombre", 0x14, 100, 3, [P(150), (DELAY, 100, 10, 0)], 50, "Rushes past the enemies faster than the eye.", "File entre les ennemis, plus vite que l'œil.", 150, 20),
   C(2901, "AniBtlCraft04", "Illusory Brand", "Lame d'illusion", 0x0A, 1, 1, [P(180), (CONFUSE, 50, 2, 0)], 40, "Strikes from every side with her doubles.", "Frappe de tous côtés avec ses doubles.", 250, 40),
   C(2902, "AniBtlTensionMax", "Enhanced", "Exaltation", 0x0B, 0, 1, [up(STR), up(SPD)], 30, "The pride of the first of the Stahlritter.", "La fierté de la première des Stahlritter."),
   C(2170, "AniBtlSCraft00", "Prism Caliber", "Calibur prismatique", 0x1F, 100, 100, [P(275)], 100, "Splits in three and strikes as one.", "Se divise en trois pour ne porter qu'un coup.", 0, 0, 40, True)]),
 E(34, "McBurn", "chr034", gid=107, donor=19, stats=19, field=2, anims=("chr024", "chr010"), height=1.05,
   effects=[fx(130, "atk034_0")], hit=Hit(0, 933, eff(130, 3, "NODE_R_ARM", size=0.9), speed=1.3, shot=True),
   weapon=(1332, 605, 0x0C, 4.0, 3, "Demon Flames", "Flammes démoniaques", "The black flames of the Almighty Conflagration.", "Les flammes noires du Seigneur des Flammes."),
   female=0, kit=(418, 518, 3223, 3221), quartz=(3606, 3605, 3446, 3528, 3525, 3442, 3566),
   outfits=[("C_CHR034_C00", "Demonic Form", "Forme démoniaque", "The Almighty Conflagration's true nature.", "La vraie nature du Seigneur des Flammes.")],
   order=O(ATTACK, 100, 8, 5, "Almighty Conflagration", "Seigneur des Flammes", "Everything burns.", "Tout brûle.", [up(STR, 2, 3), up(ATS, 2, 3), (CP, 50, 0, 0), (EP, 50, 0, 0)]),
   crafts=[
   C(2453, "AniBtlCraft00", "Flames of Judgment", "Flammes du Jugement", 0x0D, 100, 6, [M(150), (BURN, 100, 3, 0)], 50, "Calls down a blazing sphere.", "Fait tomber une sphère ardente.", 150, 10),
   C(2151, "AniBtlCraft01", "Hellhounds", "Chiens de l'enfer", 0x14, 100, 3, [M(150), (BURN, 50, 3, 0), (KO, 20, 0, 0)], 40, "Unleashes a pack of flaming hounds.", "Lâche une meute de chiens de flammes.", 100, 20),
   C(2902, "AniBtlTensionMax", "Overheat", "Surchauffe", 0x0B, 0, 1, [up(ATS), up(SPD), (CP_REGEN, 20, 3, 0)], 40, "Starts to take the fight seriously.", "Commence à prendre le combat au sérieux."),
   C(3020, "AniBtlSCraft00", "Incandescent Hellfire", "Feux incandescents", 0x1F, 100, 100, [M(300), (BURN, 100, 3, 0)], 100, "Burns the whole battlefield to ashes.", "Réduit tout le champ de bataille en cendres.", 0, 0, 40, True)]),
 E(35, "Arianrhod", "chr033", gid=108, donor=16, stats=16, field=8, anims=("chr021", "chr011"), height=1.08, own_init=True,
   effects=[fx(130, "atk033_0"), fx(131, "atk033_1")], battle_effects=[fx(130, "atk033_0"), fx(131, "atk033_1"), CHARGE],
   hit=Hit(230, 333, eff(131, 12), start=68.3, speed=1.0),
   weapon=(1362, 640, 0x0C, 4.0, 3, "Lance of the Saint", "Lance de la Sainte", "The great lance of the Steel Maiden.", "La grande lance de la Dame de fer."),
   female=1, kit=(414, 514, 3227, 3222), quartz=(3445, 3346, 3567, 3490, 3527, 3565, 3563),
   outfits=[("C_CHR033_C00", "Helm of the Steel Maiden", "Heaume de la Dame de fer", "Armor and helm, as she first appeared.", "L'armure et son heaume, visage caché.")],
   order=O(GUARD, 10, 10, 5, "Aegis of the Saint", "Égide de la Sainte", "Under her lance, nobody falls.", "Sous sa lance, nul ne tombe.", [(HP, 50, 0, 0), up(STR, 2, 3), up(DEF, 2, 3)]),
   crafts=[
   C(3051, "AniBtlCraft00", "Sturm Lanzer", "Sturmlanze", 0x12, 100, 6, [P(160), (DELAY, 100, 10, 0)], 50, "A cavalry charge nobody can stop.", "Une charge de cavalerie que rien n'arrête.", 150, 20),
   C(2103, "AniBtlCraft01", "Anglican Hammer", "Marteau Anglia", 0x0F, 100, 10, [M(150), (SEAL, 50, 2, 0), (IMPEDE, 100, 0, 0)], 60, "Lightning from the heavens strikes a vast area.", "La foudre du ciel s'abat sur une vaste zone.", 100, 10),
   C(2152, "AniBtlCraft02", "Ultimate Saber", "Sabre profond", 0x10, 0, 10, [P(160), up(DEF_DOWN, 3, 2), up(ADF_DOWN, 3, 2), up(SPD_DOWN, 3, 2)], 50, "Sweeps away everything around her.", "Balaie tout ce qui l'entoure.", 200, 15),
   C(2902, "AniBtlTensionMax", "Saint's Aura", "Aura de la Sainte", 0x0B, 0, 1, [up(STR), up(DEF), (HP, 50, 0, 0)], 50, "The aura of the Lance Maiden.", "L'aura de la Sainte à la lance."),
   C(2170, "AniBtlSCraft00", "Holy Grand Cross", "Grande Croix sacrée", 0x1F, 100, 100, [P(300)], 100, "The Steel Maiden's holy lance pierces all.", "La lance sacrée de la Dame de fer perce tout.", 0, 0, 40, True)]),
 E(36, "Ines", "chr037", gid=110, donor=8, stats=17, field=8, anims=("chr003", "chr011"), height=1.02, arts=True,
   effects=[fx(130, "atk037_0")], hit=Hit(799, 799, eff(130, 12, "", (1.0, 1.0, -0.2), (60.0, 0.0, 80.0))),
   spells=[Spell("AniBtlSCraft00", [on(TARGET, "mgea04_00", 0, 3, "", (0.0, 0.1, 0.0)), on(TARGET, "cr037_00_3", 1000, 12), on(TARGET, "cr037_01_1", 1500, 12)], [1000, 1500, 2000], view=(16.0, -34.0, 18.0, 1.5), grand=True, tail=1300, moves=INES_S, decor=("sc033_00_0", 1.0),
           more=[(0, ("sound", 15330)), (1000, ("sound", 36650, 0.8)), (1500, ("sound", 36692)), (2000, ("sound", 4283, 0.8))])],
   weapon=(1360, 595, 0x0C, 3.0, 3, "Stalwart Halberd", "Hallebarde inflexible", "The heavy halberd of Ines the Stalwart.", "La lourde hallebarde d'Ines l'Inflexible."),
   female=1, kit=(414, 514, 3219, 3211), quartz=(3337, 3390, 3322, 3421, 3373, 3318, 3548),
   order=O(GUARD, 40, 10, 2, "Steel Rampart", "Rempart d'acier", "A wall that does not move.", "Un mur qui ne bouge pas.", [up(DEF, 2, 3), up(ADF, 2, 3)]),
   crafts=[
   C(2003, "AniBtlCraft00", "Helm Splitter", "Briseur de casques", 0x0E, 3, 3, [P(170), (FAINT, 50, 2, 0)], 40, "Brings the halberd down on the enemy's head.", "Abat la hallebarde sur la tête de l'ennemi.", 200, 30),
   C(2800, "AniBtlCraft01", "Heavy Divider", "Pourfendeur de métal", 0x14, 100, 4, [P(150), (DELAY, 100, 10, 0), up(MOV_DOWN, 3, 2)], 50, "Splits the ground in a straight line.", "Fend le sol en ligne droite.", 200, 20),
   C(2153, "AniBtlCraft02", "Shield of the Order", "Bouclier de l'Ordre", 0x0B, 0, 1, [(BARRIER, 1, 0, 0), up(DEF)], 40, "A barrier that blocks one attack.", "Une barrière qui bloque une attaque."),
   C(2902, "AniBtlTensionMax", "Enhanced", "Exaltation", 0x0B, 0, 1, [up(STR), up(DEF)], 30, "Not one step back.", "Pas un pas en arrière."),
   C(2170, "AniBtlSCraft00", "Titanic Divide", "Fracture du Titan", 0x1F, 100, 100, [P(275), up(DEF_DOWN, 3, 2)], 100, "The Stalwart's halberd splits the earth under every enemy.", "La hallebarde de l'Inflexible ouvre la terre sous tous les ennemis.", 0, 0, 40, True)]),
 E(37, "Ennea", "chr039", gid=111, donor=1, stats=23, field=1, anims=("chr001", "chr011"), height=1.0, own_init=True, arts=True,
   effects=[fx(130, "atk039_0")], battle_effects=[fx(130, "atk039_0"), CHARGE],
   hit=Hit(1500, 1700, eff(130, 0x200000C, "", (-0.2, 1.5, 0.0)), speed=3.0, shot=True),
   spells=[Spell("AniBtlSCraft00", [on(TARGET, "mgsk00_00", 0, 3, "", (0.0, 0.5, 0.0))], [800, 1300, 1800, 3300, 3600], view=(17.0, -28.0, 16.0, 1.6), grand=True, moves=ENNEA_S, decor=("sc026_00_0", 2.0), more=[(0, ("sound", 4195))])],
   weapon=(1292, 575, 0x0A, 10.0, 1, "Bow of Magic", "Arc enchanté", "The orbal bow of Ennea the Entrancing.", "L'arc orbal d'Ennea l'Envoûtante."),
   female=1, kit=(414, 514, 3214, 3206), quartz=(3559, 3585, 3421, 3507, 3324, 3545, 3504),
   order=O(SPEED, 50, 6, 3, "Bewitching Volley", "Volée envoûtante", "Arrows fly before the enemy can move.", "Les flèches partent avant que l'ennemi ne bouge.", [(ACCEL, 0, 0, 0)]),
   crafts=[
   C(2151, "AniBtlCraft00", "Piercing Arrow", "Flèche transperçante", 0x14, 100, 3, [P(150)], 30, "An arrow that goes straight through its targets.", "Une flèche qui transperce toutes ses cibles.", 100, 20),
   C(2653, "AniBtlCraft01", "Angel Arrow", "Flèche angélique", 0x0C, 6, 4, [M(130), (CONFUSE, 50, 2, 0)], 40, "An arrow whose light bewitches.", "Une flèche dont la lumière ensorcelle.", 50, 10),
   C(2653, "AniBtlCraft02", "Medusa Arrow", "Flèche de Méduse", 0x0C, 6, 4, [M(130), (PETRIFY, 30, 3, 0)], 40, "An arrow that turns flesh to stone.", "Une flèche qui change la chair en pierre.", 50, 10),
   C(2503, "AniBtlCraft03", "Accel Arrow", "Flèche accélération", 0x0E, 6, 5, [(ACCEL, 0, 0, 0), up(SPD, 3, 2)], 60, "Brings forward the allies' next turns.", "Avance le tour des alliés de la zone."),
   C(2902, "AniBtlTensionMax", "Enhanced", "Exaltation", 0x0B, 0, 1, [up(STR), up(ATS)], 30, "A smile that promises trouble.", "Un sourire qui n'annonce rien de bon."),
   C(2170, "AniBtlSCraft00", "Artemis Arrow", "Flèche d'Artémis", 0x1F, 100, 100, [M(275), (CONFUSE, 50, 3, 0)], 100, "Every enchantment she knows, drawn in a single arrow.", "Tous ses enchantements réunis dans une seule flèche.", 0, 0, 40, True)]),
 E(38, "Wallace", "chr020", gid=100, donor=8, stats=8, field=8, anims=("chr008", "chr010"), height=1.1, own_init=True,
   effects=[fx(130, "atk020_0"), fx(131, "atk020_1")], battle_effects=[CHARGE, fx(130, "atk020_0"), fx(131, "atk020_1")],
   hit=Hit(550, 600, eff(130, 3, "", (-0.2, 0.0, 0.0), (0.0, 4.0, 0.0))),
   spells=[Spell("AniBtlSCraft00", [on(TARGET, "mgcl00_00"), on(TARGET, "mgwi02_01")], [1166, 1664, 1996, 2328, 2660], view=(17.0, -32.0, 24.0, 2.0), grand=True, moves=WALLACE_S, decor=("sc028_00_0", 1.0), more=[(0, ("sound", 36712)), (2660, ("sound", 36706))])],
   weapon=(1361, 605, 0x0A, 3.0, 1, "Black Whirlwind", "Tourbillon noir", "The cross spear of the Black Whirlwind.", "La lance cruciforme du Tourbillon noir."),
   female=0, kit=(413, 513, 3218, 3201), quartz=(3437, 3422, 3520, 3390, 3466, 3322, 3548),
   outfits=[("C_CHR020_C00", "Burnt Uniform", "Uniforme brûlé", "The scars of a fierce battle.", "Les traces d'une rude bataille.")],
   order=O(BREAK_, 200, 6, 2, "Black Gale", "Bourrasque noire", "A charge that scatters whole armies.", "Une charge qui disperse des armées.", [up(STR, 2, 2), up(SPD, 2, 2)]),
   crafts=[
   C(2500, "AniBtlCraft00", "Flurry of Thorns", "Écharde de Southern", 0x0C, 2, 5, [P(140), up(SPD_DOWN, 3, 2)], 40, "Countless thrusts, fast as the wind.", "D'innombrables estocades, vives comme le vent.", 150, 10),
   C(2454, "AniBtlCraft01", "Dark Howl", "Grondement sombre", 0x10, 0, 7, [P(170), (KO, 20, 0, 0)], 50, "A black gale that swallows everything around.", "Une bourrasque noire qui engloutit les alentours.", 200, 15),
   C(2902, "AniBtlCraft02", "Piercing Yell", "Fil tranché", 0x0B, 0, 1, [up(STR), up(SPD), (HP, 15, 0, 0)], 30, "The battle cry of the Bardias school.", "Le cri de guerre de l'école Bardias."),
   C(2170, "AniBtlSCraft00", "Black Maelstrom", "Maelström noir", 0x1F, 100, 100, [P(275), up(SPD_DOWN, 3, 2)], 100, "The Black Whirlwind lives up to his name.", "Le Tourbillon noir porte bien son nom.", 0, 0, 40, True)]),
 E(39, "Campanella", "chr032", gid=106, donor=2, stats=5, field=2, anims=("chr018", "chr010"), height=0.98,
   effects=[fx(130, "atk032_0"), fx(131, "atk032_1")], hit=Hit(880, 1380, eff(131, 3, "NODE_R_ARM", (0.0, -0.02, 0.0)), shot=True,
   field=eff(131, 12, "", (0.0, 0.2, 1.0))),
   spells=[Spell("AniBtlSCraft00", [on(TARGET, "cr032_00_%d0" % n, 0, 12, "", (0.0, 3.0, 0.0)) for n in range(1, 6)]
                                   + [on(TARGET, "cr032_00_%d1" % n, 1250 + 250 * n, 12, "", (0.0, 1.0, 0.0)) for n in range(1, 6)] + [on(TARGET, "cr032_00_9", 1500 + 250 * n, 12, "", (0.0, 1.0, 0.0)) for n in range(1, 6)],
                 [1750, 2000, 2250, 2500, 2750, 3300], view=(15.0, -30.0, 17.0, 2.0), grand=True, moves=CAMPANELLA_S, decor=("sc019_00_1", 2.0),
                 more=[(0, ("sound", 4323)), (1300, ("sound", 4334, 0.7))] + [(1250 + 250 * n, m) for n in range(1, 6) for m in (("stop", "cr032_00_%d0" % n), ("sound", 36637))],
                 after=[("fx", 130, "NODE_R_ARM", (0.0, -0.07, 0.0), 1.0, 3, 2)])],
   weapon=(1332, 560, 0x0C, 4.0, 3, "Fool's Bell", "Clochette du Bouffon", "The Fool's favorite prop.", "L'accessoire favori du Bouffon."),
   female=0, kit=(409, 509, 3207, 3212), quartz=(3599, 3598, 3521, 3558, 3481, 3580, 3518),
   outfits=[("C_CHR032_C00", "Conductor's Uniform", "Uniforme de contrôleur", "Tickets, please!", "Billets, s'il vous plaît !")],
   order=O(EVADE, 50, 4, 3, "Grand Illusion", "La Grande Illusion", "Now you see us, now you don't.", "Nous voilà… et nous voilà partis.", [up(ATS, 2, 3), (EP, 30, 0, 0)]),
   crafts=[
   C(2653, "AniBtlCraft00", "Seven Spheres", "Les Sept Sphères", 0x0C, 4, 8, [M(150), (VANISH, 30, 2, 0)], 50, "Seven dancing spheres, and some may vanish.", "Sept sphères dansantes… et parfois l'on disparaît.", 100, 10),
   C(2103, "AniBtlCraft01", "Nightmare Shuffle", "Valse de cauchemar", 0x0F, 100, 10, [M(100), (DELAY, 100, 10, 0), (NIGHTMARE, 50, 3, 0)], 60, "Shuffles the battle like a deck of cards.", "Rebat le combat comme un jeu de cartes.", 0, 0),
   C(2902, "AniBtlTensionMax", "It's Showtime!", "It's show time!", 0x0B, 0, 1, [up(ATS), up(SPD), (HP, 10, 0, 0)], 30, "Ladies and gentlemen...", "Mesdames et messieurs…"),
   C(2170, "AniBtlSCraft00", "Fool's Grand Finale", "Bouquet final du Bouffon", 0x1F, 100, 100, [M(300), (NIGHTMARE, 50, 3, 0)], 100, "The curtain falls... on the audience.", "Le rideau tombe… sur les spectateurs.", 0, 0, 40, True)]),
]

# --- ceux que l'histoire ne fait jamais combattre : modeles, combats, crafts et voix de Cold Steel IV (tools/cs4_pack.py).
# Puissances, zones, couts et effets : ceux du 4. Le mod n'ajoute ces fiches que si les fichiers du 4 sont en place.
CS4 = [
 E(42, "Toval", "chr046", gid=125, donor=19, stats=19, field=24, anims=("chr024", "chr006"), height=1.05, story=True, model="C_CHR04B",
   effects=[CHARGE, fx(130, "atk046b"), fx(131, "atk046"), fx(132, "atk046c")],
   hit=Hit(500, 550, eff(131, 3, "", (0.0, 1.4, 0.3), (0.0, 17.0, -57.0))),
   spells=[Spell("AniBtlCraft03", [on(TARGET, "mgwa05_00", 0, 3, "", (0.0, 0.05, 0.0))], [1000], chant=400, heal=True, tail=800)],
   weapon=(1302, 560, 0x0A, 3.0, 1, "Stun Rod", "Matraque orbale", "The orbal stun rod of the Zero Artisan.", "La matraque orbale de « l'Artisan zéro »."),
   female=0, kit=(418, 518, 3224, 3215), quartz=(3599, 3598, 3521, 3558, 3585, 3545, 3583),
   order=O(CAST, 0, 4, 5, "Spiral Arts", "Arts en spirale", "Everyone casts as fast as the Zero Artisan.", "Tous incantent aussi vite que l'Artisan zéro.", [(EP, 100, 0, 0)]),
   crafts=[
   C(2500, "AniBtlCraft00", "Double Strike", "Double impact", 0x0A, 3, 0, [P(120), (IMPEDE, 100, 0, 0), (SEAL, 20, 2, 0)], 20, "Two rapid strikes that hinder movement.", "Deux coups rapides qui entravent les mouvements.", 0, 20, 25),
   C(2500, "AniBtlCraft01", "Dizzying Blow", "Coup étourdissant", 0x0A, 3, 0, [P(140), (FAINT, 20, 2, 0), (BALANCE, 100, 2, 0)], 40, "A heavy blow that knocks the target senseless.", "Un coup puissant qui sonne sa cible.", 100, YES, 25),
   C(2103, "AniBtlCraft02", "Sphere Break", "Rupture sphérique", 0x0E, 6, 5, [M(160), (MUTE, 100, 2, 0), up(ADF_DOWN, 4, 2)], 60, "A field of energy that seals arts.", "Un champ d'énergie qui scelle les arts.", 0, YES),
   C(2604, "AniBtlCraft03", "Bracer's Aid", "Secours du bracelier", 0x0F, 100, 5, [(HP, 30, 0, 0), (CP, 10, 0, 0)], 40, "Protecting people comes first.", "Protéger les gens passe avant tout."),
   C(2170, "AniBtlSCraft00", "Rebellion Storm", "Tempête rebelle", 0x1F, 100, 100, [M(300)], 100, "Spheres of compressed wind fall on every enemy.", "Des sphères de vent comprimé s'abattent sur tous les ennemis.", 0, 0, 40, True)]),
 E(43, "Vita", "chr045", gid=124, donor=5, stats=5, field=5, anims=("chr005", "chr018", "chr022"), height=1.0, story=True, model="C_CHR04C", fan=True,
   effects=[fx(130, "atk045_1")], hit=Hit(750, 1400, eff(130, 3)),
   weapon=(1332, 610, 0x0C, 4.0, 3, "Azure Fan", "Éventail d'azur", "The fan of the Azure Abyss, sharper than any blade.", "L'éventail de l'Abysse azur, plus tranchant qu'une lame."),
   female=1, kit=(414, 514, 3225, 3223), quartz=(3599, 3598, 3521, 3558, 3481, 3580, 3583),
   order=O(GUARD, 40, 6, 4, "Azure Feathers", "Plumes d'azur", "The Azure Abyss spreads her wings over her allies.", "L'Abysse azur étend ses ailes sur ses alliés.", [(HP, 30, 0, 0)]),
   crafts=[
   C(2103, "AniBtlCraft00", "Dancing Blades", "Danse des lames", 0x0E, 6, 5, [P(130)], 40, "A dance of blades that slices everything around.", "Une danse de lames qui taille tout sur son passage.", 0, 25, 25),
   C(2103, "AniBtlCraft01", "Frozen Prison", "Prison de glace", 0x0E, 6, 5, [M(140), (FREEZE, 100, 2, 0)], 60, "Locks the area in otherworldly ice.", "Emprisonne la zone dans une glace d'un autre monde.", 150, YES),
   C(2170, "AniBtlCraft02", "Invoke Grianos", "Invocation de Grianos", 0x1F, 100, 100, [M(185), (MUTE, 100, 4, 0)], 80, "Calls an illusion of her familiar down on the field.", "Fait surgir l'illusion de son familier sur le champ de bataille.", 0, YES),
   C(2902, "AniBtlTensionMax", "Azure Veil", "Voile d'azur", 0x0B, 0, 1, [up(ATS), up(ADF), (EP, 10, 0, 0)], 40, "Draws power from the bottom of the abyss.", "Puise sa force au fond de l'abîme."),
   C(2170, "AniBtlSCraft00", "Aria of the Abyss", "Aria des Abysses", 0x1F, 100, 100, [M(320)], 100, "The diva's song drags every enemy into the abyss.", "Le chant de la diva entraîne tous les ennemis dans l'abîme.", 0, 0, 40, True)]),
 E(41, "Randy", "chr042", gid=121, donor=17, stats=17, field=17, anims=("chr017", "chr024", "chr010"), height=1.05, story=True, model="C_CHR04L",
   effects=[CHARGE, fx(130, "atk042_0")], hit=Hit(433, 433, eff(130, 0xC, "", (-0.02, 1.36, 0.25), (4.59, -2.13, 29.41), 1.3)),
   weapon=(1400, 605, 0x0C, 3.0, 3, "Devastator", "Dévastatrice", "The stun halberd of the Red Reaper.", "La hallebarde de la Faucheuse rouge."),
   female=0, kit=(418, 518, 3205, 3200), quartz=(3437, 3438, 3527, 3390, 3440, 3345, 3563),
   outfits=[("C_CHR042_C00", "Training Outfit", "Tenue d'entraînement", "What he wears to work up a sweat.", "Ce qu'il met pour transpirer un peu.")],
   order=O(ATTACK, 40, 6, 3, "Proud Warrior", "Fier guerrier", "The ace of Zephyr leads the charge.", "L'as de Zephyr mène la charge.", [up(STR, 2, 3), (CP, 20, 0, 0)]),
   crafts=[
   C(3200, "AniBtlCraft00", "Death Storm", "Tempête mortelle", 0x12, 100, 4, [P(140), (KO, 20, 0, 0)], 40, "A spinning charge that mows down everything in its path.", "Une charge tournoyante qui fauche tout sur son passage.", 200, 20, 25),
   C(2003, "AniBtlCraft01", "Crimson Gale", "Bourrasque écarlate", 0x0E, 2, 7, [P(170), (BURN, 50, 2, 0)], 60, "Slams the ground and sets the whole area ablaze.", "Frappe le sol et embrase toute la zone.", 50, 20),
   C(2902, "AniBtlCraft02", "War Cry", "Cri de guerre", 0x0B, 0, 1, [(CP, 80, 0, 0), up(STR, 3, 2)], 0, "The roar of the battlefield wakes the warrior in him.", "Le rugissement des champs de bataille réveille le guerrier en lui."),
   C(2170, "AniBtlSCraft00", "Berserker", "Berserker", 0x1F, 100, 100, [P(320)], 100, "The Red Reaper unleashes everything he has.", "La Faucheuse rouge libère toute sa puissance.", 0, 0, 40, True)]),
 E(40, "Osborne", "chr078", gid=144, donor=16, stats=16, field=16, anims=("chr024", "chr016", "chr006", "chr010"), height=1.1, story=True, model="C_CHR07G",
   effects=[CHARGE, fx(130, "atk078_0"), fx(131, "atk078_1")], hit=Hit(700, 733, eff(131, 0xC)),
   weapon=(1450, 645, 0x0C, 3.0, 3, "Sword of the Chancellor", "Épée du Chancelier", "The great sword of the Blood and Iron Chancellor.", "La grande épée du Chancelier de fer."),
   female=0, kit=(413, 513, 3210, 3227), quartz=(3445, 3605, 3567, 3490, 3527, 3565, 3563),
   outfits=[("C_CHR078_C01", "White Mantle", "Manteau blanc", "What he wears for the final hour.", "Sa tenue pour l'heure dernière.")],
   order=O(ATTACK, 60, 8, 5, "Blood and Iron", "Fer et sang", "The Empire marches behind its Chancellor.", "L'Empire marche derrière son Chancelier.", [up(STR, 2, 3), up(DEF, 2, 3), (CP, 30, 0, 0)]),
   crafts=[
   C(2500, "AniBtlCraft00", "Obsidian Blaze", "Brasier d'obsidienne", 0x0C, 4, 7, [P(140), (BURN, 100, 2, 0)], 40, "A slash wreathed in black flames.", "Une taillade nimbée de flammes noires.", 150, 20),
   C(2170, "AniBtlCraft01", "Atropos Blade", "Lame d'Atropos", 0x1F, 100, 100, [P(200), (DELAY, 100, 20, 0), up(SPD_DOWN, 3, 3)], 60, "A blade that cuts the thread of fate.", "Une lame qui tranche le fil du destin.", 50, 20),
   C(2103, "AniBtlCraft02", "Malevolent Massacre", "Massacre maléfique", 0x0F, 8, 7, [P(170), up(STR_DOWN, 3, 3), up(DEF_DOWN, 3, 3)], 60, "A storm of blows that leaves nobody standing.", "Un déluge de coups qui ne laisse personne debout.", 200, 25),
   C(2170, "AniBtlCraft03", "Conqueror's Sovereignty", "Souveraineté du conquérant", 0x1F, 100, 100, [P(240), (VANISH, 30, 2, 0), (DELAY, 100, 30, 0)], 80, "His mere presence drives his enemies off the field.", "Sa seule présence chasse ses ennemis du champ de bataille.", 0, YES),
   C(2902, "AniBtlTensionMax", "Demonic Howl", "Hurlement démoniaque", 0x0B, 0, 1, [(CP, 100, 0, 0), (HP, 10, 0, 0), up(STR, 4)], 0, "The howl of the Ebon King rises from within.", "Le hurlement du roi d'ébène monte du plus profond."),
   C(2170, "AniBtlSCraft00", "Black Lion's Roar", "Rugissement du lion noir", 0x1F, 100, 100, [P(400), (NIGHTMARE, 50, 2, 0), up(DEF_DOWN, 3, 3)], 100, "The lion's fangs close on every enemy.", "Les crocs du lion se referment sur tous les ennemis.", 0, 0, 40, True)]),
]
for e in CS4: e.battle_effects = e.effects; e.hit.speed_battle = e.hit.speed = 1.3 if e.fan else 1.5

# --- textes des crafts, dans la presentation du jeu -----------------------------------------
RANK = [(240, "SS+"), (200, "SS"), (180, "S+"), (170, "S"), (160, "A+"), (150, "A"), (140, "B+"), (130, "B"), (120, "C+"), (110, "C"), (100, "D")]
BREAK = [(400, "SS"), (350, "S+"), (300, "S"), (250, "A+"), (200, "A"), (150, "B+"), (100, "B"), (75, "C+"), (50, "C"), (0, "D")]
AIL = {11: ("Seal", "Paralysie"), 12: ("Mute", "Silence"), 13: ("Blind", "Aveuglement"), 14: ("Sleep", "Sommeil"), 15: ("Burn", "Brûlure"),
       16: ("Freeze", "Gerçure"), 17: ("Petrify", "Pétrification"), 18: ("Faint", "Évanouissement"), 19: ("Confuse", "Confusion"),
       20: ("Deathblow", "Mort instantanée"), 21: ("Nightmare", "Cauchemar"), 26: ("Balance Down", "Déséquilibre"), 29: ("Vanish", "Disparition")}   # noms de l'exe
ST = {0: ("STR", "PUI"), 1: ("DEF", "DÉF"), 2: ("ATS", "PSA"), 3: ("ADF", "DFA"), 4: ("SPD", "VIT"), 5: ("MOV", "DPL")}
def rank(p, s): return ({400: "5S+", 320: "4S+", 300: "4S", 275: "SSS+", 250: "SSS"} if s else {}).get(p) or next(n for v, n in RANK if p >= v)
def describe(c, l):
    fr = l == 1; hl = lambda t: "#11C%s#0C" % t; size = "ZERO SMALL"
    a = c.area; zone = "S" if a <= 4 else "M" if a <= 6 else "L" if a <= 8 else "LL"
    where = ("Soi" if fr else "Self") if c.shape == 0x0B and c.rng == 0 else ("Tous" if fr else "All") if c.shape == 0x1F else \
        ("Un" if fr else "One") if c.shape in (0x0A, 0x0B) and a <= 2 else \
        ("Ligne " if fr else "Line ") + ("S" if a < 3 else "M" if a == 3 else "L") + (" (visée)" if fr else " (Set)") if c.shape in (0x14, 0x12) else \
        "Zone " * fr + "Area " * (not fr) + zone + {0x10: " (Soi)" if fr else " (Self)", 0x0C: ""}.get(c.shape, " (visée)" if fr else " (Set)")
    out, ups, buff = [], {}, []
    kind = c.fx[0][0]
    if kind in (1, 2):
        u = ("Oui" if fr else "Yes") if c.unb == YES else ("Non" if fr else "No") if c.s_craft or c.unb == 0 else "+%d%%" % c.unb
        out.append("%s (#11C#240I%s#0C#11C#242I%s#0C#11C#244I%s#0C)" % (("Physique", "Magique")[kind - 1] if fr else ("Physical", "Magical")[kind - 1],
                   rank(c.fx[0][1], c.s_craft), next(n for v, n in BREAK if c.brk >= v), u))
    else: out.append("Soutien" if fr else "Support")
    out.append(hl(where))
    turn = lambda n: ("%d tours" if fr else "%d turns") % n
    for t, v1, v2, _ in c.fx:
        if t in (1, 2): continue
        if 65 <= t <= 70 or 30 <= t <= 35:
            k = (t >= 65, v1, v2); ups.setdefault(k, []).append(ST[t - (65 if t >= 65 else 30)][l])
        elif t == 22: buff.append("%s+%d" % (("Délai" if fr else "Delay"), v2))
        elif t in AIL: buff.append(AIL[t][l] + (" (%d%%)" % v1 if t in (20,) or v1 < 100 else ""))
        elif t == 25: buff.append("Entrave" if fr else "Impede")
        elif t == 73: buff.append("Accélération" if fr else "Accelerate")
        elif t == INSIGHT: buff.append(("Illumination (%s)" if fr else "Insight (%s)") % turn(v2))
        elif t == CP: buff.append(("PC+%d" if fr else "CP+%d") % v1)
        elif t == EP: buff.append(("Rend %d%% PE" if fr else "Restores %d%% EP") % v1)
        elif t == 103: buff.append(("Rend %d%% PV" if fr else "Restores %d%% HP") % v1)
        elif t == 115: buff.append(("PC+%d (%s)" if fr else "CP+%d (%s)") % (v1, turn(v2)))
        elif t == 170: buff.append("Bloque 1 attaque" if fr else "Blocks 1 attack")
        else: raise SystemExit("effet sans texte : %d (%s)" % (t, c.en))
    for (gain, v, n), l2 in ups.items():
        amount = {999991: "(S)", 999992: "(M)", 999993: "(L)"}.get(v, "(%d%%)" % v)
        buff.append("%s%s%s (%s)" % ("/".join(l2), "↑" if gain else "↓", amount, turn(n)))
    if buff: out.append(hl("/".join(buff)))
    return "[ " + " - ".join(out) + " ]\n  " + (c.tfr if fr else c.ten)

def describe_order(o, l):
    fr = l == 1; hl = lambda t: "#11C%s#0C" % t
    head = {ATTACK: ("Attack", "Attaque", "Damage+%d%%", "Dégâts+%d%%", 0), BREAK_: ("Break", "Rupture", "Break damage+%d%%", "Dégâts de Rupture+%d%%", 0),
            GUARD: ("Defense", "Défense", "%d%% damage reduction", "Dégâts reçus -%d%%", 1), SPEED: ("Speed", "Vitesse", "Delay -%d%%", "Délai -%d%%", 1),
            CRITICAL: ("Strike", "Frappe", "Critical+%d%%", "Critique+%d%%", 0), EVADE: ("Special", "Spécial", "%d%% evade", "Esquive %d%%", 0),
            CAST: ("Magic", "Magie", "Cast time -%d%%", "Incantation -%d%%", 1)}[o.base]
    what = head[2 + fr] % (100 - o.value if head[4] else o.value)
    out = ["%s (%s/%s)" % (head[fr], hl(("%d tours" if fr else "%d turns") % o.turns), hl(what))]
    ups = {}
    for t, v1, v2, _ in o.fx:
        if 65 <= t <= 70: ups.setdefault((v1, v2), []).append(ST[t - 65][l])
        elif t == INSIGHT: out.append(hl("Illumination (%d tours)" % v2 if fr else "Insight (%d turns)" % v2))
        elif t == ACCEL: out.append(hl("Célérité" if fr else "Accelerate"))
        elif t == CP: out.append(hl(("PC+%d" if fr else "CP+%d") % v1))
        elif t in (HP, EP): out.append(hl(("Rend %d%% " if fr else "Restores %d%% ") % v1 + {HP: ("HP", "PV"), EP: ("EP", "PE")}[t][l]))
        else: raise SystemExit("ordre sans texte : %d (%s)" % (t, o.en))
    for (v, n), l2 in ups.items(): out.append(hl("%s↑(%s) (%s)" % ("/".join(l2), "SML"[v - 999991], ("%d tours" if fr else "%d turns") % n)))
    return "[ " + " - ".join(out) + " ]\n  " + (o.tfr if fr else o.ten)

# --- clips ----------------------------------------------------------------------------------
def clip_table(d):
    a, e = sen.table(d)["AnimeClipTable"]; out = {}
    while True:
        m, = struct.unpack_from("<I", d, a)
        if not m: return out
        out.setdefault(d[a + 36:a + 68].split(b"\0")[0].decode(), []).append((m, d[a + 4:a + 36].split(b"\0")[0].decode())); a += 68

def main():
    packs = pka.Archive(sen.GAME + "/data/asset/D3D11/assets.pka")
    def lend(chr_, clip, mask):
        """Paquet de `chr_` qui contient ce clip."""
        for m, p in tables[chr_].get(clip, []):
            if m in ((1, 256) if mask in (1, 256) else (mask,)) and packs.clip(p + ".pkg", clip): return p
    tables = {}
    cpp = ["// Generated by tools/make_enemies.py: do not edit. Sheets, crafts and animation functions of the",
           "// playable enemies. The functions are this mod's own (tools/enemy_anim.py), assembled offline.", '#include "enemies.h"', "", "namespace enemies {", "namespace {", ""]
    q = lambda s: '"' + "".join(ch if 32 <= ord(ch) < 127 and ch not in '"\\' else "\\n" if ch == "\n" else "\\" + ch if ch in '"\\' else "".join("\\%03o" % b for b in ch.encode()) for ch in s) + '"'
    sheets = []; sheets4 = []; report = []
    def fnv(b):
        h = 0xCBF29CE484222325
        for c in b: h = (h ^ c) * 0x100000001B3 & 0xFFFFFFFFFFFFFFFF
        return h
    if not os.path.exists(cs4_pack.GAME4): raise SystemExit("Cold Steel IV doit etre installe : les fiches de Toval, Vita, Randy et Osborne s'appuient sur ses scripts")
    for e in ENEMIES + CS4:
        d = cs4_pack.merged(e.script)[0] if e.model else sen.script(e.script); have = sen.table(d); d_fr = d if e.model else sen.script(e.script, "fr"); assert have == sen.table(d_fr)
        for c in (e.script, *e.anims, "chr001"): tables.setdefault(c, clip_table(sen.script(c)))
        own = clip_table(d) if e.model else tables[e.script]; loaded = {k for k, v in own.items() if any(m in (1, 256) for m, _ in v)}
        clips, by = [], {}
        # Poses : le premier preteur qui a le clip impose l'enchainement et fournit tous ses clips.
        for what, order, key in (("win", WIN, "BTL_WIN"), ("level", LEVEL, "BTL_LEVELUP")):
            who = "" if e.model and key in loaded else next(c for c in e.anims if lend(c, key, 256)); seq = order.get(who, order[""]); setattr(e, what, seq)
            for n in dict.fromkeys(c[0] for c in seq):
                if n in loaded: continue
                clips.append((256, lend(who, n, 256), n)); by.setdefault(clips[-1][1], []).append(n)
        for n in STORY + BATTLE if e.story else ():   # ses propres poses de scene, chargees avec le reste
            if n in own and n not in loaded:
                clips.append((256, own[n][0][1], n)); by.setdefault(own[n][0][1], []).append(n); loaded.add(n)
        for mask, names in ((1, FIELD), (256, BATTLE + STORY * e.story), (2, ["BTL_FLOAT", "BTL_CRUCIFIXION"]), (4, RIDE)):
            for n in names:
                if n in (own if mask in (2, 4) else loaded): continue
                src = next((p for c in (*e.anims, *(("chr001",) if mask == 4 else ())) for p in [lend(c, n, mask)] if p), None)
                if not src: raise SystemExit("%s : personne ne prete %s" % (e.script, n))
                clips.append((mask, src, n)); by.setdefault(src, []).append(n)
        clips.sort(key=lambda c: (c[0], c[1]))   # un paquet ne s'ouvre qu'une fois
        assert all(c[1] for c in clips), clips
        e.clips = set(own) | {c[2] for c in clips}
        voices = {}
        for n, (a, z) in have.items():
            if n.startswith(sen.DATA): continue
            try: ops = sen.decode(d, a, z)[0]
            except (sen.Bad, ValueError): continue
            v = [t[1] for op, _, r in ops if op == 0x3B and r[0] in (0x32, 0x3A) for t in r[1:] if isinstance(t, tuple) and t[0] == "ff" and t[1]]
            if v: voices[n] = v
        voices["rush"] = {"chr035": [6729, 6730]}.get(e.script)
        x, over = build(e, have, voices)
        for n, a in x.names.items():   # relecture complete, et tous les clips joues doivent etre charges
            if n.startswith(sen.DATA): continue
            end = min([o for o in x.names.values() if o > a] + [len(x.b)])
            for op, _, r in sen.decode(bytes(x.b), a, end)[0]:
                if op == 0x2C and r[1].strip("'") not in e.clips and not r[1].startswith(("'HORSE", "'BIKE")) and r[1].strip("'") not in own: raise SystemExit("%s/%s : clip absent %s" % (e.script, n, r[1]))
                if op in (2, 4) and r[0] == 11 and r[1].strip("'").replace("_org", "") not in {**have, **x.names}: raise SystemExit("%s/%s : fonction absente %s" % (e.script, n, r[1]))
        tag = "k" + e.name + "Cs4" * bool(e.model)
        cpp += ["// %s: %d functions, %d clips lent by %s" % (e.name, len(x.names), len(clips), ", ".join("%s (%d)" % (p, len(n)) for p, n in by.items())),
                "const uint8_t %sCode[] = {" % tag]
        cpp += ["    " + ",".join(map(str, x.b[i:i + 40])) + "," for i in range(0, len(x.b), 40)] + ["};"]
        cpp += ["const uint16_t %sJumps[] = {%s};" % (tag, ", ".join(map(str, x.rel))), "const Func %sFuncs[] = {" % tag]
        cpp += ['    {"%s", %d, %s},' % (n, a, "true" if n in over else "false") for n, a in x.names.items()] + ["};", "const Clip %sClips[] = {" % tag]
        cpp += ['    {%d, "%s", "%s"},' % c for c in clips] + ["};", "const Craft %sCrafts[] = {" % tag]
        ids = 3500 + 50 * (e.id - 28)
        for i, c in enumerate(e.crafts):
            c.id = ids + 20 if c.s_craft else ids + i
            fx4 = (c.fx + [(0, 0, 0, 0)] * 4)[:4]; assert len(c.fx) <= 4
            cpp.append("    {%d, %d, %d, %s,\n     {%s, %s},\n     {%s,\n      %s},\n     0x%02X, %s, %d, {%s}, %d, %d, %d, %d}," % (
                c.id, c.base, 10 if c.s_craft else i, q(c.ani), q(c.en), q(c.fr), q(describe(c, 0)), q(describe(c, 1)), c.shape, "%.1ff" % c.rng, c.area,
                ", ".join("{%d, %d, %d}" % f[:3] for f in fx4), c.cp, 10 if c.shape == 0x0B and c.rng == 0 else c.delay, c.brk if c.fx[0][0] in (1, 2) else 0xFFFF, 255 if c.fx[0][0] not in (1, 2) or c.s_craft or not c.unb else 0 if c.unb == YES else c.unb))
        o = e.order; o.id = ids + 30; assert len(o.fx) <= 4 and o.value >= 0
        cpp += ["};", "const Order %sOrder = {%d, %d, %d, %d, %d, {%s, %s},\n    {%s,\n     %s},\n    {%s}};" % (tag, o.id, o.base, o.cost, o.turns, o.value, q(o.en), q(o.fr),
                q(describe_order(o, 0)), q(describe_order(o, 1)), ", ".join("{%d, %d, %d}" % f[:3] for f in (o.fx + [(0, 0, 0, 0)] * 4)[:4])), ""]
        if e.outfits: cpp[-1:] = ["const Outfit %sOutfits[] = {" % tag] + ["    {%d, %s, {%s, %s}, {%s, %s}, %s}," % (1520 + 4 * (e.id - 28) + i, *map(q, f), "true" if f[0] in OUTFITS else "false")
                                                                    for i, f in enumerate(e.outfits)] + ["};", ""]
        w = e.weapon
        (sheets4 if e.model else sheets).append('    {%d, %d, "%s", "%s", %d, %d, %d, %d, {%s},\n     {%d, %d, %d, 0x%02X, %.1ff, %d, {%s, %s}, {%s, %s}},\n     %sCrafts, %d, &%sOrder, %s, %d, %sCode, sizeof(%sCode), %sJumps, %d, %sFuncs, %d, %sClips, %d,\n     {%d, %d}, {0x%016Xull, 0x%016Xull}, %s},' % (
            e.id, e.gid, e.name, e.script, e.donor, e.stats, e.field, e.female, ", ".join("%.1ff" % (v / 60) for v in MIGHT[e.id]), 1480 + e.id - 28, *w[:5], *map(q, w[5:]), tag, len(e.crafts), tag, tag + "Outfits" if e.outfits else "nullptr", len(e.outfits), tag, tag, tag, len(x.rel), tag, len(x.names), tag, len(clips), len(d), len(d_fr), fnv(d), fnv(d_fr), q(e.model) if e.model else "nullptr"))
        report.append("%-11s %5d octets, %d fonctions, %d clips pretes" % (tag[1:], len(x.b), len(x.names), len(clips)))
    cpp += ["}  // namespace", "", "Enemy kEnemies[%d] = {" % len(ENEMIES + CS4)] + sheets + ["};", "size_t kEnemyCount = %d;" % len(ENEMIES), "", "const Enemy kCs4Enemies[] = {"] + sheets4 + ["};", "const size_t kCs4EnemyCount = sizeof(kCs4Enemies) / sizeof(kCs4Enemies[0]);", "", "}  // namespace enemies", ""]
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/enemies_data.cpp"); text = "\n".join(cpp)
    if sys.argv[1:] == ["verifie"]:
        same = os.path.exists(path) and open(path).read() == text; print("enemies_data.cpp", "a jour" if same else "PERIME"); return not same
    open(path, "w").write(text); print("\n".join(report)); print(len(text) // 1024, "Ko")

if __name__ == "__main__": sys.exit(main())
