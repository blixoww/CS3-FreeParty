#include "menu.h"

#include <windows.h>

#include <algorithm>
#include <mutex>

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

}  // namespace

void SetAway(const rules::Party& ids) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_away = ids;
}

bool InstallHooks() {
  static const uint8_t kList[16] = {0x40, 0x53, 0x55, 0x41, 0x54, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x45, 0x33, 0xE4};
  if (!g_list) g_list = reinterpret_cast<ListFn>(patch::InstallHook(addr::kCampList, kList, reinterpret_cast<void*>(&ListHook), "sub-menu faces"));
  return g_list != nullptr;
}

}  // namespace menu
