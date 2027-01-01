#include "rules.h"

#include <algorithm>
#include <cstring>

namespace rules {

Party ReserveOf(const Party& party) {
  return party.size() > 4 ? Party(party.begin() + 4, party.end()) : Party{};
}

Party Sanitize(const Party& party) {
  Party out;
  for (auto id : party) {
    if (id >= kMaxCharId) continue;
    bool dup = false;
    for (auto o : out) dup |= o == id;
    if (!dup && out.size() < kMaxParty) out.push_back(id);
  }
  return out;
}

bool Consistent(const Party& party, const Party& reserve) {
  if (party.empty() || party.size() > kMaxParty || Sanitize(party) != party) return false;
  // Exactly the members after slot 4 must be in reserve (in any order).
  Party expected = ReserveOf(party);
  if (reserve.size() != expected.size()) return false;
  for (auto id : reserve) {
    bool found = false;
    for (auto e : expected) found |= e == id;
    if (!found) return false;
  }
  return true;
}

bool SameSet(Party a, Party b) {
  std::sort(a.begin(), a.end());
  std::sort(b.begin(), b.end());
  return a == b;
}

uint16_t StandIn(const Party& members, uint16_t asked, uint16_t leader) {
  const auto at = std::find(members.begin(), members.end(), asked);
  const size_t n = members.size();
  if (at == members.end() || n < 2) return kNone;
  const size_t i = static_cast<size_t>(at - members.begin());
  const uint16_t next = members[(i + 1) % n];
  return next == leader ? members[(i + n - 1) % n] : next;
}

uint8_t SettingNow(const uint16_t* moments, size_t count, const uint8_t* settings, const uint8_t* storyFlags) {
  while (count--)
    if (storyFlags[moments[count] / 8] >> (moments[count] % 8) & 1) return settings[count];
  return 0;
}

bool IsScene(uint16_t eventKind, const char* function) {
  if (eventKind == kObject || eventKind == kObjectOpen) return !_strnicmp(function, "LP_fishpoint", 12);
  return eventKind != kNone && (eventKind == 0 || eventKind >= 10);
}

Party MenuExtras(const Party& away, const Party& shown) {
  Party all = shown;
  for (uint16_t id : away) {
    if (all.size() >= kMenuRoom) break;
    if (id < kMaxCharId && std::find(all.begin(), all.end(), id) == all.end()) all.push_back(id);
  }
  return Party(all.begin() + shown.size(), all.end());
}

int FacesWidth(size_t fighting, size_t reserve, size_t others, int space) {
  const auto group = [&](size_t n, int least) { return std::max(static_cast<int>(n) * space, least); };
  return group(fighting, 160) + (reserve ? group(reserve, 116) + 30 : 0) + (others ? group(others, 116) + 30 : 0);
}

int FaceSpace(size_t fighting, size_t reserve, size_t others, int room) {
  int space = kFaceSpace;
  while (space > 40 && FacesWidth(fighting, reserve, others, space) > room) --space;
  return space;
}

int MasterQuartzLevel(int level) {
  return level >= 52 ? 7 : level >= 45 ? 6 : level >= 35 ? 5 : level >= 25 ? 4 : level >= 15 ? 3 : 2;
}

uint16_t Accessory(uint16_t family, int level) {
  return static_cast<uint16_t>(family + (level >= kLateLevel ? 2 : level >= 35 ? 1 : 0));
}

std::vector<uint16_t> SecondQuartzOrder(uint16_t sheet) {
  static const uint16_t kProtection[] = {3208, 3210, 3203, 3214};
  static const uint16_t kArts[] = {3223, 3215, 3221, 3212, 3225};
  static const uint16_t kBlows[] = {3222, 3227, 3216, 3226, 3220, 3218, 3217, 3206, 3213, 3201, 3202};
  static const uint16_t kAnyone[] = {3205, 3211, 3224, 3200, 3219, 3204, 3209, 3207};
  std::vector<uint16_t> out{sheet};
  const auto add = [&](const auto& list) {
    for (uint16_t item : list)
      if (std::find(out.begin(), out.end(), item) == out.end()) out.push_back(item);
  };
  const bool arts = std::find(std::begin(kArts), std::end(kArts), sheet) != std::end(kArts);
  add(kProtection);
  if (arts) add(kArts); else add(kBlows);
  add(kAnyone);
  if (arts) add(kBlows); else add(kArts);
  return out;
}

Party MostRecent(const Party& ids, const Party& recent) {
  Party out;
  for (const Party* from : {&ids, &recent})
    for (uint16_t id : *from)
      if (id < kMaxCharId && std::find(out.begin(), out.end(), id) == out.end()) out.push_back(id);
  return out;
}

}  // namespace rules
