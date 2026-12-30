# Les personnages - Trails of Cold Steel III

| Dans le mod | Nombre | État |
|---|---|---|
| Équipe du jeu (section A) | 25 | essayés en jeu |
| Ennemis (section B) | 12 | essayés en jeu |
| Toval et Vita, qui ne sont pas des ennemis (section C) | 2 | vérifiés hors du jeu, à essayer |

Les sections D à G disent ce qui reste possible.

Relevé le 29/12/2026 dans les fichiers du jeu (Steam, build 16668702) : `data/text/dat_en/*.tbl`,
`data/scripts/ani/dat_en`, `data/scripts/battle/dat_en` et l'index de `assets.pka`.
Lecteurs utilisés : `tools/tbl.py`, `tools/ani.py`, `tools/pka.py`.

## A. Données d'équipe complètes (25)

Fiche de combat, orbement, liens, crafts, armes, portraits, animations de combat et attaque de
terrain : tout existe déjà, le mod n'a qu'à les mettre dans l'équipe.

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

**Jouables avec le mod** (expérimental), détail dans [PERSONNAGES-ENNEMIS.md](PERSONNAGES-ENNEMIS.md).

Attaque, crafts, arts, dégâts et mort existent. Il manque dans le jeu à **tous** : fiche de membre,
orbement, table de liens, arme, crafts d'équipe (`t_magic`), portraits de menu, pose de victoire,
attaque de terrain, ordre de bravoure. Le mod les ajoute. Les identifiants du tableau sont ceux du jeu ; dans
l'équipe, ces personnages portent les numéros 28 à 39.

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
les autres présentes : elles sont écartées.

Claire, Lechter, Sharon, Millium, Aurelia et Rean existent aussi en version ennemie, mais ils sont
déjà dans le groupe A.

## C. Toval et Vita (2)

**Jouables avec le mod** (expérimental). Ce ne sont pas des ennemis : l'histoire de CS3 ne les fait ni affronter, ni
combattre dans l'équipe. Dans la fenêtre F8, ils sont dans le groupe « Ennemis et alliés de l'histoire ».

| Id | Personnage | Version | Crafts (noms français du mod) | S-craft | Ordre de bravoure |
|---|---|---|---|---|---|
| 42 | Toval | avec Cold Steel IV | Double impact, Coup étourdissant, Rupture sphérique, Secours du bracelier | Tempête rebelle | Arts en spirale (4 tours, 5 points) |
| 42 | Toval | sans | Coup de matraque, Cercle de foudre, Arts zéro, Secours du bracelier | Volt zéro | Impulsion zéro (5 tours, 3 points) |
| 43 | Vita | avec Cold Steel IV | Danse des lames, Prison de glace, Invocation de Grianos, Voile d'azur | Aria des Abysses | Plumes d'azur (8 tours, 5 points) |
| 43 | Vita | sans | Danse des lames, Prison de glace, Mizutori Kagura | Aria des Abysses | Art occulte : Paon bleu (8 tours, 4 points) |

| Personnage | Quartz maître | Secondaire | Quartz |
|---|---|---|---|
| Toval | Emblème | Virgo | Mental 3, PE 3, Invocation 3, Diminution PE 3, Mental 2, Diminution PE 2, Miroir croissant R |
| Vita | Magius | Pandora | Mental 3, PE 3, Invocation 3, Diminution PE 3, Esquive 3, Loup Albion R, Miroir croissant R |

### Avec Cold Steel IV

Celui qui possède aussi Cold Steel IV lance `python3 -I tools/cs4_pack.py` une fois. L'outil lit les deux jeux
et ajoute à CS3 377 fichiers (162 Mo), sans en remplacer un seul du jeu :

- les modèles, armes et animations de combat de Toval et de Vita, et Grianos pour le craft de Vita ;
- leurs crafts, S-crafts et effets, avec les coûts, zones et puissances du 4 (seule Danse des lames passe de 120 à 130, sans son bonus de critique),
  et leurs ordres de bravoure ;
- leurs voix de combat, en anglais et en japonais (254 fichiers) ;
- les portraits du 4 pour Toval, Vita, Siegfried, Duvalie, Ines et Ennea.

Au lancement, le mod vérifie que tous les fichiers de `bin/x64/CS3FreeParty-cs4/liste.txt` sont là et que les
scripts sont ceux attendus ; sinon il garde la version sans Cold Steel IV. Le journal le dit.
`tools/cs4_pack.py retire` enlève tout, la désinstallation aussi. Une mise à jour du mod qui change ces fiches
demande de relancer l'outil. **Ces fichiers viennent de Cold Steel IV : ne jamais les versionner ni les distribuer.**

Encore empruntés à des membres de CS3 : la plupart des gestes de terrain (course, saut, moto, cheval). Inventés
pour le mod : Secours du bracelier et Voile d'azur. Modèles convertis par `tools/phyre.py`, scripts par
`tools/cs4_script.py` ; `tests/check_cs4.py` relit le tout.

### Sans Cold Steel IV

L'histoire ne les fait jamais combattre : leurs scripts n'ont que la garde, l'incantation et les arts (plus la
marche et la course en garde pour Toval).

- **Fonctions de combat** : écrites par `story_battle` dans `tools/enemy_anim.py` (attaque, coups reçus, K.O.,
  crafts). Les gestes manquants viennent de Lechter pour Toval et d'Emma pour Vita.
