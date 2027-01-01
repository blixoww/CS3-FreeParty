# Les 12 ennemis jouables

Les 12 ennemis qui ont de vraies animations de combat dans CS3 sont dans le mod et ont été essayés en jeu.
Leurs ordres de bravoure, leurs nouveaux quartz et leurs tenues n'ont été vérifiés que hors du jeu. Méthode de
CS2 : une fiche par ennemi, données ajoutées en mémoire, aucun fichier du jeu modifié.

Toval, Vita, Randy et Osborne ont leur partie dans [PERSONNAGES.md](PERSONNAGES.md), section C.
La méthode et les quartz décrits ici valent aussi pour eux.

| Id | Personnage | Script | Crafts (noms français du mod) | S-craft |
|---|---|---|---|---|
| 28 | Siegfried | chr028 | Explosion rapide, Balles némésis, Œil de Balor, Exaltation | Croix de la Rébellion |
| 29 | Victor | chr026 | Épée prompte, Vrille radiante, Lame du Phénix rad. | Lame Phénix radiante |
| 30 | Rufus | chr022 | Trancheur d'âme, Lame d'Arkh, Épée sacrée Ishnad, Exaltation | Agrios Calibur |
| 31 | Rutger | chr030 | Conducteur Laguna, Tempête explosive, Marteau de Thor, Rage de Titus | Briseur Gilgamesh |
| 32 | Shirley | chr031 | Querelle mortelle, Charge de flammes, Croix sanglante, Tempête mortelle, Pleurs d'ogre | Malédiction de Macha |
| 33 | Duvalie | chr035 | Lame de feu, Lame de glace, Lame de foudre, Lame d'ombre, Lame d'illusion, Exaltation | Calibur prismatique |
| 34 | McBurn | chr034 | Flammes du Jugement, Chiens de l'enfer, Surchauffe | Feux incandescents |
| 35 | Arianrhod | chr033 | Sturmlanze, Marteau Anglia, Sabre profond, Aura de la Sainte | Grande Croix sacrée |
| 36 | Ines | chr037 | Briseur de casques, Pourfendeur de métal, Bouclier de l'Ordre, Exaltation | Fracture du Titan (créé par le mod) |
| 37 | Ennea | chr039 | Flèche transperçante, Flèche angélique, Flèche de Méduse, Flèche accélération, Exaltation | Flèche d'Artémis (créé par le mod) |
| 38 | Wallace | chr020 | Écharde de Southern, Grondement sombre, Fil tranché | Maelström noir (créé par le mod) |
| 39 | Campanella | chr032 | Les Sept Sphères, Valse de cauchemar, It's show time! | Bouquet final du Bouffon (créé par le mod) |

Ines, Ennea, Wallace et Campanella n'ont de S-craft ni dans Cold Steel III ni dans Cold Steel IV : le mod leur en
compose un avec leurs propres gestes, voix et effets, suivis d'un effet d'art du jeu sur les cibles (`Spell(moves=…)`
dans `tools/enemy_anim.py`). Une sauvegarde où ils sont déjà là l'apprend au chargement.
Décor : l'effet d'aura du jeu à la place du fond noir. Leur image 2D traverse l'écran comme celle des membres (effet
`cicNNN_0`, son 35709), fabriquée par le mod (`MakeRushes` dans `src/portraits.cpp`) à partir du dessin en pied du 4 pour Ines
et Ennea, et d'un dessin agrandi pour Wallace. Campanella et les autres ont celle du jeu.

Les S-crafts coûtent 100 CP au minimum. Écartés : les attaques
combinées de Duvalie, Ines et Ennea, qui demandent la présence des autres.

## Niveau, crafts et menu du jeu

