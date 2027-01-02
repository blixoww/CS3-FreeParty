# Notes de rétro-ingénierie - ed8_3_PC.exe

Steam build 16668702, md5 `be89036e8ec0a1317f224c7b7e6770c2`, 64 bits, base `0x140000000`, sans
ASLR. Les décalages de données ci-dessous ont été relus dans le jeu lancé (`tools/live.py`, lecture
seule) et sont justes. Le reste vient de la **lecture** de l'exécutable et des scripts ; ce qui n'a pas été confirmé
en jeu est signalé. Adresses des fonctions utilisées : `src/addresses.h` (premiers octets vérifiés
au démarrage du mod et par `tests/check_exe.py`). Décalages : `src/game_internal.h`.

## Injection
L'exe importe `XINPUT9_1_0.dll` (XInputGetState, XInputSetState) : même principe que CS2, une DLL
du même nom dans `bin/x64`. Détournement par `FF 25 00000000 <adresse 64 bits>` (14 octets).

## Objet du jeu, G = [0x140C53290]
| Décalage | Contenu |
|---|---|
| `+0x1CE8` | terrain F (nul sans carte) |
| `+0x20D960/968/970/9B8/9D0/9D8/9F8` | tables objets (2 langues), magies, noms, chrdata, status, orbement |
| `+0x34E220`, `+0x34E230` | équipe et réserve : `{u32 nombre, u32 pas_à_moi, u16* données}` ; le jeu ne libère que si pas_à_moi = 0 |
| `+0x356628` | inventaire (`this` des fonctions d'équipement), sac en `+0x356630` |
| `+0x3566F0 + id*0x5C` | PV, PV max (u32), EP `+8`, EP max `+A`, CP `+C`, EXP `+34`, niveau `+38` |
| `+0x3596F0 + id*0x14` | équipement, 10 u16, vide = 9999 |
| `+0x359AB0 + id*0x10` | crafts connus |
| `+0x35A3B0 + id*0x12` | niveau des emplacements d'orbement |
| `+0x35AAD0 + id*0x12` | orbement : quartz maître, sous-maître, 7 quartz |
| `+0x35C4F8 + id*4` | drapeaux : `0x20000000` déjà venu, `0x01000000` suit seulement, `0x800/1000/2000` équipement verrouillé |

Tous ces tableaux ont **48 places** (ids 0 à 47). Libres : 28 à 39.
Réserve : après 4 membres actifs ; le jeu en admet 2 ou 3 selon `byte[G+0x2AED] & 0x10`. Le mod en
écrit 3 : effet avant que le jeu ne le permette, **à vérifier en jeu**.

## Terrain F
Modèles `+0xDD0` (nombre) et `+0xDD8` (liste) ; contrôlé `+0x39F48`, caméra `+0x39F50`, meneur
`+0x5A6A0`. Modèle : id `+0x7D8`, type `+0x7DC` (1 = créé pour l'équipe), script `+0xA50`.

Objet de combat `+0x5A778` : il existe **tout le temps** que la carte existe. C'est son champ `+0xC`
qui dit si un combat a lieu (0 = non, 1 à 11 = phases).

`0x1402CBD20` crée les modèles de l'équipe. Il **détruit et recrée** tout modèle d'un membre dont le
type n'est pas 1 : le mod n'ajoute donc jamais un personnage que la scène a déjà posé sur la carte.
Drapeau de jeu `0x309` levé : seul le meneur est créé.

`0x1402CC730` range les modèles de l'équipe sauf le meneur (caché, à 1000 de hauteur) : appelée au chargement d'une
carte et à la fin des scènes. Elle ne lit que la liste de l'équipe : le mod y ajoute l'équipe de l'histoire le temps
de l'appel, sinon Rean, gardé chargé, restait là où la scène l'avait laissé.
Rien ne range un personnage hors de l'équipe après un combat commencé pendant le changement de formation :
`PutAwayStrays` le fait (`0x1402C2080`, terrain et modèle), dans les 5 secondes qui suivent un combat et pour l'équipe de l'histoire seulement.

**Personnages posés par la carte** : `Npc_Table`, instruction `0xAB` (`0x1402BDBD0`). Si le personnage a déjà un modèle
(gardé chargé par le mod), le jeu le réutilise et son genre reste 1 : ne pas le ranger ni le libérer (Altina disparaissait du
Derfflinger). On le reconnaît à `acteur+0x21C0` (u16, numéro de situation, non nul) ; `+0x21B2` est effacé par `AB 01`.
Quelqu'un qui est dans l'équipe du moment n'est pas posé (`0x1403173F0`) : avec Altina dans la formation du joueur, celle de
l'histoire manquait. `PlaceHook` la retire de la liste le temps de l'appel, si elle n'y est que par le choix du joueur ; si elle
était dirigée, un autre membre prend le contrôle, et le lui rend sur une carte où elle n'a plus de place. Table : `F+0x5B308`,
+1 nombre de moments, +2 leurs drapeaux ; le dernier levé donne la colonne, 0 = absent. `AB 01` (fin, `0x1402CCE80`) libère ceux qui
n'ont plus de place, mais seulement les modèles de genre 0 : `PeopleDoneHook` range les autres. `Reinit` relance cette table à la fin
de chaque scène ; `KeepPeople` la relance (`0x1402CD480`) après un combat ou un changement de formation. La position vient
ensuite de `<nom>_setting`. Les scènes, elles, placent leurs personnages elles-mêmes (`1D` puis `37`).

**Scène en cours** : `+0x5A6C8` (u16), `0xFFFF` au repos. L'instruction de script `0x20` (« début »)
y écrit le type de scène, `0x21` (« fin ») le remet à `0xFFFF`. Observé dans le jeu lancé, y compris
pour un combat scénarisé, qui se déroule **à l'intérieur** de la scène. Comptage sur tous les
scripts : 0 = scènes (`EV_`, `QS_`, `SB_`), 10 et 11 = dialogues, 4 = gestes du joueur (`EV_DoJump`,
changement de tenue), 20 et 21 = objets (`LP_…`, coffre générique `LP_tbox`) et pêche. Fonction lancée
par la carte : `F+0x3A824`. Changer de personnage pendant un événement 20 fait perdre l'objet visé
(`F+0x5A694`) : le coffre ne s'ouvrait pas.

`G+0x368C` résume le mode : `0x2` scène, `0x10` menu ouvert, `0x80` combat ou scène.

## Scripts
Table des instructions : `0x141A3BFA0 + 0x1D*16`, 16 octets chacune. `0x48` stats, `0x49` équipe,
`0x66` crafts, `0x69` liens, `0x6F` objets, `0x70` équipement, `0xB1` drapeaux.
Les kits de `src/characters.h` sont ce que donnent ces instructions à la première venue de chacun ;
le mod appelle les mêmes fonctions. Ajout d'objet (`0x1403377A0`) : 5e argument = tri, 6e =
trophées, que le mod laisse à 0. Quartz maître de départ de Rean : pas
trouvé dans les scripts ; 3200 (Brigid) est déduit de la suite 3201 à 3203 de Juna, Kurt et Altina.

Au combat d'ouverture (Juna, Kurt, Altina, Musse, Ash, niveau 35), Rean est au niveau 1 et sans
équipement : le niveau donné aux nouveaux venus est alors celui de l'équipe de l'histoire.

## Animations
Tous les hommes partagent les animations `C_CHRX00_*`, toutes les femmes `C_CHRX01_*`, et modèle et
script sont deux champs séparés dans `t_name`. Un modèle sans animations de combat peut donc
recevoir le script d'un autre personnage. **Pas encore essayé en jeu.**

### Qui a la main

`0x1402B9CB0` (F, façon, id) fait tous les changements de personnage contrôlé. Si l'id demandé est dans la
réserve (`G+0x34E230`), il prend **à la place** le premier membre actif qui n'est pas un simple suiveur : avec
Rean en réserve, une scène montrait le premier de la formation. Pendant une scène, le mod vide la réserve le
temps de l'appel. Une carte chargée en pleine scène remet l'événement à `0xFFFF` un instant : le mod attend
0,4 s avant de rendre la main.

### Tutoriel du changement de mode (`btl0015`)

Un ennemi ne peut pas mourir (`33 0B`, `0x100000`) tant que le drapeau `0x3C1` n'est pas levé, après le premier
changement de mode. Sans personne à deux modes (`0x1403385F0`) parmi les 4 combattants, le mod lève `0x3BF` à `0x3C1`.

### Effets lancés par un script (`32 0C`)

Drapeaux : 1 suit la position, 2 suit l'orientation, 4 et 8 les prennent seulement au départ ; sans os, ce
sont celles du corps. `32 17 (perso, emplacement, portée)` ne règle que la **hauteur** du tir, pour le prochain
effet s'il est dans cet emplacement ; tout effet créé l'annule (`0x1403DD246`).

`33 3C (qui, vers, angle, durée)` tourne un combattant ; vers un groupe (`0xFFF9`, écrit dans le 4), il ne bouge pas.
`0xFFEA` = centre de la scène, ce qu'utilisent les S-crafts du jeu.

Registres d'un script (`0A`) : `[acteur+0xA50] + 0x34`, 32 fois u32 ; le jeu s'arrête au 11, le mod prend le 20.

### Fermeture du jeu (bug du jeu, pas du mod)

`0x1406C5AE0` ferme le verrou global `G+0x28` (`0x1406C5B27`), puis détruit la carte et les effets ; chaque
modèle détruit attend ce verrou (`0x1400EB0BB`) si `[0x140A85430]` n'est pas nul. Le numéro fermé ayant pu
être réattribué, l'attente peut ne jamais finir : le jeu se fige en quittant. Vu dans un processus bloqué. Le
mod met `[0x140A85430]` à zéro au début de la fermeture, comme le jeu quand il change de carte (`0x1402C5E6F`).
**Cela ne suffit pas toujours** (deux blocages le 30/12, « game closing » sans « clean exit ») : une autre attente reste à
trouver. Quatre secondes plus tard, le mod note où est le fil principal (« still closing ») et termine le jeu.

### Statistiques

Fiche `status_p` en mémoire (G+0x20D9D8, 0x108 octets) : valeur puis gain par niveau (float), PV +0x38 et +0x3C, FOR +0x48,
DEF +0x50, ATM +0x58, DFM +0x60 (0x1403104B0). Total = valeur + gain x niveau + équipement + orbement (0x14030FF60).
Quartz maître : G+0x35BB50 + (id - 3200) x 0x20, niveau u8, EXP u32 +4 ; lu par 0x14033FA30, fixé par 0x140341A30.
Échange dans l'écran de l'équipe : 0x140240DB0 (écran `[F+0x5A720]`, état +0x58, liste +0x1C90, groupes si +0x12B8 >= 0). Groupe d'un
personnage : 0x140313110, -1 = aucun. Deux personnes sans groupe passaient pour le même groupe et le jeu lisait le numéro -1 :
**plantage du 30/12 à 0x140241368**. Ensuite 0x14032AE50 recopie l'équipe dans le groupe du premier : `SwapHook` rend au groupe
ses membres.
Marques du mod dans la sauvegarde : emplacements du personnage 47 (inutilisé), case 8 = quartz donnés, case 5 = quartz de soin et accessoires, case 6 = quartz améliorés, case 7 = second
quartz maître et CP donnés, un bit par ennemi à partir de 28.
Sauvegarde : statistiques en 0x49C, équipement en 0x349C, niveaux des quartz maîtres en 0x66E88.

### Appels de fonctions

`04` (rejoindre une fonction) remet le script à zéro (`0x14019A3F0`), durée du fondu réglée par `80` comprise ;
`02` (appeler) la garde. Aucun script du jeu n'enchaîne `80` puis `04`.


Instructions `02`, `04`, `1E` et `AE` : le code qui précède ou suit le nom dit où chercher la fonction,
**11 (0x0B)** le script du personnage, **19 (0x13)** `btlcom`, **21 (0x15)** `sound`. `sen.py` les affiche en
décimal. Avec un autre code, l'appel est ignoré sans erreur.
Le jeu tient son propre journal dans `%TEMP%\sen3log.txt` : modèles chargés, attaches, tables.

### Répliques en combat

`0x14013AD60` (G + `0x373908`, type) choisit un membre au hasard et cherche sa ligne dans `t_active`
(G + `0x374180`, liste `0x38`, 0x38 octets : personnage +0x12, type +0x32), sans vérifier qu'elle existe.

### Qui est « moi » dans un script

`0x1403C8590` traduit 0xFFFE en acteur. Si un écran montre des personnages 3D (F + `0x5A720`, `0x5A740`
ou `0x5A748`, voir `kScreens`), c'est la copie de l'écran, créée au besoin (`0x1402264A0`), et non
l'acteur de la carte : ne pas créer d'acteur à ce moment-là. `0x1402567A0` (changement de tenue) retire
clips et objets attachés, puis appelle PreInit, AniReset et OnChangeSkin, jamais Init.
Un clip absent n'est pas une erreur, mais l'attente de sa fin (`2D`) bloque le combat.
Condition `7A 2` : nom du clip en cours (acteur + `0x238`). Clips chargés : acteur + `0x820`.

## Ennemis ajoutés
Listes `{u32 nombre, u32 pas à nous, T* données}` ; textes = pointeurs, bit 0 à 1 = « ne pas libérer ».

| Donnée | Table dans G | Liste | Enregistrement |
|---|---|---|---|
| Nom, modèle, script | `+0x20D9B8` | `+0x38` | 0x50, id u16 |
| Statistiques | `+0x20D9D8` | `+0x38` | 0x108, clé = texte `+0` ; sexe `+0x9C` (0 homme, 1 femme) |
| Attaque de terrain | `+0x20D9D8` | `+0x48` | 0x28 |
| Id → statistiques | `+0x20D9D8` | `+0x78` | 0x10 : id u16, nom `+8` |
| Personnage, voix | `+0x20D9D0` | `+0x38`, `+0x78` | 0x30, 26 |
| Orbement | `+0x20D9F8` | `+0x38`, `+0x48` | 18 |
| Coût des emplacements | `+0x20DA88` | `+0x38` | 20 |
| Liens | `+0x20DA08` | `+0x38` | 0x18, textes `+8` et `+0x10` |
| Crafts | `+0x20D970` | `+0x38` | 0xB8 |
| Objets (anglais, français) | `+0x20D960`, `+0x20D968` | index `+0x58 + id × 8` | 0xD0, id `+0x18` |

Scripts d'animation : chargés par `0x1403CA410`, donnés à un acteur par `0x14025E310` ; id du
personnage à `acteur + 0x7D8`. `tools/anim.py` relit et réécrit à l'identique les 17555 fonctions.

### Ordres de bravoure

- Un craft dans `t_magic` (liste +0x38, type 0x20 en +0x24, place dans le menu en +4 : 1 à 0x1F pour ceux du
  jeu, coût en points u16 en +0xA0) et son effet durable, `magicbo`, dans la liste +0x58 : 0x58 octets, id u16,
  5 × {type u16 +4, valeurs +8, +0xC, +0x10}, nombre de tours en +0x54.
- Types : 300 dégâts +n %, 303 dégâts reçus (ce qu'il en reste), 304 délai, 305 incantation, 306 casse,
  307 critique, 308 esquive, 312 absorption magique, 313 renvoi, 314 coût en PE.
- Ordres appris : G+0x356660 (0x40 au plus), ajoutés par `kLearnOrder` (0x1403370F0).

### Équipe de l'histoire de chaque sauvegarde

Une scène attend sans fin un personnage qui n'est pas chargé (« Missing character designated » dans `sen3log.txt`). Le .ini ne
retenait qu'une équipe de l'histoire pour toutes les sauvegardes : en reprendre une plus ancienne, faite avec la formation du
joueur, bloquait la scène suivante (02/01, `FC_Start_Party`, Laura et Gaius absents). Le mod la range maintenant dans la sauvegarde :
emplacements du personnage 47, cases 0 à 4 (`rules::StoryMark`), vides quand l'équipe de l'histoire est en place. Pour une sauvegarde
d'avant, il garde chargés tous ceux qui ont le bit 1 ou 2 de leurs drapeaux (G+0x35C4F8, 0xDCA0 dans le fichier) : l'équipe de
l'histoire en fait toujours partie (49 sauvegardes sur 49). La sauvegarde est lue après le début de la carte, d'où la
question posée dans `SyncHook` (`StoryCast`).

### Liens de combat

- Objet `[G+0x34E210]` : partenaire u16 par personnage en +0x6316, couleur en +0x63D6, lien interdit par l'histoire en
  +0x5A14 (48 × 48). Lier : `kSetLink` (0x1404243D0) ; délier : 0x1404235A0.
- Le combat rend les siens en finissant (0x1401B03F0) et la sauvegarde les garde (0x6C1C) : ils restent d'un combat à l'autre.
- Mais 0x1404214A0, appelé à chaque lien posé et par des scripts, coupe ceux de quiconque n'est pas dans l'équipe du moment, et
  l'équipe écrite par le mod n'en a aucun. Le mod les retient (`Links` dans le .ini) et les remet quand les deux
  combattent de nouveau ensemble (`FollowLinks`).
- Contre après une esquive (0x140158660) : il suffit d'une fonction `AniBtlCounter` dans le script et de la portée de l'arme.

### Menu du camp

- Listes : 0x140226BD0 (liste, qui) ; qui = 1 actifs, 2 réserve, 4 autres de l'équipe, 8 drapeau `0x1`, 0x10 drapeau
  `0x2000000`, 0x20 autres groupes (G+0x34E2E8, 6 listes).
- **Écran de l'équipe** (0x140228960) : demande 0x27, 7 ou 0x27, 1, 2 et 0x24, rangés en +0x1C78 à +0x1CB8. 18 places
  (tableaux +0xF20, +0x1CC8, +0x1D10 et pile de 0x1402322D0). L'échange (0x140240DB0) ne vérifie pas que les deux ids
  sont dans l'équipe. Le mod n'y ajoute personne.
- **Visages des sous-menus et boutiques** : 0x14044A360 (panneau, orbement ?, sans réserve ?, boutique ?) demande 1, 2, 4,
  puis 8 ou 0x10 : cette dernière demande (retour en 0x14044A3F7) est leur « Reserve ». C'est là que le mod ajoute les
  absents, sans toucher aux drapeaux, qui sont sauvés. Listes sans limite, 25 visages affichés (0x19), puis défilement.
  Écart de 60 entre deux visages, écrit dans cinq instructions (0x14044A50D, 533, 56A, 595, 5AC). Bandeau centré sur 1920,
  ou sur 1344 si `[F+0x5A720]+0x4C` vaut 2 : 25 visages y débordent. Le mod y met l'écart qui tient.
- Le modèle 3D est créé à la demande (0x1402264A0), 48 places.
- G+0x34E2D8 est la liste des cuisiniers possibles (`FC_SetCookCharFlag`), pas celle des personnages.

### Tenues et quartz

- `t_attach` : G+0x20D9F0, liste +0x38, 0x28 octets {personnage u16, emplacement u32 +4 (5 = vêtements), objet
  +8, condition +0xC, défaut +0x10, modèle +0x18, os +0x20}. L'objet costume est de type 0xC1.
- Quartz (0x1403389C0) : jamais deux fois le même, et jamais deux de la même classe (1 = altération d'état,
  2 = baisse de stat) sur une ligne. Sac : G+0x356630, 0x20 octets {id u16, nombre u16}. Le niveau d'un quartz
  maître est gardé par objet : deux porteurs le partagent. Le sac n'en garde qu'un de chaque.
- Orbement (`t_orb`) : id, **nombre de lignes** (+2), 7 éléments imposés (+4). Avec 0 ligne, le menu ne dessine
  aucun emplacement et `kSlotOrder` n'en rend aucun : c'est ce qui laissait les ennemis sans quartz.
- Emplacement 1 (secondaire) : l'objet ne quitte pas le sac ; il peut être le premier de quelqu'un d'autre.
- Niveaux d'emplacement : sauvés et relus tels quels pour 48 personnages (0x140303604, 0x140321FF9). Le dernier
  du 47, que personne n'utilise, garde les marques « quartz déjà donnés » du mod (un bit par ennemi, depuis 28).
- Porteur d'un objet, u16 +2 : 0xFFFF tous, 0xF100 hommes, 0xF101 femmes, sinon un seul personnage.

### Fonctions d'un craft

`AniBtlCraftBegin` ... `AniBtlCraftFinish`, ou `AniBtlSCraftBegin` ... `AniBtlSCraftFinish` (décor noir ; la fin
inflige elle-même les dégâts). Cible après cible : `33 2 0 moi` compte les cibles dans le registre 0, `33 0`
inflige, `33 1` fait réagir, `33 3` passe à la suivante.

### Coup de l'attaque de terrain

Effets chargés d'un acteur : `+0x940`, un pointeur par numéro de 128 à 159. Effet : nom `+0`, nombre
d'éléments `+0x30`, liste `+0x38`. Élément (0x270 octets) : `+0x34` bit 4 = porte un coup ; pistes
{nombre, clés de 0x30 octets} : taille `+0x128`, couleur `+0x148` ; fiche du coup `+0x228` {u16 forme, u16
genre (1000 = chargé), 2 flottants, u32 drapeaux (0x80 = touche)}. Traitement : `0x1402B03F0`. Le chargeur
(`0x1402962D0`) partage une copie par nom, majuscules comprises.

### Obstacles à casser

Instruction `54 14` : nom, fonction, puis des u16 dont les points de vie (`objet+0x6A8`) et le genre d'attaque demandé
(`objet+0x6AE` : 1 tranchant, 2 contondant, 4 estoc, 8 perçant, 0 = tous). Force du coup = note de l'arme dans ce genre
(objet `+0xB2`, 4 octets : tranchant, estoc, perçant, contondant) : B 1, A 2, S 3, sinon 0. Le coup : `0x1402CA280` (terrain,
objet, force, position). Seuls les 41 piliers fissurés de `m0100` (Keep d'Einhel) demandent un genre : 2, 3 points.

### Objets à portée

Recherche du plus proche `0x1402BE540`, bouton `0x1402E1580`. Points : `F+0x39E78` (nombre), `F+0x39E80`
(liste) ; point : nom `+0`, position `+0x40`, rayon `+0x68`, drapeaux `+0x6C` (1 = actif), type `+0x6E`
(4 = coffre). Proposé : `F+0x5A694`. Il faut `F+0x5AE22` = 0, personne à portée (`F+0x5A690`), le personnage
entièrement visible (`acteur+0x610` = 1) et la bulle `F+0x5A610` affichée (cachée si un monstre est proche ou
si `F+0x5ADEC` = 0).

### Voix

`t_voice` : G+0x20D988, liste +0x38, 0x38 octets {id u16 +8, fichier +0x10, texte +0x18, u16 +0x20, volume +0x24,
genre u16 +0x34 : 0 = bruitage, sinon voix}. Lecture par id : 0x140317770 ; chemin : 0x140280C60 (`voice_us` ou
`voice`). Libres : 17100+n (Toval, `v35_s%04d`) et 17400+n (Vita, `v18_s%04d`), les numéros de Cold Steel IV. De même
15900+n et 16050+n (Randy), 19800 à 19852 et 19401 (Osborne). Attention, un numéro libre ne dit rien du nom : le 3 a déjà 27 fichiers `v28_s00nn`,
différents de ceux du 4.

### Caméra et déplacements d'un script

Position = cible + distance x (sin lacet cos site, sin site, cos lacet cos site) : lacet 0 = caméra vers +Z. Angle de vue vertical,
en degrés. Premier octet = variation : 0 linéaire, 1 départ doux, 2 arrivée douce, 3 cosinus, 5 fixe ; durée 0 = plan coupé.

- `36 02 [type, x, y, z, ms]` cible, `36 04 [type, site, lacet, roulis, ms, 1]` angles, `36 05 [type, distance, ms]`, `36 0B [type, angle de vue, ms]`.
- `36 14` et `36 13` : cible et angles par rapport à un personnage.
- `37 [qui, x, y, z, angle]` pose un personnage ; `33 39 [qui, 0xFFFF, x, y, z, vitesse m/s, 0, 0]` le fait glisser sans attendre.
- `1E [qui, fil, 11, fonction]` lance une fonction en parallèle, `1F` l'arrête, `4D` attend sa fin.

Cold Steel IV, `CE` (trajectoires `..._GS`) : 5 charge, 0xA/0x14/0x28 points d'attache, 4 repère (0xFFFF scène, 0xFFFE personnage),
2 joue, 3 attend la fin du plan, 0xB détache, 1 termine. Le sens du roulis choisi par `tools/cs4_camera.py` n'est pas vérifié en jeu.

### Modèle et images de combat

Modèle d'un acteur : 0x14025D7C0, d'abord `t_attach` (tenue), sinon la fiche du personnage. Le suffixe des `I_BTL*`
(0x140153A10) est ce qui suit `C_CHR` dans le nom du modèle : un modèle `C_CHR04B` demande `I_BTLFC04B`. Une tenue (`C_CHR028_C10`) garde les images de `028`, sauf
`I_BTLSC`, qui peut porter le nom entier. Les ressorts de tissu (0x8A) d'un os absent sont ignorés : Musse et Rutger en ont.

## Images
`assets.pka` : `u32 0x7FF7CF0D`, `u32 n`, paquets (nom[32], `u32 k`, k × {nom[64], empreinte[32]}),
`u32 m`, m × {empreinte[32], `u64` position, `u32` taille stockée, `u32` taille, `u32` type, 4 = LZ4}.
Un `.pkg` libre dans `data/asset/D3D11` : `u32 0`, `u32 n`, n × 0x50 {nom[64], taille, taille stockée,
position, 4 = LZ4}. Le moteur désigne un paquet par un numéro tiré du nom : `h = 1973`,
puis `h = h * 33 + c' - 32` (32 bits), où `c' = c - 32` à partir de `@`. P à Y y valent donc 0 à 9 : `C_CHR04R` et `C_CHR042` se confondent. Texture `.phyre` : BC7 à la fin du fichier, de bas en haut ; largeur et hauteur
juste avant le dernier `PTexture2D`.

`I_CHR_` et `I_CHR_F_` sont numérotés par **id de personnage**, `I_BTL*C` par **numéro de modèle**.
Petites icônes : cases de 48 pixels, 16 par ligne ; 0 à 399 dans `I_ICONS` (G + `0x4020`), 400 et plus dans
`I_ICONS2` (G + `0x4030`, paquet `I_SYSTEM`). Les visages sont les 528 + id ; le mod met les siens dans les
cases libres 496 à 507 d'une copie, `I_ICONFP`. Fiche de menu (G + `0x20D9D0`, liste `0x38`, 0x30 octets) :
+2 et +4 ordre, +0x10 et +0x14 décalage vertical du portrait `I_CHR` (deux tailles), +0x20 icône.
`I_CHR` : 2048 x 2048, tête d'environ 285 pixels centrée vers (1024, 490).
`I_BTLCHC` : la même silhouette à 0,78, tête vers (350, 1195), fondue à droite.
Objets 3D d'un effet : leur nom (`E_EF…`) n'est que dans les données, pas dans l'en-tête ; s'il en manque un, le jeu se bloque.
Ceux du mod finissent par `CS3FreeParty-portrait-<version>`, que le désinstallateur cherche.
