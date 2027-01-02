#include "game.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <tuple>

#include "game_internal.h"
#include "log.h"
#include "patch.h"

namespace game {
namespace detail {

bool Readable(const void* p, size_t n) {
  if (!p) return false;
  const uintptr_t first = reinterpret_cast<uintptr_t>(p);
  const uintptr_t last = first + (n ? n - 1 : 0);
  if (last < first) return false;
  char byte;
  SIZE_T got = 0;
  for (uintptr_t page = first;; page = (page | 0xFFF) + 1) {
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(page), &byte, 1, &got) || got != 1)
      return false;
    if ((page | 0xFFF) >= last) return true;
  }
}

}  // namespace detail

using namespace detail;

namespace {

alignas(16) uint16_t g_partyBuf[32];
alignas(16) uint16_t g_reserveBuf[32];
uint32_t g_clearedFollowers[2] = {};  // bit per character id

DynArrayU16* Array(uint32_t off) { return reinterpret_cast<DynArrayU16*>(Obj() + off); }
uint32_t* Flags(uint16_t id) { return reinterpret_cast<uint32_t*>(Obj() + kOffFlags) + id; }

Party ReadArray(uint32_t off) {
  Party out;
  if (!Obj()) return out;
  const DynArrayU16* arr = Array(off);
  if (!arr->count || arr->count > 32 || !Readable(arr->data, arr->count * 2)) return out;
  out.assign(arr->data, arr->data + arr->count);
  return out;
}

// The previous buffer, if the game owns it, is not freed: a few bytes, once per change.
void WriteArray(uint32_t off, uint16_t* buf, const Party& ids) {
  DynArrayU16* arr = Array(off);
  const size_t n = ids.size() < 32 ? ids.size() : 32;
  for (size_t i = 0; i < 32; ++i) buf[i] = i < n ? ids[i] : 0xFFFF;
  if (n == 0) {
    *arr = {0, 0, nullptr};  // an empty array is all zero in the game too
    return;
  }
  *arr = {static_cast<uint32_t>(n), 1, buf};
}

}  // namespace

bool CheckVersion(std::string* why) {
  for (const auto& s : addr::kCode) {
    if (!Readable(reinterpret_cast<void*>(s.address), s.size) ||
        !patch::Matches(s.address, reinterpret_cast<const uint8_t*>(s.bytes), s.size)) {
      char msg[64];
      snprintf(msg, sizeof(msg), "signature mismatch at 0x%llX", static_cast<unsigned long long>(s.address));
      if (why) *why = msg;
      return false;
    }
  }
  return true;
}

bool Ready() { return Obj() != nullptr; }

Party ReadParty() { return ReadArray(kOffParty); }
Party ReadReserve() { return ReadArray(kOffReserve); }

void WriteParty(const Party& party, const Party& reserve, bool fromGame) {
  if (!Ready()) return;
  if (fromGame) {
    // Putting back exactly what the game itself had: no filtering.
    if (party.empty() || party.size() > 32 || reserve.size() > 32) return;
    WriteArray(kOffParty, g_partyBuf, party);
    WriteArray(kOffReserve, g_reserveBuf, reserve);
    return;
  }
  // Refuse anything that would put the game in a state it never produces itself.
  const Party p = rules::Sanitize(party);
  if (p.empty()) {
    Log("WriteParty refused: empty/invalid party");
    return;
  }
  Party r;
  for (auto id : reserve)
    for (auto q : p)
      if (q == id) r.push_back(id);
  if (!rules::Consistent(p, r)) r = rules::ReserveOf(p);
  WriteArray(kOffParty, g_partyBuf, p);
  WriteArray(kOffReserve, g_reserveBuf, r);
}

namespace {
uint16_t* StoryMarkSlots() { return reinterpret_cast<uint16_t*>(Obj() + kOffSlotLevels + kMarksChar * kOrbStride); }
}  // namespace

bool ReadStory(Party* party, Party* reserve, uint16_t* formation) {
  if (!Ready()) return false;
  rules::StoryMark mark;
  static_assert(std::tuple_size<rules::StoryMark>::value == kStoryMarkSlots && kStoryMarkSlots <= kHealingMarksSlot, "room in the save");
  std::copy_n(StoryMarkSlots(), mark.size(), mark.begin());
  return rules::UnpackStory(mark, party, reserve, formation);
}

