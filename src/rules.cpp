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

bool IsScene(uint16_t eventKind, const char* function) {
  if (eventKind == kObject || eventKind == kObjectOpen) return !_strnicmp(function, "LP_fishpoint", 12);
  return eventKind != kNone && (eventKind == 0 || eventKind >= 10);
}

}  // namespace rules
