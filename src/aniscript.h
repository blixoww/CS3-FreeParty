#pragma once
// Animation scripts of the playable enemies. A boss's script lacks what a party member needs
// (run, jump, field attack, victory...): when the game loads it for one of our characters, the
// mod gives the game a copy with those functions and the clips they play. No file is changed, and
// the same enemy met as an opponent keeps the original script.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "enemies.h"

namespace aniscript {

uint64_t Hash(const uint8_t* data, size_t size);

// Copy of `script` with the enemy's functions and clips. Empty if `script` is not the file they
// were made for (another version, or another mod's).
std::vector<uint8_t> Extend(const uint8_t* script, const enemies::Enemy& e);

// The Cold Steel IV pack (tools/cs4_pack.py), if it is whole and is the one the sheets were made
// for: it adds Toval, Vita, Randy and Osborne. `game` is the game's folder. Before InstallHooks.
int LoadPack(const std::wstring& game);

bool InstallHooks();

}  // namespace aniscript