- **Niveau** : à sa première venue, un personnage reçoit celui de **Rean** (ou le meilleur de l'équipe si l'histoire
  n'a pas encore préparé Rean), jamais moins que le sien. Ensuite il gagne son EXP comme les autres.
  `RaiseLevel=0` dans `CS3FreeParty.ini` l'enlève.
- **Résistance** : les statistiques copiées sur un membre sont relevées à chaque niveau (`MIGHT` dans
  `tools/make_enemies.py`), selon la puissance du personnage dans l'histoire. Repères au niveau 56 : défense de 1020 à
  1185 pour l'équipe d'une partie finie, 1050 à 1150 pour eux, 1170 pour McBurn, 1315 pour Ines, 1365 pour Arianrhod. À
  partir du niveau 53, le kit contient les armures du dernier chapitre (420 et 520, 421 et 521 pour les femmes), et le
  quartz maître apporté monte au niveau que ceux de l'histoire ont alors. Les boss ne changent pas : ils ont leur propre table.
- **Crafts** : tous ceux de sa fiche. S'il en manque un (personnage venu avec une version plus ancienne du mod), il
  est appris tout seul, sans attendre un niveau.
- **Réserve** : ceux qui sont déjà venus une fois sont dans la « Reserve » des sous-menus (équipement, orbement,
  statut…) et des boutiques, avec leur équipement, leurs quartz et leurs crafts. L'écran de l'équipe, lui, ne montre
  que l'équipe. **25 visages au plus**, resserrés si l'écran est trop étroit : l'équipe, puis celle de l'histoire, puis les derniers que tu as joués.
  L'équipe se change avec F8. `MenuEveryone=0` l'enlève.

## Quartz, ordres de bravoure et tenues

Le quartz maître et les quartz suivent le style du personnage et sa puissance dans l'histoire. McBurn, comme
dans CS2-FreeParty, a un équipement volontairement démesuré : sept quartz parmi les plus rares du jeu.
Arianrhod le suit de près. Tout est donné à la première venue dans l'équipe. Un personnage déjà venu, mais qui
n'a aucun des sept quartz (versions d'avant), les reçoit une seule fois : la marque est dans la sauvegarde.
Les lui enlever n'en fait donc pas revenir d'autres. Les quartz changés dans une version suivante (`kBetterQuartz`) remplacent
les anciens une fois, seulement là où l'ancien est encore posé.

**Soins** : Vita, Campanella et Ennea ont un soin de zone (Souffle sacré), Toval ranime (Athélas), Siegfried, Rufus, Rutger, Ines
et Randy soignent une personne (Larmal). Les quartz maîtres d'Osborne (Bague du séraphin, 400 PE), de Wallace et de
Duvalie en apprennent aussi, et Victor a le Quartz de Sennin.

**Accessoires** : deux par personnage (`kAccessories`), chacun contre trois altérations. Le modèle suit le niveau : pendule, emblème à
partir de 35, pierre à partir de 53. Un personnage déjà venu reçoit son quartz de soin et ses accessoires une seule fois :
le quartz remplace celui de l'ancienne fiche s'il est encore posé, les accessoires ne vont que dans les places vides.

Le quartz maître secondaire arrive quand l'histoire a ouvert cet emplacement à Rean. Règles du jeu : seul son
premier pouvoir agit, et un même quartz maître n'est le secondaire que d'une personne. S'il est déjà pris, le mod en
choisit un autre parmi les 28 du jeu (`SecondQuartzOrder`) : d'abord les protections, puis ceux qui vont au style du
personnage, en commençant par ceux que le joueur possède. Un personnage ajouté par une version précédente et resté
sans secondaire en reçoit un, une seule fois. Les CP sont pleins à l'arrivée, comme les PV et les EP.

Le nom anglais est entre parenthèses quand il n'est pas le même. Les « Quartz de… » s'appellent « Joyau de… » dans les menus français du jeu.

