# Personnages potentiellement jouables - Trails of Cold Steel III

Relevé le 29/12/2026 dans les fichiers du jeu (Steam, build 16668702) : `data/text/dat_en/*.tbl`,
`data/scripts/ani/dat_en`, `data/scripts/battle/dat_en` et l'index de `assets.pka`.
C'est une lecture des **données** : rien n'a encore été essayé en jeu.
Lecteurs utilisés : `tools/tbl.py`, `tools/ani.py`, `tools/pka.py`.

## A. Données d'équipe complètes (25)

Fiche de combat, orbement, liens, crafts, armes, portraits, animations de combat et attaque de
terrain : tout existe déjà. Il « suffit » de les mettre dans l'équipe.

| Id | Personnage | Script | | Id | Personnage | Script |
|---|---|---|---|---|---|---|
| 0 | Rean | chr000 | | 13 | Musse | chr013 |
| 1 | Alisa | chr001 | | 14 | Ash | chr012 |
| 2 | Elliot | chr002 | | 15 | Sara | chr017 |
| 3 | Laura | chr003 | | 16 | Aurelia | chr021 |
| 4 | Machias | chr004 | | 17 | Agate | chr016 |
| 5 | Emma | chr005 | | 18 | Angelica | chr019 |
| 6 | Jusis | chr006 | | 19 | Olivier | chr018 |
| 7 | Fie | chr007 | | 20 | Tita | chr027 |
| 8 | Gaius | chr008 | | 21 | Tio | chr029 |
| 9 | Millium | chr009 | | 22 | Sharon | chr025 |
| 10 | Juna | chr011 | | 23 | Claire | chr023 |
| 11 | Kurt | chr010 | | 24 | Lechter | chr024 |
| 12 | Altina | chr015 | | | | |

Tita et Tio n'ont pas de S-craft : ni dans `t_magic`, ni dans leur script d'animation.

## B. Ennemis avec de vraies animations de combat (12)

**Jouables avec le mod** (expérimental) : [PERSONNAGES-ENNEMIS.md](PERSONNAGES-ENNEMIS.md).

Attaque, crafts, arts, dégâts et mort existent. Il manque dans le jeu à **tous** : fiche de membre,
orbement, table de liens, arme, crafts d'équipe (`t_magic`), portraits de menu, pose de victoire,
attaque de terrain, ordre de bravoure.

| Id | Personnage | Script | Crafts | S-craft | Anim. de lien | Cut-ins |
|---|---|---|---|---|---|---|
| 103 | Siegfried | chr028 | Quick Burst, Nemesis Bullet, Eye of Balor, Enhanced | Cross Rebellion | oui | oui |
| 102 | Victor Arseid | chr026 | Radiant Cleaver, Radiant Spin, True Radiant Wings | Radiant Phoenix Slash | oui | oui |
| 101 | Rufus | chr022 | Soul Slicer, Arc Blade, Holy Sword Ishnard, Chevalier Call, Enhanced | Agrios Caliber | oui | oui |
| 104 | Rutger | chr030 | Ragna Driver, Blast Storm, Mjolnir, Titus Rage | Gilgamesh Breaker | oui | oui |
| 105 | Shirley | chr031 | Murder Strafe, Flame Charge, Bloody Cross, Deadly Storm, Ogre Cry | Macha's Curse | oui | oui |
| 109 | Duvalie | chr035 | Flame / Ice / Lightning / Shadow / Illusory Brand, Radiant Star Formation | Prism Calibur | non | non |
| 107 | McBurn (2 formes) | chr034 | Flames of Judgment, Hellhounds, Overheat | Incandescent Hellfire | non | non |
| 108 | Arianrhod (avec ou sans casque) | chr033 | Sturm Lanzer, Anglican Hammer, Ultimate Saber, Saint's Aura | Holy Grand Cross | non | non |
| 110 | Ines | chr037 | Helm Splitter, Heavy Divider, Shield of the Order | aucun | partielles | non |
| 111 | Ennea | chr039 | Piercing, Angel, Medusa et Accel Arrow | aucun | partielles | non |
| 100 | Wallace Bardias | chr020 | Flurry of Thorns, Dark Howl, Piercing Yell | aucun | non | non |
| 106 | Campanella | chr032 | Seven Spheres, Nightmare Shuffle, Exchange, It's Showtime! | aucun | non | non |

Duvalie, Ines et Ennea ont aussi des attaques combinées (Dual Attack, Delta Stream) qui supposent
les autres présentes : à écarter au début.

Claire, Lechter, Sharon, Millium, Aurelia et Rean existent aussi en version ennemie, mais ils sont
déjà dans le groupe A.

## C. Cas particuliers

| Id | Personnage | Ce qui existe | Verdict |
|---|---|---|---|
| 121 | Randy | fiche de membre, cut-ins ; aucune animation de combat à pied | animations à emprunter |
| 25 | Towa | données de personnage, orbement, ordre de bravoure (High Heavens) | soutien seulement, aucune animation de combat |
| 26 | Patrick | données de personnage, orbement, ordre de bravoure (Southern Cross) | soutien seulement, aucune animation de combat |
| 60 | Celine | fiche de membre (`chr60p`) ; aucune animation de combat | non en l'état |
| 63 | Orbal Gear III | fiche, attaque, 4 crafts, liens, victoire | robot de Tita ; possible seul, à titre d'expérience |
| 61, 62 | Airgetlam, Claiomh Solais | fiche, quelques animations | mechas de Millium et Altina, pas des membres |
| 200 | Jessica | fiche, 2 crafts (Cold Nail, Piercing Blitz), script commun `chrx01` | possible, secondaire |
| - | Jaegers et Hercules (`C_CHR382`, `384`, `386`, `388`, fusil ou épée) | attaque et 2 à 3 crafts chacun, script commun `chrx00` | possible, 8 modèles, secondaire |

## D. Sans animations de combat propres, à faire avec celles d'un autre

Xeno, Leonidas, Randy, Vita, Toval, Thomas, Roselia, Osborne, Alberich, George, Cedric, Elise,
Alfin, Michael, Neithardt, Craig, Schmidt, Irina, Gwyn, Marquis Ballad, Marquis Hyarms, Regnitz,
Eugent, Priscilla.

Leur modèle existe, sans animations de combat complètes. Les fichiers de CS3 suffisent quand même :
tous les hommes partagent un jeu d'animations commun, toutes les femmes un autre, et le modèle et
le script d'animation sont deux réglages séparés. On peut donc leur donner le script d'un
personnage au style proche. L'arme tenue sera à régler au cas par cas. Pas encore essayé en jeu.

Hors périmètre : monstres, chevaliers divins et Panzer Soldats (système de combat séparé).

## E. Les identifiants

Vérifié dans l'exécutable : les tableaux de personnages ont 48 places (0 à 47). Les ennemis, en
100 à 111, n'y entrent pas ; il leur faut un id d'équipe. **28 à 39 sont libres** : 12 places pour
les 12 ennemis du groupe B. Le groupe D devra se partager ce qui reste, donc tous ne pourront pas
être présents en même temps.
