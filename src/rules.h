#pragma once
// The mod's decisions that do not touch the game: which party is valid. Pure functions, checked by tests/tests.cpp at every build.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rules {

using Party = std::vector<uint16_t>;

constexpr size_t kMaxParty = 7;      // 4 active + 3 reserve: the formation menu has 7 slots
constexpr uint16_t kMaxCharId = 48;  // the save code loops over 0x30 characters
constexpr uint16_t kNone = 0xFFFF;   // no character

// The game treats the reserve list as "members not fighting": an empty reserve with 7
// members means 7 fighters. The canonical reserve is everyone after the 4th slot.
Party ReserveOf(const Party& party);

// Valid character id (< 48, the game's character table size), no duplicate, at most kMaxParty.
Party Sanitize(const Party& party);

// True if party/reserve are consistent with what the mod would write.
bool Consistent(const Party& party, const Party& reserve);

// Same members, in any order.
bool SameSet(Party a, Party b);

// Map event started by the script instruction 0x20: should the story's leader play it? Counted over
// all the game's scripts: kind 0 is the scenes (EV_, QS_, SB_ functions), 10 and 11 the dialogues; 1 to
// 9 are the player's own actions on the field (4: jumping, changing outfit) and 20-21 the use of an
// object (LP_ functions: chest, switch, ladder...), where switching the controlled character in the
// middle breaks the action. Fishing alone stays with the leader. 0xFFFF = no event.
constexpr uint16_t kObject = 20, kObjectOpen = 21;
bool IsScene(uint16_t eventKind, const char* function);

}  // namespace rules