| Personnage | Quartz maître | Secondaire | Quartz |
|---|---|---|---|
| Siegfried | Obscurité (Gloom) | Thor | Attaque 3 (Attack 3), Coup fatal 3 (Strike 3), Action 3, Précision 3 (Hit 3), Déplacement 3 (Move 3), Tourbillon ombre (Umbral Gyre), Larmal SR (Tearal SR) |
| Victor | Obéron | Chevalier | Attaque 3 (Attack 3), Coup fatal 3 (Strike 3), Quartz de Skanda (Skanda Gem), Précision 3 (Hit 3), Quartz d'Acala (Acala Gem), Rage, Quartz de Sennin (Sennin Gem) |
| Rufus | Beowulf | Dunamis | Attaque 3 (Attack 3), Quartz d'Odin (Odin Gem), Quartz de Skanda (Skanda Gem), Bouclier 3 (Shield 3), Esquive 3 (Evade 3), Larmal SR (Tearal SR), Tourbillon lunaire (Lunar Gyre) |
| Rutger | Minotaure (Minotauros) | Regulus | Quartz de Mars (Mars Gem), Destruction 3 (Break 3), Quartz de Rakan (Rakan Gem), Domination, Larmal SR (Tearal SR), Entrave 3 (Impede 3), Quartz de Skanda (Skanda Gem) |
| Shirley | Chevalier | Scorpio | Attaque 3 (Attack 3), Coup fatal 3 (Strike 3), Suzaku, PV 3 (HP 3), Déplacement 3 (Move 3), Fortifiant (Invigorate), Action 3 |
| Duvalie | Sirius | Tempête (Tempest) | Esquive 3 (Evade 3), Quartz de Skanda (Skanda Gem), Déplacement 3 (Move 3), Attaque 3 (Attack 3), Précision 3 (Hit 3), Rage, Coup fatal 3 (Strike 3) |
| McBurn | Pandora | Beowulf | Quartz de Fenrir (Fenrir Gem), Quartz d'Odin (Odin Gem), Quartz de Vulcain (Vulcan Gem), Quartz de Diabolos (Diabolos Gem), Quartz d'Hadès (Hades Gem), Cloche du bûcher (Pyre Bell), Quartz des cieux (Deus Gem) |
| Arianrhod | Gungnir | Minotaure (Minotauros) | Quartz de Mars (Mars Gem), Quartz d'Acala (Acala Gem), Quartz septuple (Sevenfold Gem), Quartz de Zeus (Zeus Gem), Quartz de Skanda (Skanda Gem), Tourbillon solaire (Solar Gyre), Domination |
| Ines | Aegis | Gardien (Keeper) | Défense 3, Larmal SR (Tearal SR), Quartz de Rakan (Rakan Gem), Attaque 3 (Attack 3), Bouclier 3 (Shield 3), Bouclier impénétrable (Impenetrable Shield), Entrave 3 (Impede 3) |
| Ennea | Katze | Zéphyr | Précision 3 (Hit 3), Mental 3 (Mind 3), Attaque 3 (Attack 3), Action 3, Lame pétrifi. III (Petrify III), Diminution PE 3 (EP Cut 3), Souffle sacré SR (Holy Breath SR) |
| Wallace | Tempête (Tempest) | Skuld | Attaque 3 (Attack 3), Coup fatal 3 (Strike 3), Action 3, PV 3 (HP 3), Esquive 3 (Evade 3), Destruction 3 (Break 3), Entrave 3 (Impede 3) |
| Campanella | Kaléido | Titania | Mental 3 (Mind 3), Cloche astrale (Astral Bell), Quartz de Diabolos (Diabolos Gem), Diminution PE 3 (EP Cut 3), Esquive 3 (Evade 3), Loup Albion SR (Albion Wolf SR), Souffle sacré SR (Holy Breath SR) |