void WriteStory(const Party& party, const Party& reserve, const Party& formation) {
  if (!Ready()) return;
  const rules::StoryMark mark = rules::PackStory(party, reserve, formation);
  std::copy(mark.begin(), mark.end(), StoryMarkSlots());
}

Party StoryCast(const Party& team) {
  const Party now = ReadParty();
  Party story, reserve, available;
  uint16_t formation = 0;
  if (now.empty()) return {};
  if (ReadStory(&story, &reserve, &formation)) return story;
  for (uint16_t id = 0; id < rules::kStoryIds; ++id)
    if (*Flags(id) & kFlagAvailable) available.push_back(id);
  const bool byTheStory = std::all_of(now.begin(), now.end(), [&](uint16_t id) {
    return std::find(available.begin(), available.end(), id) != available.end();
  });
  return byTheStory && !rules::SameSet(now, rules::Sanitize(team)) ? Party{} : available;
}

Party ReadFighting() {
  if (!Ready()) return {};
  for (uint32_t t = 0; t < kTeamCount; ++t)
    if (Array(kOffTeams + t * sizeof(DynArrayU16))->count) return {};
  const Party reserve = ReadReserve();
  Party out;
  for (uint16_t id : ReadParty())
    if (id < kMaxCharId && out.size() < 4 && std::find(reserve.begin(), reserve.end(), id) == reserve.end()) out.push_back(id);
  return out;
}

namespace {
uint8_t* LinkObject() {
  auto* links = Ready() ? *reinterpret_cast<uint8_t**>(Obj() + kOffLinks) : nullptr;
  return Readable(links, kLinkPartner + 2 * kMaxCharId) ? links : nullptr;
}
}  // namespace

rules::Links ReadLinks(const Party& fighting) {
  rules::Links out;
  const uint8_t* links = LinkObject();
  if (!links) return out;
  const auto* partner = reinterpret_cast<const uint16_t*>(links + kLinkPartner);
  for (uint16_t id : fighting)
    if (id < partner[id] && partner[id] < kMaxCharId && partner[partner[id]] == id &&
        std::find(fighting.begin(), fighting.end(), partner[id]) != fighting.end())
      out.push_back({id, partner[id]});
  std::sort(out.begin(), out.end());
  return out;
}

bool SetLink(uint16_t a, uint16_t b) {
  uint8_t* links = LinkObject();
  if (!links) return false;
  reinterpret_cast<uint32_t (*)(void*, uint16_t, uint16_t, uint8_t, uint8_t, uint8_t)>(addr::kSetLink)(links, a, b, 0, 0xFF, 0);
  return reinterpret_cast<const uint16_t*>(links + kLinkPartner)[a] == b;
}

bool MenuOpen() { return Ready() && (*reinterpret_cast<uint32_t*>(Obj() + kOffMode) & kModeMenu); }

void ClearFollowers(const Party& party) {
  if (!Ready()) return;
  for (auto id : party) {
    if (id >= kMaxCharId || !(*Flags(id) & kFlagFollower)) continue;
    *Flags(id) &= ~kFlagFollower;
    g_clearedFollowers[id / 32] |= 1u << (id % 32);
    Log("char %u only followed the party: made playable", id);
  }
}

void RestoreFollowers() {
  if (!Ready()) return;
  for (uint16_t id = 0; id < kMaxCharId; ++id)
    if (g_clearedFollowers[id / 32] & (1u << (id % 32))) *Flags(id) |= kFlagFollower;
  g_clearedFollowers[0] = g_clearedFollowers[1] = 0;
}

void ForgetFollowers() { g_clearedFollowers[0] = g_clearedFollowers[1] = 0; }

namespace {
// The party list replaced by `list` (32 at most, kept in `buf`) while fn runs.
void WithPartyList(const Party& list, uint16_t (&buf)[32], const std::function<void()>& fn) {
  DynArrayU16* arr = Array(kOffParty);
  const DynArrayU16 saved = *arr;
  for (size_t i = 0; i < 32; ++i) buf[i] = i < list.size() ? list[i] : 0xFFFF;
  *arr = {static_cast<uint32_t>(list.size()), 1, buf};
  fn();
  // Only if the sync left it alone (it only reads it): never overwrite a newer party.
  if (arr->data == buf) *arr = saved;
}
}  // namespace

