#pragma once
// The mod's decisions that do not touch the game: which party is valid. Pure functions, checked by tests/tests.cpp at every build.
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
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

// `members`: who can be controlled, `asked` among them, in the party's order. Who takes over when `asked` cannot:
// the next one, or the one before if the next has control already. kNone = nobody else.
uint16_t StandIn(const Party& members, uint16_t asked, uint16_t leader);

// Which setting of the map's table of people is the current one: the last moment of the story reached, 0 = not there.
// `moments` (`count` of them) are story flags, `settings` has one value for each.
uint8_t SettingNow(const uint16_t* moments, size_t count, const uint8_t* settings, const uint8_t* storyFlags);

// Same members, in any order.
bool SameSet(Party a, Party b);

// Who the sub-menus show besides `shown`: the first ones of `away`, nobody twice. The game draws 25 faces
// at once and would have to scroll for one more.
constexpr size_t kMenuRoom = 25;
Party MenuExtras(const Party& away, const Party& shown);

// Space between two of these faces: the game's 60, less when `fighting` + `reserve` + `others` would be wider
// than `room`. The first group is never narrower than 160, the others than 116, with 30 between them (0x14044A509).
constexpr int kFaceSpace = 60;
int FaceSpace(size_t fighting, size_t reserve, size_t others, int room);
int FacesWidth(size_t fighting, size_t reserve, size_t others, int space);

// Level a master quartz must have when somebody of this level brings it.
int MasterQuartzLevel(int level);

// Accessory of a family for somebody of this level: pendulum, emblem, then the gem the shops of the last chapter sell.
constexpr int kLateLevel = 53;
uint16_t Accessory(uint16_t family, int level);

// Second master quartz to try for somebody, the one of their sheet first: then protection from ailments, from
// death, from magic, then what suits their attacks. All 28, since each is lent to one person only.
std::vector<uint16_t> SecondQuartzOrder(uint16_t sheet);

// `ids` put in front of `recent`, nobody twice.
Party MostRecent(const Party& ids, const Party& recent);

// The story's party, kept in the save while the player's formation has taken its place: each save has its own.
// All zero = nothing kept, or a party it has no room for (the story only has people under kStoryIds).
constexpr uint16_t kStoryIds = 28;
using StoryMark = std::array<uint16_t, 5>;
StoryMark PackStory(const Party& party, const Party& reserve, const Party& formation);
// False if there is none. `formation`: key of the formation that took its place. The order is kept for the first 4
// and for 3 in reserve, the others come after them by id.
bool UnpackStory(const StoryMark& mark, Party* party, Party* reserve, uint16_t* formation);
uint16_t FormationKey(Party formation);  // same one in any order

// Combat links, the smaller id first in each pair. The game cuts those of whoever leaves the party: the mod remembers
// them, the latest first, and puts them back when both fight together again.
using Links = std::vector<std::pair<uint16_t, uint16_t>>;
constexpr size_t kMaxLinks = 24;
// `known` once the links `now` have been seen. `chosen`: the player may have just changed them, so the other links
// known between two people of `fighting` are forgotten.
Links Remember(const Links& known, const Links& now, const Party& fighting, bool chosen);
// Links of `known` to put back: both are in `fighting` and neither has a link in `now`.
Links MissingLinks(const Links& known, const Links& now, const Party& fighting);

// Map event started by the script instruction 0x20: should the story's leader play it? Counted over
// all the game's scripts: kind 0 is the scenes (EV_, QS_, SB_ functions), 10 and 11 the dialogues; 1 to
// 9 are the player's own actions on the field (4: jumping, changing outfit) and 20-21 the use of an
// object (LP_ functions: chest, switch, ladder...), where switching the controlled character in the
// middle breaks the action. Fishing alone stays with the leader. 0xFFFF = no event.
constexpr uint16_t kObject = 20, kObjectOpen = 21;
bool IsScene(uint16_t eventKind, const char* function);

}  // namespace rules