| Personnage | Arme | Protection | Bottes | Tenue ajoutée |
|---|---|---|---|---|
| Siegfried | Jumeaux d'azur (Azure Twins) | Protec. combat (Battle Guard) | Pic de combat (Battle Spike) | Manteau de voyage (Traveler's Coat) * |
| Victor | Gàlazarus (Ganlazarus) | Manteau marin (Navy Cross) | Bottes artisanales (Craft Boots) | Tenue de voyage (Traveler's Outfit) |
| Rufus | Ishnad (Isnard) | Manteau marin (Navy Cross) | Bottes artisanales (Craft Boots) | Manteau blanc (White Coat) * |
| Rutger | Bardiche | Protec. combat (Battle Guard) | Pic de combat (Battle Spike) | Tenue décontractée (Casual Outfit) |
| Shirley | Testa-Rossa (Testa Rossa) | Manteau Blitz (Blitz Coat) | Bottes d'accél. (Accel Boots) | Tenue habillée (Dress Uniform) * |
| Duvalie | Lame véloce (Swift Blade) | Manteau violet (Viola Mantle) | Plume noble (Noble Feather) | Tenue de ville (Casual Outfit) * |
| McBurn | Flammes démoniaques (Demon Flames) | Protec. combat (Battle Guard) | Pic de combat (Battle Spike) | Forme démoniaque (Demonic Form) |
| Arianrhod | Lance de la Sainte (Lance of the Saint) | Manteau violet (Viola Mantle) | Plume noble (Noble Feather) | Heaume de la Dame de fer (Helm of the Steel Maiden) |
| Ines | Hallebarde inflexible (Stalwart Halberd) | Manteau violet (Viola Mantle) | Plume noble (Noble Feather) | - |
| Ennea | Arc enchanté (Bow of Magic) | Manteau violet (Viola Mantle) | Plume noble (Noble Feather) | - |
| Wallace | Tourbillon noir (Black Whirlwind) | Manteau marin (Navy Cross) | Bottes artisanales (Craft Boots) | Uniforme brûlé (Burnt Uniform) |
| Campanella | Clochette du Bouffon (Fool's Bell) | Toge ancienne (Elder Robe) | Lune Strega (Nomad Boots) | Uniforme de contrôleur (Conductor's Uniform) |

| Personnages | Accessoires à partir du niveau 53 |
|---|---|
| Siegfried, Randy | Rouge passion (Passionate Rouge), Ombre abyssale (Abyss Shadow) |
| Victor, Duvalie, Ennea | Ocre profond (Deep Ocher), Rouge passion (Passionate Rouge) |
| Rufus | Conifère (Evergreen), Ombre abyssale (Abyss Shadow) |
| Rutger, Shirley | Rouge passion (Passionate Rouge), Conifère (Evergreen) |
| McBurn, Arianrhod, Osborne | Ocre profond (Deep Ocher), Conifère (Evergreen) |
| Ines, Wallace, Campanella, Vita | Ocre profond (Deep Ocher), Ombre abyssale (Abyss Shadow) |
| Toval | Ocre profond (Deep Ocher), Bleu silence (Still Blue) |

Protection et bottes : celles de la première venue. À partir du niveau 53, ce sont Blouson doré (Gold Jacket) et Cuir doré (Gold Leather), ou pour les femmes Toge argentée (Silver Robe) et Talons en argent (Silver Heel).

| Personnage | Ordre de bravoure |
|---|---|
| Siegfried | Destin d'azur (6 tours, 3 points) |
| Victor | Avant-garde radieuse (8 tours, 4 points) |
| Rufus | Échec et mat (8 tours, 3 points) |
| Rutger | Marche du Dieu de la guerre (8 tours, 4 points) |
| Shirley | Festin sanglant (4 tours, 3 points) |
| Duvalie | Formation véloce (4 tours, 3 points) |
| McBurn | Seigneur des Flammes (8 tours, 5 points) |
| Arianrhod | Égide de la Sainte (10 tours, 5 points) |
| Ines | Rempart d'acier (10 tours, 2 points) |
| Ennea | Volée envoûtante (6 tours, 3 points) |
| Wallace | Bourrasque noire (6 tours, 2 points) |
| Campanella | La Grande Illusion (4 tours, 3 points) |

Les ordres et les tenues arrivent tout seuls ; les tenues se mettent dans le menu Costumes du jeu. Ce sont des
modèles que l'histoire utilise. `*` : tenue de Cold Steel IV, donnée seulement si les fichiers du 4 sont installés ;
sans eux, une sauvegarde où elle est portée montre la tenue normale. Ines et Ennea n'en ont pas.
Écartés : les modèles de scène (serviette, maillot de bain, Arianrhod transpercée, l'uniforme vide de Campanella, la deuxième de Victor, identique à la normale).
Duvalie et Wallace partagent le quartz maître de Kurt et de Gaius, donc aussi son niveau.

## Comment c'est fait

- **Fiches** : `tools/make_enemies.py` (textes, puissances, effets, arme, équipement de départ,
  membre qui sert de modèle). Il écrit `src/enemies_data.cpp` ; `verifie` contrôle qu'il est à jour.
- **Tables** : `src/tables.cpp` ajoute nom, statistiques, orbement, liens, crafts et arme en mémoire,
  et recommence si le jeu recharge ses tables. Formats : [NOTES-RE.fr.md](NOTES-RE.fr.md).
- **Animations** : `tools/enemy_anim.py` écrit les fonctions que leur script n'a pas (victoire, course,
  attaque de terrain, objets, liens, moto…), avec les animations d'un membre de même gabarit.
  `src/aniscript.cpp` les ajoute quand le jeu charge le script, pour l'ennemi joué seulement : le
  boss de l'histoire garde le sien.
- **Portraits** : `src/portraits.cpp` les compose depuis les illustrations du jeu, sur le PC du joueur.
  Ines, Ennea et Wallace n'ont qu'une vignette de 256 pixels : sans image fournie, leurs grandes images sont floues.

Si un script ou une table n'est pas comme prévu, les ennemis ne sont pas proposés à l'équipe et le
journal dit pourquoi.

## Premier essai en jeu (29/12/2026)

Les ennemis apparaissent et se jouent, avec des défauts corrigés depuis, à revoir en jeu :

- ni arme ni animations de combat, combat bloqué au premier coup : le script avait tourné pendant
  qu'un menu montrait des personnages, donc sur la copie du menu. Le mod attend la fermeture du menu,
  et `RepairEnemyActors` contrôle chaque ennemi de la carte et recharge ce qui manque ;
- course saccadée : ils gardent leur propre foulée, seule la vitesse change ;
- visages d'un autre personnage dans le menu des quartz maîtres (Lechter pour Siegfried, Agate pour
  Rutger) : ils ont leurs icônes ;
