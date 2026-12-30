# CS3 Free Party

[English](README.md) · **Français**

Un mod pour **The Legend of Heroes: Trails of Cold Steel III** (PC, Steam) qui permet de jouer
l'équipe de son choix à tout moment de l'histoire. Même principe que
[CS2 Free Party](https://github.com/blixoww/CS2-FreeParty).

> **Version de développement**, essayée en jeu sous Linux seulement, avec une partie des personnages. Garde une copie de tes sauvegardes.

- Une fenêtre (**F8** en jeu) pour cocher jusqu'à **7 personnages** (4 actifs + 3 en réserve).
- **25 personnages** : la nouvelle et l'ancienne Classe VII, Sara, Aurelia, Agate, Angelica, Olivier,
  Tita, Tio, Sharon, Claire, Lechter.
- **12 ennemis** (expérimental) : Siegfried, Victor, Rufus, Rutger, Shirley,
  Duvalie, McBurn, Arianrhod, Ines, Ennea, Wallace, Campanella, avec leur arme, leurs crafts, leur
  ordre de bravoure, des quartz à leur mesure et leurs portraits. Six ont une tenue de plus, dix avec
  Cold Steel IV.
- **Toval, Vita, Randy et Osborne** (expérimental), que l'histoire ne fait jamais combattre à pied : leurs modèles, crafts,
  S-crafts, effets et voix sont ceux de Cold Steel IV. Il faut ses fichiers, qui ne sont **ni dans ce dépôt ni dans les
  téléchargements** : ils appartiennent à Falcom. Voir [Les fichiers de Cold Steel IV](#les-fichiers-de-cold-steel-iv).
- **Presets**, et **priorité** au jeu (défaut) ou à ta formation quand l'histoire change l'équipe.
- **Personnages prêts à se battre** : celui que l'histoire n'a pas encore amené reçoit le niveau de
  l'équipe, et l'équipement, les quartz et les crafts que l'histoire lui donne à son arrivée.
- **Réserve** : ceux qui sont venus une fois restent dans la réserve des menus (équipement, orbement,
  statut, boutiques), même hors de l'équipe, pour changer leur équipement et leurs quartz.
- **Scènes** : le contrôle passe au personnage que l'histoire attend, puis revient.
- **Sécurité** : bouton **Réparer**, mode sûr après un crash, journal `CS3FreeParty.log`. Sur une
  version du jeu inconnue, le mod se désactive.

Aucun fichier du jeu n'est modifié : le mod est une DLL posée à côté de l'exécutable. Au premier
lancement, il fabrique les portraits des ennemis à partir de ton propre jeu (environ 20 secondes en
arrière-plan, 25 Mo de fichiers ajoutés dans `data/asset/D3D11`).

## Installer

### Windows

1. Lance `CS3FreeParty-Setup.exe`. Si Windows affiche « Windows a protégé votre ordinateur », clique
   sur **Informations complémentaires**, puis **Exécuter quand même** (le fichier n'est pas signé).
2. Choisis **Français**, puis **Installer**. Si le jeu n'est pas trouvé, montre son dossier.
3. Lance le jeu depuis Steam, charge une partie et appuie sur **F8**.

Aucune option de lancement n'est nécessaire sous Windows.

### Linux avec Steam et Proton

1. Dans Steam, ouvre **Propriétés → Fichiers installés → Parcourir**. Extrais les deux fichiers de
   `CS3FreeParty-Linux.zip` directement à côté du dossier `bin`.
2. Dans **Propriétés → Général → Options de lancement**, colle cette ligne :

   ```bash
   bash ./CS3FreeParty.sh %command%
   ```

3. Clique sur **Jouer**, choisis **Français**, puis **Installer**. Ferme l'installateur et relance le
   jeu depuis Steam. Charge une partie et appuie sur **F8**.

**Garde cette option** : elle ne sert que sous Linux, mais à chaque lancement. Proton préfère sa
propre `xinput9_1_0.dll` à celle du mod ; le script lui demande de prendre celle du mod. Sans elle,
le jeu se lance normalement et **F8 ne fait rien**. Avec une DLL copiée à la main, cette ligne suffit :
`WINEDLLOVERRIDES="xinput9_1_0=n,b" %command%`.

### Mettre à jour, désinstaller

**Avant de désinstaller**, clique sur « Revenir à la formation du jeu » et sauvegarde : sans le mod, le
jeu ne connaît pas les personnages ajoutés. Enlève-leur aussi les quartz que tu veux garder.

Relance l'installateur, jeu fermé : **Mettre à jour** garde tes formations, **Désinstaller** enlève le
mod et les portraits. Sous Linux, ouvre-le avec `bash ./CS3FreeParty.sh --setup %command%` ; après une
désinstallation, retire l'option de lancement et les deux fichiers extraits.

Le mod reconnaît `ed8_3_PC.exe` (anglais/français), md5 `be89036e8ec0a1317f224c7b7e6770c2`.

## Les fichiers de Cold Steel IV

Ils se préparent une seule fois, sur un PC qui a les deux jeux (Linux seulement pour l'instant), et servent ensuite sur
tes propres PC sans Cold Steel IV :

1. `python3 -I tools/cs4_pack.py` lit ton Cold Steel IV et les met dans Cold Steel III, et dans le dossier `cs4` d'ici.
2. `./build.sh` prépare `dist/CS3FreeParty-perso` (environ 400 Mo) : installateur, fichiers du 4 et dessins.
3. Sur l'autre PC, copie ce dossier entier et lance son `CS3FreeParty-Setup.exe` (sous Linux, mets le contenu du dossier
   à côté de `bin`, puis suis les étapes ci-dessus).

Cette copie n'est que pour toi : git ignore `cs4`, `images` et `dist`. Sans ces fichiers, le mod marche, mais sans ces
quatre personnages ni quatre tenues d'ennemis. Détails dans [docs/PERSONNAGES.md](docs/PERSONNAGES.md).

## Compiler

Décompresse [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) (ucrt) dans
`tools/llvm-mingw`, puis lance `build.sh` (Linux) ou `build.bat` (Windows).

- `tests/tests.cpp` : règles, fiches, réglages, détournement de fonction (sans le jeu).
- `tests/proton.sh` : script de lancement Linux.
- `tests/check_exe.py` : compare les signatures et les kits aux fichiers du jeu.
- `tests/check_scripts.py`, `tests/check_motion.py` : relisent les animations des ennemis écrites par `tests.exe <jeu> <dossier>`.
- `tests/check_cs4.py` : relit ce que `tools/cs4_pack.py` tire de Cold Steel IV.
- `tools/live.py` : lit le jeu lancé sous Linux, sans rien y écrire.
- [docs/NOTES-RE.fr.md](docs/NOTES-RE.fr.md) : adresses et structures.

Projet de fan, sans lien avec Nihon Falcom ni NIS America. Aucun fichier du jeu n'est distribué,
à part le portrait de KeA, qui sert d'icône à l'installateur.
