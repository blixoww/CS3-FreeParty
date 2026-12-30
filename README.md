# CS3 Free Party

**English** · [Français](README.fr.md)

A mod for **The Legend of Heroes: Trails of Cold Steel III** (PC, Steam) that lets you play the
party of your choice at any point of the story. Same idea as
[CS2 Free Party](https://github.com/blixoww/CS2-FreeParty).

> **Development version**, tried in game on Linux only, with some of the characters. Keep a copy of your saves.

- A window (**F8** in game) to tick up to **7 characters** (4 active + 3 in reserve).
- **25 characters**: new and old Class VII, Sara, Aurelia, Agate, Angelica, Olivier, Tita, Tio,
  Sharon, Claire, Lechter.
- **12 enemies** (experimental): Siegfried, Victor, Rufus, Rutger, Shirley,
  Duvalie, McBurn, Arianrhod, Ines, Ennea, Wallace, Campanella, with their weapon, crafts,
  brave order, fitting quartz and portraits. Six have one more outfit, ten with
  Cold Steel IV.
- **Toval, Vita, Randy and Osborne** (experimental), who never fight on foot in the story: their models, crafts,
  S-crafts, effects and voices are those of Cold Steel IV. They need its files, which are **not in this repository nor
  in the downloads**: they belong to Falcom. See [Cold Steel IV files](#cold-steel-iv-files).
- **Presets**, and **priority** to the game (default) or to your formation when the story changes
  the party.
- **Characters ready to fight**: one the story has not brought yet gets the party's level, and the
  equipment, quartz and crafts the story gives them when they join.
- **Reserve**: those who came once stay in the reserve of the menus (equipment, orbment, status,
  shops), even out of the party, to change their equipment and quartz.
- **Scenes**: control goes to the character the story expects, then comes back.
- **Safety**: **Repair** button, safe mode after a crash, `CS3FreeParty.log` log file. On an unknown
  version of the game, the mod turns itself off.

No game file is modified: the mod is a DLL placed next to the executable. On the first start it makes
the enemies' portraits from your own game (about 20 seconds in the background, 25 MB of files added
to `data/asset/D3D11`).

## Install

### Windows

1. Run `CS3FreeParty-Setup.exe`. If Windows says "Windows protected your PC", click **More info**,
   then **Run anyway** (the file is not signed).
2. Pick your language, then **Install**. If the game is not found, point to its folder.
3. Start the game from Steam, load a save and press **F8**.

No launch option is needed on Windows.

### Linux with Steam and Proton

1. In Steam, open **Properties → Installed Files → Browse**. Extract both files of
   `CS3FreeParty-Linux.zip` right next to the `bin` folder.
2. In **Properties → General → Launch Options**, paste this line:

   ```bash
   bash ./CS3FreeParty.sh %command%
   ```

3. Click **Play**, pick your language, then **Install**. Close the installer and start the game again
   from Steam. Load a save and press **F8**.

**Keep this option**: only Linux needs it, but at every launch. Proton prefers its own
`xinput9_1_0.dll` to the mod's; the script tells it to use the mod's. Without it the game starts
normally and **F8 does nothing**. If you copied the DLL by hand, this line is enough:
`WINEDLLOVERRIDES="xinput9_1_0=n,b" %command%`.

### Update, uninstall

**Before uninstalling**, click "Back to the game's formation" and save: without the mod, the game does
not know the added characters. Also take back any quartz you want to keep from them.

Run the installer again with the game closed: **Update** keeps your formations, **Uninstall** removes
the mod and the portraits. On Linux, open it with `bash ./CS3FreeParty.sh --setup %command%`; after uninstalling,
clear the launch option and delete the two extracted files.

The mod recognises `ed8_3_PC.exe` (English/French), md5 `be89036e8ec0a1317f224c7b7e6770c2`.

## Cold Steel IV files

They are made once, on a computer that has both games (Linux only for now), and work afterwards on your own computers
without Cold Steel IV:

1. `python3 -I tools/cs4_pack.py` reads your Cold Steel IV and puts them in Cold Steel III, and in the `cs4` folder here.
2. `./build.sh` makes `dist/CS3FreeParty-perso` (about 400 MB): installer, Cold Steel IV files and drawings.
3. On the other computer, copy that whole folder and run its `CS3FreeParty-Setup.exe` (on Linux, put what is in the
   folder next to `bin`, then follow the steps above).

This copy is for you only: git ignores `cs4`, `images` and `dist`. Without these files the mod works, without these four
characters nor four of the enemies' outfits. Details in [docs/PERSONNAGES.md](docs/PERSONNAGES.md) (in French).

## Build

Unpack [llvm-mingw](https://github.com/mstorsjo/llvm-mingw/releases) (ucrt) in `tools/llvm-mingw`,
then run `build.sh` (Linux) or `build.bat` (Windows).

- `tests/tests.cpp`: rules, character sheet, settings, function detour (without the game).
- `tests/proton.sh`: Linux launcher script.
- `tests/check_exe.py`: compares the signatures and kits with the game's files.
- `tests/check_scripts.py`, `tests/check_motion.py`: reread the enemies' animations written by `tests.exe <game> <folder>`.
- `tests/check_cs4.py`: rereads what `tools/cs4_pack.py` takes from Cold Steel IV.
- `tools/live.py`: reads the running game on Linux, never writes to it.
- [docs/NOTES-RE.fr.md](docs/NOTES-RE.fr.md): addresses and structures (in French).

Fan project, not affiliated with Nihon Falcom or NIS America. No game file is distributed,
except the portrait of KeA used as the installer's icon.
