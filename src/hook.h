#pragma once
// Hook on the game's "create the party's models on the map" routine (0x1402CBD20).
// Each time the game runs it (map load, party menus, scripts) it sees the party extended with a
// preload list: story scenes find the characters they expect, and the field character switch
// finds the player's members. The real party is restored right after.
#include "game.h"

namespace hook {

// Patches the game code. False (and nothing patched) if the bytes are not the expected ones.
bool InstallPartyActorHook();

// A save made with enemies in the party shows their faces while its map loads, before the first
// tick when the game resumes it at launch: their data must be there when a map starts.
// `before` runs before each map is loaded, on the game's thread.
bool InstallMapStartHook(void (*before)());

// In battle the game picks a random member and has them say a line; it reads address 0 when that
// member has no line in its table (the enemies). With this hook only members with one are picked.
bool InstallChatterHook();

// Diagnostics: the game's internal debug messages (normally sent nowhere) go to the log.
bool InstallGameDebugLog();

// Characters to keep loaded on every map, and those of the story's party.
void SetPreload(const game::Party& ids, const game::Party& story);

// At the end of a scene the game puts away the party's models: the story's characters the mod keeps loaded too.
bool InstallTidyHook();

// The actor sync is running right now (on another thread, if the caller is not inside it).
bool SyncRunning();

// Runs the game's actor sync now (main thread only), e.g. right after the party changed.
// False when there is no map (title screen, loading...).
bool RefreshFieldActors();

// Asked for a member in reserve, the game gives control to the first active one instead. During a
// scene it must be the story's leader all the same. `story(leader)`: who must have control if
// `leader` is about to, 0xFFFF outside scenes.
bool InstallLeaderHook(uint16_t (*story)(uint16_t leader));

// Campanella floats in battle poses only: tells their script (register 20) to use these on the map
// too while the player has them, and not when `scene`. Every tick, game thread.
void FlyEnemies(bool scene);

// The game often hung when closing, mod or not: it closes its global lock, then waits for it while
// destroying the models. `closing` is called first; no tick must touch the game afterwards.
bool InstallCloseHook(void (*closing)());

// Playable enemies whose model on the map has no battle animations and no weapon get them: their
// script ran while a menu was showing characters, or the game changed their outfit. Without them
// the battle would wait for an attack that never ends. Every tick, game thread.
void RepairEnemyActors();

// A model kept loaded by the mod, whose character is not in the party, must stay hidden: the game only puts
// away the party's (a battle that begins while the formation is being changed left Rean walking on the spot).
// Only call it outside events. Every tick, game thread.
void PutAwayStrays(const game::Party& party);

// If the controlled character is not one of the active members (first 4), hands control to
// the first member, with the game's own ChangeLeader.
bool EnsureLeaderInParty(const game::Party& party);

// Hands field control to character `id`, which must have a model on the map.
bool ChangeLeader(uint16_t id);

// Releases the party models of characters not in `keep`. Never touches scene models, the
// controlled character or the camera target. Returns the count.
int ReleaseActorsExcept(const game::Party& keep);

}  // namespace hook
