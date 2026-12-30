#pragma once
// Portraits of the playable enemies (menus, battle faces, S-craft cut-ins), which the game does not
// have. Made on the player's own computer from the art already in their game's archive, as new
// packages in data\asset\D3D11: no game file is changed, and none of its images is distributed.
// A square PNG in bin\x64\CS3FreeParty-images\<enemy>.png replaces the menu portrait (all the images
// for those of whom the game has a small drawing or none: Ines, Ennea, Wallace, Toval and Vita).
#include <string>

namespace portraits {

// Makes the packages that are missing or come from an older version of the mod, in the folder of
// `game` (the one that holds data and bin). Returns how many were written, -1 if something failed.
int Make(const std::wstring& game, const std::wstring& outDir);

// The menus' small faces are on a sheet of the game's: once Make has written its completed copy, the
// game draws from that one. Every tick, game thread. The faces are icons kFirstIcon and next.
constexpr unsigned kFirstIcon = 496;
void UseIcons();

// Same, on a background thread, with the running game's folder.
void Start();

}  // namespace portraits
