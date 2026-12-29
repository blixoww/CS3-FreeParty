# Les ennemis jouables

Les 12 ennemis qui ont de vraies animations de combat dans CS3 sont dans le mod, groupe « Ennemis
(expérimental) » de la fenêtre F8. **Vérifiés hors du jeu seulement** : rien n'a encore été essayé en
combat. Méthode de CS2 : une fiche par ennemi, données ajoutées en mémoire, aucun fichier du jeu
modifié.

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
| 36 | Ines | chr037 | Briseur de casques, Pourfendeur de métal, Bouclier de l'Ordre, Exaltation | aucun |
| 37 | Ennea | chr039 | Flèche transperçante, Flèche angélique, Flèche de Méduse, Flèche accélération, Exaltation | aucun |
| 38 | Wallace | chr020 | Écharde de Southern, Grondement sombre, Fil tranché | aucun |
| 39 | Campanella | chr032 | Les Sept Sphères, Valse de cauchemar, It's show time! | aucun |

Les S-crafts coûtent 100 CP au minimum. Aucun des 12 n'a d'ordre de bravoure. Écartés : les attaques
combinées de Duvalie, Ines et Ennea, qui demandent la présence des autres.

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
  Ines, Ennea et Wallace n'ont qu'une vignette de 256 pixels : leurs grandes images sont floues.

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
  De meilleures images ne peuvent venir que de Cold Steel 4.

## À vérifier en jeu

0. Lancer le jeu sur une sauvegarde faite avec des ennemis dans l'équipe.

1. Le combat démarre, l'ennemi est bien dans l'équipe, son arme est en main (une seule fois).
2. Attaque, chaque craft (zone, caméra), S-craft, arts.
3. Victoire, montée de niveau, voix ; attaques de lien.
4. Terrain : marche, course, saut, attaque ; moto et cheval.
5. Menus : portraits, équipement, orbement ; sauvegarde puis rechargement.
6. Le même personnage en ennemi de l'histoire pendant qu'il est dans l'équipe.
7. L'équilibrage.

## Plus tard

Randy, Osborne, Vita et les autres n'ont pas d'animations de combat dans CS3 ; Cold Steel 4 en a
peut-être. Les 12 places libres (28 à 39) étant prises, il faudra aussi décider où les mettre.

## Images en pied et arrêt de course (29/12/2026)

- **Arrêt de course** : un membre joue un clip de freinage (`STOP_RUN` après la course, `STOP_DASH` après
  le sprint, `BTL_…` en garde) avant sa pose de repos. Les ennemis n'en avaient pas : ils empruntent
  celui du membre qui leur prête déjà ses gestes, joué par `AniWait` selon le registre 6.
- **Images en pied** : le jeu ne contient que des bustes des ennemis, et rien d'autre qu'une vignette pour
  Ines, Ennea et Wallace. Le mod prend donc, s'il existe, `bin/x64/CS3FreeParty-images/<Nom>.png` (carré,
  fond transparent, cadré par `tools/make_images.py`) pour le portrait du menu, et pour toutes les images
  d'Ines, Ennea et Wallace. Sans ce fichier, il fait comme avant. Une image remplacée est reprise au
  lancement suivant. La désinstallation ne touche pas à ce dossier.
- **Origine** : dessins de Falcom publiés sur les sites officiels japonais. Cold Steel IV
  (`falcom.co.jp/sen4`) : Rufus, Rutger, Shirley, McBurn, Arianrhod, Campanella, et Duvalie en tenue
  civile. Cold Steel III (`falcom.co.jp/sen3`) : Siegfried, Victor, Ines, Ennea, dont la citation imprimée
  a été effacée (retouche visible à la hanche de Victor). Wallace n'y est pas.
- Ces dessins appartiennent à Falcom : le dossier `images/` n'est pas versionné ni mis dans l'installateur.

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