- portraits de menu trop gros : même place et même taille de tête que ceux des membres. Les dessins
  s'arrêtent à la taille : le bas du corps est vide.

## Deuxième essai (29/12/2026)

Le combat ne se bloque plus. Corrigé ensuite, à revoir en jeu :

- course sur place après l'arrêt, arme invisible sur le terrain et en combat : les appels de fonctions
  ajoutés portaient le code 17 au lieu de 11, et le jeu les ignorait sans rien dire.
  `tests/check_scripts.py` refuse maintenant tout code que les scripts du jeu n'emploient jamais ;
- plantage en plein combat : le jeu tire un membre au sort pour une réplique (`t_active`) et lit
  l'adresse 0 s'il n'en a pas. `ChatterHook` ne laisse au tirage que ceux qui en ont une ;
- emplacements de quartz fermés : `OpenQuartzSlots` ouvre les 7, et celui du second quartz maître si
  Rean l'a ;
- portraits coupés au-dessus du panneau du nom : un peu agrandis et descendus, ils finissent derrière.

## Plantage au lancement (29/12/2026)

Le jeu reprend la dernière sauvegarde dès son lancement. Avec des ennemis dans l'équipe, il affichait leurs
visages avant le premier passage du mod, donc sans leurs fiches. `StartMapHook` les ajoute maintenant au
début de chaque chargement de carte (`0x1402C5D70`). Sans le mod, une telle sauvegarde ne se charge pas.

## Troisième essai (29/12/2026) : attaque de Shirley, combat bloqué

- **Shirley ne bougeait pas en frappant** : son attaque jouait `BTL_ATTACKb`, la prise d'élan (la
  tronçonneuse tourne, le corps presque pas). Le coup est dans `BTL_ATTACKa`, à partir de 8,5 s. Les onze
  autres bougent bien ; l'effet de McBurn partait trop tard.
- Les poses de victoire et de niveau suivent l'enchaînement du modèle qui les prête (`WIN` et `LEVEL` dans
  `tools/enemy_anim.py`) : sinon Siegfried, Victor, Rutger et McBurn restaient figés deux secondes.
- `tests/check_motion.py` mesure le mouvement contenu dans les clips : clip présent, attaque qui bouge au
  moment du coup. Le nom d'un clip est dans `asset_D3D11.xml` du paquet, pas toujours dans le nom du fichier.
