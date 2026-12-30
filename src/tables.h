#pragma once
#include <cstdint>

// Data of the playable enemies, added to the game's tables in memory (no file is changed).

namespace tables {

// Adds what is missing. Called on the game's thread every tick: nearly free once done, and does it
// again if the game reloads its tables (language change). True when everything is in place.
bool EnsureEnemies(bool filesRead = false);

// False for the one whose data could not all be added: the others can still be played.
bool HasEnemy(uint16_t id);

}  // namespace tables