void WithPartyExtended(const Party& extras, const std::function<void()>& fn) {
  // The game reads at most 32 members there (0x1402CBE20).
  static uint16_t buf[32];
  if (!Obj()) return fn();
  Party all = ReadParty();
  if (all.empty()) return fn();  // title screen / no save: nothing to extend
  const size_t before = all.size();
  for (auto id : extras) {
    if (id >= kMaxCharId || all.size() >= 30) continue;
    bool dup = false;
    for (auto a : all) dup |= a == id;
    if (!dup) all.push_back(id);
  }
  if (all.size() == before) return fn();
  WithPartyList(all, buf, fn);
}

void WithPartyOnly(const Party& kept, const std::function<void()>& fn) {
  static uint16_t buf[32];
  if (!Obj()) return fn();
  WithPartyList(kept, buf, fn);
}

void* FieldObject() {
  uint8_t* obj = Obj();
  if (!obj) return nullptr;
  uint8_t* field = *reinterpret_cast<uint8_t**>(obj + kOffField);
  if (!field || !Readable(field + kFieldActorCount, 0x10) || !Readable(field + kFieldPlayer, 0x10) ||
      !Readable(field + kFieldLeaderId, kFieldEnd - kFieldLeaderId))
    return nullptr;
  return field;
}

std::vector<uint8_t*> FieldActors() {
  std::vector<uint8_t*> out;
  auto* field = static_cast<uint8_t*>(FieldObject());
  if (!field) return out;
  const uint32_t n = *reinterpret_cast<uint32_t*>(field + kFieldActorCount);
  auto** list = *reinterpret_cast<uint8_t***>(field + kFieldActorList);
  if (!n || n > kMaxActors || !Readable(list, n * sizeof(void*))) return out;
  for (uint32_t i = 0; i < n; ++i)
    if (list[i] && Readable(list[i] + kActorCharId, 8)) out.push_back(list[i]);
  return out;
}

int MissingFieldActors(const Party& party) {
  const auto actors = FieldActors();
  if (actors.empty()) return -1;
  int missing = 0;
  for (size_t i = 0; i < party.size() && i < 4; ++i) {
    bool found = false;
    for (auto* a : actors) found |= *reinterpret_cast<uint16_t*>(a + kActorCharId) == party[i];
    missing += !found;
  }
  return missing;
}

int PartyActorCount() {
  if (!FieldObject()) return -1;
  int count = 0;
  for (auto* a : FieldActors()) count += a[kActorKind] == 1;
  return count;
}

bool InBattle() {
  auto* field = static_cast<uint8_t*>(FieldObject());
  if (!field) return false;
  auto* battle = *reinterpret_cast<uint8_t**>(field + kFieldBattle);
  return battle && Readable(battle + kBattleState, 4) && *reinterpret_cast<uint32_t*>(battle + kBattleState) != 0;
}

bool SkipModeLesson(const Party& party) {
  if (!Ready() || !InBattle()) return false;
  auto* battle = *reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(FieldObject()) + kFieldBattle);
  constexpr uint32_t kLesson = 15;                      // btl0015
  constexpr uint32_t kSteps[] = {0x3BF, 0x3C0, 0x3C1};  // explained, mode changed, all said: the enemy can die
  if (!Readable(battle + kBattleNumber, 4) || *reinterpret_cast<uint32_t*>(battle + kBattleNumber) != kLesson) return false;
  const auto hasMode = reinterpret_cast<bool (*)(void*, uint16_t)>(addr::kHasSecondMode);
  for (size_t i = 0; i < party.size() && i < 4; ++i)
    if (hasMode(Obj(), party[i])) return false;
  uint8_t* flags = Obj() + kOffStoryFlags;
  bool changed = false;
  for (const uint32_t f : kSteps) {
    changed |= !(flags[f / 8] >> (f % 8) & 1);
    flags[f / 8] |= static_cast<uint8_t>(1 << (f % 8));
  }
  return changed;
}

bool SyncAllowed() {
  return Ready() && !(*reinterpret_cast<uint32_t*>(Obj() + kOffMode) & 0x1000);
}

bool MenuShowsActors() {
  auto* field = static_cast<uint8_t*>(FieldObject());
  if (!field) return false;
  for (const auto& s : kScreens) {
    auto* screen = *reinterpret_cast<uint8_t**>(field + s.object);
    if (screen && Readable(screen + s.offset, 4) && *reinterpret_cast<uint32_t*>(screen + s.offset) != s.none) return true;
  }
  return false;
}

