# Les personnages - Trails of Cold Steel III

| Dans le mod | Nombre | État |
|---|---|---|
| Équipe du jeu (section A) | 25 | essayés en jeu |
| Ennemis (section B) | 12 | essayés en jeu |
| Toval et Vita, qui ne sont pas des ennemis (section C) | 2 | essayés en jeu |
| Randy et Osborne (section C) | 2 | vérifiés hors du jeu, à essayer |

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
| 110 | Ines | chr037 | Helm Splitter, Heavy Divider, Shield of the Order | aucun (ajouté par le mod) | partielles | non |
| 111 | Ennea | chr039 | Piercing, Angel, Medusa et Accel Arrow | aucun (ajouté par le mod) | partielles | non |
| 100 | Wallace Bardias | chr020 | Flurry of Thorns, Dark Howl, Piercing Yell | aucun (ajouté par le mod) | non | non |
| 106 | Campanella | chr032 | Seven Spheres, Nightmare Shuffle, Exchange, It's Showtime! | aucun (ajouté par le mod) | non | non |

Duvalie, Ines et Ennea ont aussi des attaques combinées (Dual Attack, Delta Stream) qui supposent
les autres présentes : elles sont écartées.

Claire, Lechter, Sharon, Millium, Aurelia et Rean existent aussi en version ennemie, mais ils sont
déjà dans le groupe A.

## C. Toval, Vita, Randy et Osborne (4)

**Jouables avec le mod** (expérimental), si les fichiers de Cold Steel IV sont là. L'histoire de CS3 ne les fait jamais combattre
à pied : tout leur combat vient du 4. Dans la fenêtre F8, ils sont dans « Ennemis et alliés de l'histoire ».

| Id | Personnage | Crafts (noms français du mod) | S-craft | Ordre de bravoure |
|---|---|---|---|---|
| 40 | Osborne | Brasier d'obsidienne, Lame d'Atropos, Massacre maléfique, Souveraineté du conquérant, Hurlement démoniaque | Rugissement du lion noir | Fer et sang (8 tours, 5 points) |
| 41 | Randy | Tempête mortelle, Bourrasque écarlate, Cri de guerre | Berserker | Fier guerrier (6 tours, 3 points) |
| 42 | Toval | Double impact, Coup étourdissant, Rupture sphérique, Secours du bracelier | Tempête rebelle | Arts en spirale (4 tours, 5 points) |
| 43 | Vita | Danse des lames, Prison de glace, Invocation de Grianos, Voile d'azur | Aria des Abysses | Plumes d'azur (8 tours, 5 points) |

Le nom anglais est entre parenthèses quand il n'est pas le même. Les « Quartz de… » s'appellent « Joyau de… » dans les menus français du jeu.

