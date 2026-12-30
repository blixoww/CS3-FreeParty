#include "menu.h"

#include <windows.h>

#include <algorithm>
#include <mutex>
#include <vector>

#include "game_internal.h"
#include "log.h"
#include "patch.h"

namespace menu {
namespace {

using namespace game::detail;

using List = DynArrayU16;

using ListFn = void (*)(List*, uint8_t);
ListFn g_list = nullptr;

std::mutex g_mu;
rules::Party g_away;

uint8_t* Game() { return *reinterpret_cast<uint8_t**>(addr::kGameObjectPtr); }

// The party, and the other teams when the story splits it.
rules::Party Shown() {
  rules::Party out;
  auto add = [&](uint32_t offset) {
    const List& l = *reinterpret_cast<const List*>(Game() + offset);
    for (uint32_t i = 0; l.data && i < l.count && i < 48; ++i)
      if (std::find(out.begin(), out.end(), l.data[i]) == out.end()) out.push_back(l.data[i]);
  };
  add(kOffParty);
  for (uint32_t team = 0; team < kTeamCount; ++team) add(kOffTeams + team * sizeof(List));
  return out;
}

uint32_t CountOf(uint32_t offset) { return reinterpret_cast<const List*>(Game() + offset)->count; }

// The faces are centred on 1920, or on 1344 in the screen whose right side is taken (number 2, 0x14044A63F): 25 of
// them, 60 apart, need 1560. The space goes back to 60 as soon as they fit. Room is left for the two arrows.
void SetSpace(size_t others) {
  constexpr uint32_t kCampScreen = 0x5A720, kScreenNumber = 0x4C;
  constexpr int kArrows = 124;
  static const uint8_t kSpaces[] = {0x04, 0x2A, 0x61, 0x8C, 0xA3};  // from kFacesWidth: where the 60 is written
  const auto* field = *reinterpret_cast<uint8_t**>(Game() + kOffField);
  const auto* screen = field ? *reinterpret_cast<uint8_t* const*>(field + kCampScreen) : nullptr;
  const bool narrow = screen && *reinterpret_cast<const uint32_t*>(screen + kScreenNumber) == 2;
  const uint32_t reserve = CountOf(kOffReserve), party = CountOf(kOffParty);
  const int space = rules::FaceSpace(party > reserve ? party - reserve : 0, reserve, others, (narrow ? 1344 : 1920) - kArrows);
  static int s_space = rules::kFaceSpace;
  if (space == s_space) return;
  for (uint8_t at : kSpaces)
    if (!patch::PutByte(addr::kFacesWidth + at, static_cast<uint8_t>(space))) return;
  Log("sub-menus: %u faces in the reserve, %d apart", static_cast<unsigned>(others), space);
  s_space = space;
}

// `who`: 1 fighting, 2 reserve, 4 others of the party, 8 and 16 available to the story, 32 other teams.
// Only the faces of the sub-menus get more people: the team's own screen shows the party alone, and the
// story's formation screens keep the people the story allows.
void ListHook(List* list, uint8_t who) {
  const bool faces = reinterpret_cast<uintptr_t>(__builtin_return_address(0)) == addr::kFacesReserve;
  g_list(list, who);
  if (!faces) return;
  rules::Party shown = Shown();
  for (uint32_t i = 0; list->data && i < list->count; ++i) shown.push_back(list->data[i]);
  rules::Party extras;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    extras = rules::MenuExtras(g_away, shown);
  }
  for (uint16_t id : extras) reinterpret_cast<void (*)(List*, const uint16_t*)>(addr::kListAppend)(list, &id);
  SetSpace(list->count);  // before the rest of the game's function uses it
  static size_t s_last = SIZE_MAX;
  if (s_last != extras.size()) Log("sub-menus: %u people added to the reserve", static_cast<unsigned>(s_last = extras.size()));
}

// --- two people swapped in the team's screen, while the story splits the party in teams ----

using Team = std::vector<uint16_t>;

std::vector<Team> Teams() {
  std::vector<Team> out(kTeamCount);
  for (uint32_t t = 0; t < kTeamCount; ++t) {
    const List& l = *reinterpret_cast<const List*>(Game() + kOffTeams + t * sizeof(List));
    if (l.data && l.count <= 48) out[t].assign(l.data, l.data + l.count);
  }
  return out;
}

// After a swap the game copies the party over the team of its leader: with the player's party, people of the story
// would be gone from their team for good. The teams keep their people; only their order may change.
void KeepTeams(const std::vector<Team>& before) {
  const auto now = Teams();
  for (uint32_t t = 0; t < kTeamCount; ++t) {
    if (rules::SameSet(before[t], now[t])) continue;
    List& l = *reinterpret_cast<List*>(Game() + kOffTeams + t * sizeof(List));
    for (size_t i = 0; i < before[t].size(); ++i)
      if (i < l.count) l.data[i] = before[t][i];
      else reinterpret_cast<void (*)(List*, const uint16_t*)>(addr::kListAppend)(&l, &before[t][i]);
    if (l.count > before[t].size()) l.count = static_cast<uint32_t>(before[t].size());
    Log("team %u of the story kept after a swap", static_cast<unsigned>(t));
  }
}

using SwapFn = uint8_t (*)(uint8_t* screen);
SwapFn g_swap = nullptr;

// The game compares the teams of the two people, then swaps them inside that team: two people who are in none have
// the same "team", -1, and it crashed reading it (0x140241368). They are swapped as when there are no teams.
uint8_t SwapHook(uint8_t* screen) {
  constexpr uint32_t kState = 0x58, kRow = 0x64, kColumn = 0x68, kFirst = 0xF00, kTeams = 0x12B8, kCount = 0x1C88, kIds = 0x1C90;
  const auto at = [&](uint32_t offset) -> uint32_t& { return *reinterpret_cast<uint32_t*>(screen + offset); };
  const uint32_t teams = at(kTeams);
  if (at(kState) != 1 || static_cast<int32_t>(teams) < 0) return g_swap(screen);
  const auto before = Teams();
  const auto inTeam = [&](uint32_t index) {
    const auto* ids = *reinterpret_cast<uint16_t* const*>(screen + kIds);
    if (!ids || index >= at(kCount)) return true;
    for (const Team& t : before)
      if (std::find(t.begin(), t.end(), ids[index]) != t.end()) return true;
    return false;
  };
  const bool alone = !inTeam(at(kFirst)) && !inTeam(at(kRow) + at(kColumn));
  if (alone) at(kTeams) = 0xFFFFFFFF;
  const uint8_t result = g_swap(screen);
  if (alone) at(kTeams) = teams;
  KeepTeams(before);
  return result;
}

}  // namespace

void SetAway(const rules::Party& ids) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_away = ids;
}

bool InstallHooks() {
  static const uint8_t kList[16] = {0x40, 0x53, 0x55, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x45, 0x33, 0xE4};
  if (!g_list) g_list = reinterpret_cast<ListFn>(patch::InstallHook(addr::kCampList, kList, reinterpret_cast<void*>(&ListHook), "sub-menu faces"));
  static const uint8_t kSwap[18] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x68, 0x18, 0x48, 0x89, 0x70, 0x20, 0x57, 0x41, 0x54};
  if (!g_swap) g_swap = reinterpret_cast<SwapFn>(patch::InstallHook(addr::kSwapMembers, kSwap, reinterpret_cast<void*>(&SwapHook), "team swap"));
  return g_list && g_swap;
}

}  // namespace menu
