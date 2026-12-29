#include "game.h"

#include <windows.h>

#include <cstdio>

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

}  // namespace game