- **Crafts** : leur propre incantation, puis des effets que le jeu a déjà (arts, crafts de Sara). Ceux de Vita
  portent les noms de Cold Steel IV, sauf en français. Ceux de Toval sont inventés pour le mod.
- **Aucune voix en combat** : le jeu n'en a pas pour eux.
- **Portraits** : CS3 n'a qu'une photo de Toval et une silhouette pour Vita. Comme pour les ennemis, une image
  dans `bin/x64/CS3FreeParty-images` les remplace : dessins officiels du site de Cold Steel II (Toval, détouré
  par `tools/cut_toval.py`) et de Cold Steel IV (Vita), cadrés par `tools/make_images.py`.
- **Identifiants** 42 et 43 : deux noms de test des développeurs, remplacés en mémoire.

### À vérifier en jeu

- Pack de Cold Steel IV : modèles de Toval et Vita (textures, éventail et matraque en main, cheveux et tissus),
  chaque craft et ses effets, Grianos, voix, portraits du menu et du combat, scènes de l'histoire avec eux.
- Toval et Vita : entrée en combat, attaque, chaque craft, S-craft (caméra, décor noir), K.O., victoire.

## D. Cas particuliers

| Id | Personnage | Ce qui existe | Verdict |
|---|---|---|---|
| 121 | Randy | fiche de membre, cut-ins ; garde, marche, course et 2 attaques dans ses clips de cinématique | le plus simple, voir G |
| 25 | Towa | données de personnage, orbement, ordre de bravoure (High Heavens) | soutien seulement, aucune animation de combat |
| 26 | Patrick | données de personnage, orbement, ordre de bravoure (Southern Cross) | soutien seulement, aucune animation de combat |
| 60 | Celine | fiche de membre (`chr60p`) ; aucune animation de combat | non en l'état |
| 63 | Orbal Gear III | fiche, attaque, 4 crafts, liens, victoire | robot de Tita ; possible seul, à titre d'expérience |
| 61, 62 | Airgetlam, Claiomh Solais | fiche, quelques animations | mechas de Millium et Altina, pas des membres |
| 200 | Jessica | fiche, 2 crafts (Cold Nail, Piercing Blitz), script commun `chrx01` | possible, secondaire |
| - | Jaegers et Hercules (`C_CHR382`, `384`, `386`, `388`, fusil ou épée) | attaque et 2 à 3 crafts chacun, script commun `chrx00` | possible, 8 modèles, secondaire |

## E. Sans animations de combat propres, à faire avec celles d'un autre

Xeno, Leonidas, Randy, Thomas, Roselia, Osborne, Alberich, George, Cedric, Elise,
Alfin, Michael, Neithardt, Craig, Schmidt, Irina, Gwyn, Marquis Ballad, Marquis Hyarms, Regnitz,
Eugent, Priscilla.

Leur modèle existe, sans animations de combat complètes. Les fichiers de CS3 suffisent quand même :
tous les hommes partagent un jeu d'animations commun, toutes les femmes un autre, et le modèle et
le script d'animation sont deux réglages séparés. On peut donc leur donner le script d'un
personnage au style proche. L'arme tenue sera à régler au cas par cas. C'est ce qui a été fait pour
Toval et Vita sans Cold Steel IV.

Hors périmètre : monstres, chevaliers divins et Panzer Soldats (système de combat séparé).

## F. Les identifiants

Vérifié dans l'exécutable : les tableaux de personnages ont 48 places (0 à 47). Les ennemis, en
100 à 111, n'y entrent pas ; il leur faut un id d'équipe. **28 à 39 étaient libres** : 12 places pour
les 12 ennemis du groupe B. Le groupe E devra se partager ce qui reste, donc tous ne pourront pas
être présents en même temps.

40 à 47 portent des noms de test (« Test: Ennea », « Test: Olivier »...). `status_p` n'y a de fiche que pour 44 à
47, `CharData` que pour 40, 41, 46 et 47 : 42 et 43 n'ont ni l'une ni l'autre. Aucun usage
trouvé dans les scripts de l'histoire : **42 est pris par Toval, 43 par Vita**. Reste à vérifier 40, 41 et
44 à 47.

## G. Prochains candidats (relevé des paquets `C_CHR…_EV`)

Clips de combat trouvés dans les cinématiques, et arme attachée par leur propre script. Tout le reste (dégâts,
esquive, victoire, crafts) serait emprunté, ou repris de Cold Steel IV s'il l'a (à vérifier pour chacun).

| Personnage | Script | Clips de combat à lui | Arme |
|---|---|---|---|
| Randy | chr042 | garde, marche, course, 2 attaques | EQU088 |
| Patrick (id 26) | chr050 | garde, marche, course, 1 attaque | EQU097 |
| Roselia | chr067 | garde, incantation, arts | EQU095_C00 |
| Towa (id 25) | chr041 | garde, marche, course | EQU098 |
| Michael | chr040 | garde, marche, course | EQU078 |
| Thomas (id 27) | chr058 | incantation, arts | aucune |
| Xeno, Leonidas, Elise | chr074, 076, 043 | garde | EQU085, 086, 489 |
| Osborne | chr078 | aucun | aucune |