| Personnage | Quartz maître | Secondaire | Quartz |
|---|---|---|---|
| Toval | Emblème (Emblem) | Virgo | Mental 3 (Mind 3), PE 3 (EP 3), Invocation 3 (Cast 3), Diminution PE 3 (EP Cut 3), Cloche tempête (Storm Bell), Ixion Volt SR, Miroir croissant R (Crescent Mirror R) |
| Vita | Magius | Pandora | Mental 3 (Mind 3), Quartz de Hyôshô (Hyoushou Gem), Quartz de Diabolos (Diabolos Gem), Quartz des cieux (Deus Gem), Esquive 3 (Evade 3), Cloche astrale (Astral Bell), Miroir lune SR (Crescent Mirror SR) |
| Randy | Regulus | Brigid | Attaque 3 (Attack 3), Coup fatal 3 (Strike 3), Quartz de Skanda (Skanda Gem), PV 3 (HP 3), Brûlure III (Burn III), Quartz de Rakan (Rakan Gem), Domination |
| Osborne | Sophia (se relève d'un K.O.) | Gungnir | Quartz de Mars (Mars Gem), Quartz d'Odin (Odin Gem), Quartz septuple (Sevenfold Gem), Quartz de Zeus (Zeus Gem), Quartz de Skanda (Skanda Gem), Tourbillon solaire (Solar Gyre), Domination |

| Personnage | Arme | Protection | Bottes | Tenue ajoutée |
|---|---|---|---|---|
| Toval | Matraque orbale (Stun Rod) | Protec. combat (Battle Guard) | Pic de combat (Battle Spike) | - |
| Vita | Éventail d'azur (Azure Fan) | Manteau violet (Viola Mantle) | Plume noble (Noble Feather) | - |
| Randy | Dévastatrice (Devastator) | Protec. combat (Battle Guard) | Pic de combat (Battle Spike) | Tenue d'entraînement (Training Outfit) |
| Osborne | Épée du Chancelier (Sword of the Chancellor) | Manteau marin (Navy Cross) | Bottes artisanales (Craft Boots) | Manteau blanc (White Mantle) * |

Protection et bottes : celles de la première venue. À partir du niveau 53, ce sont Blouson doré (Gold Jacket) et Cuir doré (Gold Leather), ou pour les femmes Toge argentée (Silver Robe) et Talons en argent (Silver Heel).

- **Crafts et S-crafts** : ceux du 4 (gestes, effets, voix, zones). Quelques puissances, états et coûts sont ajustés : Osborne y
  est un boss aux statistiques énormes, donc ses attaques sur toute la zone sont remontées ici et suivent sa force (Lame d'Atropos
  100 → 200, Souveraineté du conquérant 120 → 240, Rugissement du lion noir 400, le plus fort du mod). Cri de guerre ne coûte plus de PV, Danse des lames passe de 120 à 130 sans son bonus de critique.
- **Inventés pour le mod** : Secours du bracelier, Voile d'azur et l'ordre d'Osborne.
- **Caméra des S-crafts** : filmés dans le 4 par des trajectoires (`…_GS`, instruction `CE`) que le 3 ignore.
  `tools/cs4_camera.py` les relit et les refait avec la caméra du 3, plan par plan.
- **Images** : dessins du 4. Il n'a qu'un buste d'Osborne ; la grande image de son menu est le dessin du site officiel du 3,
  s'il est dans `bin/x64/CS3FreeParty-images` (la copie personnelle l'y met).
- **Gestes prêtés** par des membres de CS3 : la plupart des gestes de terrain (course, saut, coffres, moto, cheval), victoire et
  fuite d'Osborne (Lechter, Aurelia, Jusis).
- **Voix** : le 3 a déjà d'autres fichiers nommés `v28_s0…` et `v46_s0001`. Ceux du 4 sont donc ajoutés sous `_s5…`.

### Les fichiers de Cold Steel IV

