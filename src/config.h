#pragma once
// CS3FreeParty.ini, stored next to the DLL. Edited by the window, readable by hand.
#include <map>
#include <string>
#include <vector>

#include "game.h"

struct Config {
  bool enabled = true;        // [General] Enabled=0 turns the whole mod off
  unsigned hotkey = 0x77;     // VK_F8
  bool priorityMine = false;  // false: the game decides the party (default)
  bool giveStarterKit = true;
  bool hideAfterApply = true;  // the window hides and the game comes back after "Apply"
  bool gameDebugLog = false;  // diagnostics: the game's own debug messages go to the log
  // Characters kept loaded (3D actor) on every map: always the formation and the story's
  // party; preloadAll adds every playable character (heavy: lag, late textures).
  bool preloadAll = false;
  bool raiseLevel = true;  // characters the story has not brought yet start at the party's level
  std::wstring language = L"en";  // interface: "en" (default) or "fr"
  game::Party team;                                // the player's current selection
  std::map<std::wstring, game::Party> presets;     // name -> team
  std::map<unsigned short, game::Kit> kitOverrides;  // char id -> kit
  // Last party/reserve chosen by the story, kept across crashes for the "Réparer" button.
  game::Party lastGameParty, lastGameReserve;
  bool menuEveryone = true;  // the sub-menus also show those who came once and are not in the party
  rules::Links links;        // combat links the player set, the latest first
  game::Party recent;        // last ones the player had in a formation, first in that menu
};

void ConfigSetPath(const std::wstring& iniPath);
Config ConfigLoad();
void ConfigSaveGeneral(const Config& c);  // hotkey, priority, team
void ConfigSaveGameParty(const game::Party& party, const game::Party& reserve);
void ConfigSaveRecent(const game::Party& recent);
void ConfigSaveLinks(const rules::Links& links);
void ConfigSavePreset(const std::wstring& name, const game::Party& team);
void ConfigDeletePreset(const std::wstring& name);

game::Kit KitFor(const Config& c, unsigned short id);
std::wstring TeamToString(const game::Party& team);  // "Rean, Alisa, Laura"
game::Party TeamFromString(const std::wstring& s);
std::wstring IdsToString(const game::Party& ids);  // "0,17,16": raw ids, no filtering
game::Party IdsFromString(const std::wstring& s, size_t most = 16);
std::wstring HotkeyName(unsigned vk);