- **« Designated character that does not exist »** : au lancement, la première carte se chargeait avant le
  premier passage du mod, donc sans l'équipe de l'histoire. Un dialogue réclamait ensuite Kurt, Juna et
  Altina, absents de la carte. `BeforeMap` les ajoute maintenant avant chaque chargement.
- **Portraits** : CS3 n'a aucun dessin d'Ennea, Ines et Wallace, seulement une vignette de 256 pixels faite
  avec le modèle 3D (vérifié : cartes, carnet, illustrations d'événement). Les autres n'y sont qu'en buste.
  Cold Steel IV en a de meilleures : `tools/cs4_pack.py` les reprend (voir « Images »).

## À vérifier en jeu

- Ordres de bravoure : menu, effet affiché, nombre de tours.
- Tenues : menu Costumes, retour à la tenue normale, sauvegarde ; les quatre de Cold Steel IV en combat (armes, tissus).
- Réserve des sous-menus et des boutiques : visages, modèle, équipement, orbement ; écran de l'équipe sans eux.
- Images refaites le 30/12/2026 : menus (statut, orbement), combat, S-crafts ; petite icône de combat d'Osborne et des tenues.
- Orbement des personnages ajoutés : lignes visibles, sept quartz, deux quartz maîtres.

0. Lancer le jeu sur une sauvegarde faite avec des ennemis dans l'équipe.

1. Le combat démarre, l'ennemi est bien dans l'équipe, son arme est en main (une seule fois).
2. Attaque, chaque craft (zone, caméra), S-craft, arts.
3. Victoire, montée de niveau, voix ; attaques de lien.
4. Terrain : marche, course, saut, attaque ; moto et cheval.
5. Menus : portraits, équipement, orbement ; sauvegarde puis rechargement.
6. Le même personnage en ennemi de l'histoire pendant qu'il est dans l'équipe.
7. L'équilibrage.

## Images (30/12/2026)

Même aspect que les membres partout : même place et même taille de tête, même netteté, pas d'ombre portée, nom en cursive.

| Personnage | Image en pied (menus) | Visages et bustes | S-craft |
|---|---|---|---|
| Siegfried, Duvalie | Cold Steel IV | Cold Steel IV | Cold Steel III |
| Victor | Cold Steel IV | Cold Steel IV | Cold Steel III |
| Ines, Ennea | Cold Steel IV | Cold Steel IV | dessin en pied du 4 |
| Toval, Vita, Randy | Cold Steel IV | Cold Steel IV | Cold Steel IV |
| Osborne | site du 3, agrandie | Cold Steel IV | Cold Steel IV |
| Arianrhod, Campanella | site du 4, agrandie | Cold Steel IV | Cold Steel III |
| Rufus, Rutger, Shirley, McBurn | site du 4, agrandie | Cold Steel III | Cold Steel III |
| Wallace | Trails into Reverie, agrandie | la même | la même |

- « Agrandie » : aucun des deux jeux n'a ce dessin. Ceux des sites ont une tête de 100 pixels, le jeu en demande 285 : ils
  étaient trois fois plus flous que ceux des membres. Ils sont agrandis quatre fois par Real-ESRGAN (`x4plus-anime`), puis cadrés
  par `tools/make_images.py`, qui écrit aussi les noms (`Nom-<Nom>.png`, police libre Parisienne).
- Petite icône de combat (`I_BTLSC`) : demandée pour chaque modèle, tenues comprises. Neuf manquaient, `tests/check_cs4.py` les contrôle.

## Images en pied et arrêt de course (29/12/2026)

- **Arrêt de course** : un membre joue un clip de freinage (`STOP_RUN` après la course, `STOP_DASH` après
  le sprint, `BTL_…` en garde) avant sa pose de repos. Les ennemis n'en avaient pas : ils empruntent
  celui du membre qui leur prête déjà ses gestes, joué par `AniWait` selon le registre 6.
- **Images en pied** : le jeu ne contient que des bustes des ennemis, et rien d'autre qu'une vignette pour
  Ines, Ennea et Wallace. Le mod prend donc, s'il existe, `bin/x64/CS3FreeParty-images/<Nom>.png` (carré,
  fond transparent, cadré par `tools/make_images.py`) pour les images en pied, et pour toutes les images
  de Wallace. Sans ce fichier, il fait comme avant. Une image remplacée est reprise au
  lancement suivant. L'installateur y met celles du dossier `images` sans remplacer celles qui y sont ; la désinstallation
  n'enlève que celles-là, si elles n'ont pas changé.