void WithoutReserve(const std::function<void()>& fn) {
  if (!Obj()) return fn();
  DynArrayU16* arr = Array(kOffReserve);
  const uint32_t count = arr->count;
  arr->count = 0;
  fn();
  if (!arr->count) arr->count = count;
}

uint16_t FieldLeader() {
  auto* field = static_cast<uint8_t*>(FieldObject());
  return field ? *reinterpret_cast<uint16_t*>(field + kFieldLeaderId) : 0xFFFF;
}

uint16_t ControlledCharId() {
  auto* field = static_cast<uint8_t*>(FieldObject());
  if (!field) return 0xFFFF;
  uint8_t* actor = *reinterpret_cast<uint8_t**>(field + kFieldPlayer);
  return Readable(actor + kActorCharId, 2) && actor ? *reinterpret_cast<uint16_t*>(actor + kActorCharId) : 0xFFFF;
}

uint16_t EventKind() {
  auto* field = static_cast<uint8_t*>(FieldObject());
  return field ? *reinterpret_cast<uint16_t*>(field + kFieldEventKind) : rules::kNone;
}

std::string EventFunction() {
  auto* name = static_cast<char*>(FieldObject()) + kFieldScriptName;
  return FieldObject() && Readable(name, 0x30) ? std::string(name, strnlen(name, 0x2F)) : std::string();
}

bool ObjectInReach::operator==(const ObjectInReach& o) const {
  return !strcmp(name, o.name) && offered == o.offered && balloon == o.balloon && free == o.free && held == o.held &&
         scriptRuns == o.scriptRuns && person == o.person && mode == o.mode && (visible == 1.0f) == (o.visible == 1.0f);
}

bool FindObjectInReach(ObjectInReach& out) {
  auto* field = static_cast<uint8_t*>(FieldObject());
  if (!field || !Readable(field + kFieldPoints, 0x10) || !Readable(field + kFieldScriptRuns, 4) || !Readable(field + kFieldBalloon, 2)) return false;
  auto* me = *reinterpret_cast<uint8_t**>(field + kFieldPlayer);
  const uint32_t n = *reinterpret_cast<uint32_t*>(field + kFieldPoints);
  auto** points = *reinterpret_cast<uint8_t***>(field + kFieldPoints + 8);
  if (!me || !Readable(me + kActorPosition, 12) || !Readable(me + kActorVisible, 4) || !Readable(me + kActorState, 2) || !n || n > 0x800 ||
      !Readable(points, n * sizeof(void*)))
    return false;
  const auto* at = reinterpret_cast<const float*>(me + kActorPosition);
  float best = 1e9f;
  uint32_t found = n;
  for (uint32_t i = 0; i < n; ++i) {
    if (!points[i] || !Readable(points[i], 0x78) || !(points[i][0x6C] & 1)) continue;
    const auto* p = reinterpret_cast<const float*>(points[i] + 0x40);
    const float radius = *reinterpret_cast<const float*>(points[i] + 0x68), dx = at[0] - p[0], dy = at[1] - p[1], dz = at[2] - p[2];
    const float d = dx * dx + dy * dy + dz * dz;
    if (dy > -2.0f && dy < 2.0f && d < radius * radius && d < best) best = d, found = i;
  }
  if (found == n) return false;
  out = {};
  for (int k = 0; k < 31 && points[found][0x20 + k] >= 32 && points[found][0x20 + k] < 127; ++k) out.name[k] = static_cast<char>(points[found][0x20 + k]);
  out.type = *reinterpret_cast<uint16_t*>(points[found] + 0x6E);
  out.offered = *reinterpret_cast<uint16_t*>(field + kFieldNearPoint) == found;
  out.balloon = (*reinterpret_cast<uint16_t*>(field + kFieldBalloon) & 3) == 1;
  out.free = field[kFieldFree] != 0;
  out.held = field[kFieldHeld] != 0;
  out.scriptRuns = *reinterpret_cast<uint32_t*>(field + kFieldScriptRuns) != 0;
  out.person = *reinterpret_cast<uint16_t*>(field + kFieldNearChar);
  out.state = *reinterpret_cast<uint16_t*>(me + kActorState);
  out.mode = *reinterpret_cast<uint32_t*>(Obj() + kOffMode);
  out.visible = *reinterpret_cast<float*>(me + kActorVisible);
  return true;
}

}  // namespace game
