#pragma once
// Data of the playable enemies, added to the game's tables in memory (no file is changed).

namespace tables {

// Adds what is missing. Called on the game's thread every tick: nearly free once done, and does it
// again if the game reloads its tables (language change). True when everything is in place.
bool EnsureEnemies(bool filesRead = false);

}  // namespace tables
