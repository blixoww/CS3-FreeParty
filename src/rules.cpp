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

uint16_t FormationKey(Party formation) {
  std::sort(formation.begin(), formation.end());
  uint32_t h = 2166136261u;
  for (uint16_t id : formation) h = (h ^ id) * 16777619u;
  return static_cast<uint16_t>(h ^ (h >> 16));
}

// 28 bits: who is in it; 4 + 3 times 5 bits: the first ones and the reserve, 31 = nobody; 16: the formation; 1: always set.
StoryMark PackStory(const Party& party, const Party& reserve, const Party& formation) {
  uint64_t low = 0, high = 0;
  if (party.empty()) return {};
  for (uint16_t id : party) {
    if (id >= kStoryIds) return {};
    low |= 1ull << id;
  }
  for (size_t i = 0; i < 7; ++i) {
    const Party& from = i < 4 ? party : reserve;
    const size_t at = i < 4 ? i : i - 4;
    const uint64_t id = at < from.size() && from[at] < kStoryIds ? from[at] : 31;
    low |= id << (28 + 5 * i);
  }
  high = 1 | static_cast<uint64_t>(FormationKey(formation)) << 1;
  low |= high << 63;
  high >>= 1;
  return {static_cast<uint16_t>(low), static_cast<uint16_t>(low >> 16), static_cast<uint16_t>(low >> 32),
          static_cast<uint16_t>(low >> 48), static_cast<uint16_t>(high)};
}

bool UnpackStory(const StoryMark& mark, Party* party, Party* reserve, uint16_t* formation) {
  const uint64_t low = mark[0] | static_cast<uint64_t>(mark[1]) << 16 | static_cast<uint64_t>(mark[2]) << 32 | static_cast<uint64_t>(mark[3]) << 48;
  Party first, kept;
  if (!(low >> 63)) return false;
  for (size_t i = 0; i < 7; ++i) {
    const uint16_t id = low >> (28 + 5 * i) & 31;
    if (id == 31) continue;
    if (id >= kStoryIds || !(low >> id & 1)) return false;  // not something PackStory wrote
    (i < 4 ? first : kept).push_back(id);
  }
  if (first.empty()) return false;
  Party all = MostRecent(first, kept);
  if (all.size() != first.size() + kept.size()) return false;
  Party rest;
  for (uint16_t id = 0; id < kStoryIds; ++id)
    if (low >> id & 1) rest.push_back(id);
  *party = MostRecent(all, rest);
  *reserve = kept;
  *formation = mark[4];
  return true;
}

Links Remember(const Links& known, const Links& now, const Party& fighting, bool chosen) {
  const auto fights = [&](uint16_t id) { return std::find(fighting.begin(), fighting.end(), id) != fighting.end(); };
  Links out = now;
  for (const auto& l : known)
    if (std::find(now.begin(), now.end(), l) == now.end() && !(chosen && fights(l.first) && fights(l.second)) && out.size() < kMaxLinks)
      out.push_back(l);
  return out;
}

Links MissingLinks(const Links& known, const Links& now, const Party& fighting) {
  Party free;
  for (uint16_t id : fighting)
    if (std::none_of(now.begin(), now.end(), [&](const auto& l) { return l.first == id || l.second == id; })) free.push_back(id);
  Links out;
  for (const auto& l : known) {
    const auto a = std::find(free.begin(), free.end(), l.first), b = std::find(free.begin(), free.end(), l.second);
    if (a == free.end() || b == free.end() || a == b) continue;
    *a = *b = kNone;
    out.push_back(l);
  }
  return out;
}

}  // namespace rules