`python3 -I tools/cs4_pack.py` lit les deux jeux et ajoute à CS3 785 fichiers (375 Mo), sans en remplacer un seul du jeu :
modèles, armes, animations, effets, 516 voix (anglais et japonais), portraits (aussi ceux de Siegfried, Victor, Duvalie, Ines et Ennea, et les bustes d'Arianrhod et Campanella)
et cinq tenues. Il en garde une copie dans le dossier `cs4` du projet, et `build.sh` en fait `dist/CS3FreeParty-perso` :
**l'installateur de ce dossier les pose sur n'importe quel PC, sans Cold Steel IV.**

- L'installateur vérifie que la copie est entière et la place libre, n'écrase aucun fichier qui n'est pas du mod, et la
  désinstallation les retire tous. `tools/cs4_pack.py retire` aussi.
- Au lancement, le mod vérifie que tous les fichiers de `bin/x64/CS3FreeParty-cs4/liste.txt` sont là et que les scripts sont
  ceux attendus. Sinon ces quatre personnages n'apparaissent pas, et le journal dit pourquoi. **Avant d'enlever ces fichiers,
  les retirer de l'équipe et sauvegarder.**
- Une version du mod qui change ces fiches demande de relancer l'outil, donc d'avoir Cold Steel IV ce jour-là.
- **Ces fichiers viennent de Cold Steel IV : ne jamais les versionner ni les distribuer.**

Modèles convertis par `tools/phyre.py`, scripts par `tools/cs4_script.py` ; `tests/check_cs4.py` relit le tout.

### À vérifier en jeu

- S-craft d'Osborne : il bloquait le jeu, un objet du 4 (`E_EFAO007`) n'avait pas été copié. Corrigé, à revoir en jeu.
- Randy et Osborne : arme en main, attaque, chaque craft, S-craft (plans de caméra, inclinaison), voix, portraits, tenues,
  victoire.
- L'installateur de la copie personnelle sous un vrai Windows (essayé sous Wine).

## D. Cas particuliers

| Id | Personnage | Ce qui existe | Verdict |
|---|---|---|---|
| 25 | Towa | données de personnage, orbement, ordre de bravoure (High Heavens) | soutien seulement, aucune animation de combat |
| 26 | Patrick | données de personnage, orbement, ordre de bravoure (Southern Cross) | soutien seulement, aucune animation de combat |
| 60 | Celine | fiche de membre (`chr60p`) ; aucune animation de combat | non en l'état |
| 63 | Orbal Gear III | fiche, attaque, 4 crafts, liens, victoire | robot de Tita ; possible seul, à titre d'expérience |
| 61, 62 | Airgetlam, Claiomh Solais | fiche, quelques animations | mechas de Millium et Altina, pas des membres |
| 200 | Jessica | fiche, 2 crafts (Cold Nail, Piercing Blitz), script commun `chrx01` | possible, secondaire |
| - | Jaegers et Hercules (`C_CHR382`, `384`, `386`, `388`, fusil ou épée) | attaque et 2 à 3 crafts chacun, script commun `chrx00` | possible, 8 modèles, secondaire |

## E. Sans animations de combat propres, à faire avec celles d'un autre

Xeno, Leonidas, Thomas, Roselia, Alberich, George, Cedric, Elise,
Alfin, Michael, Neithardt, Craig, Schmidt, Irina, Gwyn, Marquis Ballad, Marquis Hyarms, Regnitz,
Eugent, Priscilla.

Leur modèle existe, sans animations de combat complètes. Les fichiers de CS3 suffisent quand même :
tous les hommes partagent un jeu d'animations commun, toutes les femmes un autre, et le modèle et
le script d'animation sont deux réglages séparés. On peut donc leur donner le script d'un
personnage au style proche. L'arme tenue sera à régler au cas par cas.

Hors périmètre : monstres, chevaliers divins et Panzer Soldats (système de combat séparé).

## F. Les identifiants

Vérifié dans l'exécutable : les tableaux de personnages ont 48 places (0 à 47). Les ennemis, en
100 à 111, n'y entrent pas ; il leur faut un id d'équipe. **28 à 39 étaient libres** : 12 places pour
les 12 ennemis du groupe B. Le groupe E devra se partager ce qui reste, donc tous ne pourront pas
être présents en même temps.

40 à 47 portent des noms de test (« Test: Ennea », « Test: Olivier »...). `status_p` n'y a de fiche que pour 44 à
47, `CharData` que pour 40, 41, 46 et 47 : 42 et 43 n'ont ni l'une ni l'autre. Aucun usage
trouvé dans les scripts de l'histoire : **40 est pris par Osborne, 41 par Randy,
42 par Toval, 43 par Vita**. 47 sert
de carnet de marques au mod ; 44 à 46 restent à vérifier.

## G. Prochains candidats (relevé des paquets `C_CHR…_EV`)

Clips de combat trouvés dans les cinématiques, et arme attachée par leur propre script. Tout le reste (dégâts,
esquive, victoire, crafts) serait emprunté, ou repris de Cold Steel IV s'il l'a (à vérifier pour chacun).

| Personnage | Script | Clips de combat à lui | Arme |
|---|---|---|---|
| Patrick (id 26) | chr050 | garde, marche, course, 1 attaque | EQU097 |
| Roselia | chr067 | garde, incantation, arts | EQU095_C00 |
| Towa (id 25) | chr041 | garde, marche, course | EQU098 |
| Michael | chr040 | garde, marche, course | EQU078 |
| Thomas (id 27) | chr058 | incantation, arts | aucune |
| Xeno, Leonidas, Elise | chr074, 076, 043 | garde | EQU085, 086, 489 |