- **Origine** : dessins de Falcom publiés sur les sites officiels japonais. Cold Steel IV
  (`falcom.co.jp/sen4`) : Rufus, Rutger, Shirley, McBurn, Arianrhod, Campanella. Cold Steel III (`falcom.co.jp/sen3`) : Osborne. Wallace n'y est pas : son dessin
  vient de Trails into Reverie, par une copie déjà détourée (Pinterest, falcom.wiki) de 356 x 748 pixels,
  liseré blanc retiré, agrandie quatre fois avec Real-ESRGAN (`x4plus-anime`).
- Ces dessins appartiennent à Falcom. Ils sont dans le dossier `images/`, que l'installateur contient.

## Déplacement en combat, coups, objets (29/12/2026)

- **Déplacement en combat** : la marche commune (`btlcom.AniBtlMove`) joue `BTL_DASH` pour un membre de
  l'équipe, clip que dix des douze ennemis n'ont pas. Le mod envoie leurs appels à `AniBtlPace`, qui joue
  leur propre `BTL_MOVE`. Leurs attaques spéciales qui s'approchent de la cible sont corrigées aussi.
- **Attaque de terrain sans coup** : ce qui assomme un monstre ou casse une caisse est un élément
  « hit » de l'effet visuel. Huit ennemis n'en ont pas, et celui de Rufus est éteint. Leur attaque lance
  maintenant en plus `atk951_0.eff`, un effet du jeu qui ne contient presque que cela. Deux graphies de son
  nom donnent deux copies privées, réglées en mémoire (`src/hiteffect.cpp`) : normale et chargée. Les
  tireurs (Siegfried, McBurn, Campanella) en posent trois, jusqu'à 6,5 m.
- **Fonctions ajoutées** : `AniEv...` (marche, course, saut, objet, victoire, cheval...), mini-jeux, pluie.
- **Coffres et autres objets** : cause trouvée grâce au journal de l'essai avec Shirley. Le mod rendait la
  main à Rean au début de tout événement qu'il prenait pour une scène. Or se servir d'un objet (coffre,
  interrupteur, échelle...) est un événement de type 20 : Rean n'étant pas devant le coffre, il restait
  fermé. Le personnage garde maintenant la main (types 20 et 21). La pêche reste au personnage de
  l'histoire, ainsi que les vraies scènes, même lancées par un interrupteur.
- **À-coup à l'arrêt de la course** : le freinage emprunté finit dans la pose de repos du membre qui le
  prête, à 9 à 29 degrés de celle de l'ennemi en moyenne (0 pour un membre). Le personnage glisse
  maintenant vers sa propre pose après 0,25 s de freinage, en 0,5 s. Même chose en garde. Au premier essai
  ce fondu n'avait pas lieu : `AniWait` et `AniWalk` rejoignaient la fonction d'origine par `04`, qui efface
  la durée du fondu. Elles l'appellent maintenant (`02`), et `check_scripts.py` refuse l'ancien enchaînement.
- Campanella flotte en permanence quand il s'agit du personnage du joueur : seuls ses clips de combat
  flottent, ils remplacent donc attente, marche et course (registre 20, `FlyEnemies`). Dans les scènes de
  l'histoire, ses poses au sol sont gardées.
- Tireurs (Siegfried, McBurn, Ennea, Campanella) : l'attaque de terrain tourne vers le monstre le plus proche,
  à moins de 8 m et 60° (`FaceTarget`). L'éclat de Campanella partait dans l'axe de la main : il est placé
  devant le corps, comme le coup.

Vérifié hors du jeu seulement ; à essayer : un déplacement en combat, un coup sur un monstre, une caisse,
un coffre, une borne de soin, un arrêt de course.
