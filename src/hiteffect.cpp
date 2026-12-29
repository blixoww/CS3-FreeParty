#include "hiteffect.h"

#include <cstring>

#include "enemies.h"
#include "game.h"
#include "game_internal.h"
#include "log.h"

namespace hiteffect {
namespace {

using game::detail::Readable;

// Loaded effect: name with its extension, then its elements (0x270 bytes each).
constexpr uint32_t kCount = 0x30, kElements = 0x38, kEffectSize = 0x48;
constexpr uint32_t kElementSize = 0x270, kFlags = 0x34, kScale = 0x128, kColour = 0x148, kHit = 0x228;
constexpr uint32_t kHasHit = 4;     // in kFlags
constexpr uint32_t kKeySize = 0x30;  // 8 floats (values, then their random range), time
// Hit record: u16 shape, u16 kind, 2 floats, u32 flags.
constexpr uint16_t kCharged = 1000;  // what the party's charged attacks have: sure advantage
constexpr uint32_t kChargedFlags = 0xC0;
constexpr const char* kNormalName = "Atk951_0.eff";
constexpr const char* kChargedName = "ATK951_0.eff";

template <class T>
T& At(uint8_t* p, uint32_t offset) {
  return *reinterpret_cast<T*>(p + offset);
}

// Gives the first `n` values of every key of a track; true if something changed.
bool SetKeys(uint8_t* element, uint32_t track, int n, float value) {
  const uint32_t count = At<uint32_t>(element, track);
  auto* keys = At<uint8_t*>(element, track + 8);
  if (!count || count > 16 || !Readable(keys, count * kKeySize)) return false;
  bool changed = false;
  for (uint32_t i = 0; i < count; ++i)
    for (int k = 0; k < n; ++k) {
      float& f = At<float>(keys, i * kKeySize + 4 * k);
      changed |= f != value;
      f = value;
    }
  return changed;
}

}  // namespace

Result Dress(uint8_t* effect) {
  if (!Readable(effect, kEffectSize)) return Result::kNotOurs;
  const bool charged = !strncmp(reinterpret_cast<char*>(effect), kChargedName, 16);
  if (!charged && strncmp(reinterpret_cast<char*>(effect), kNormalName, 16)) return Result::kNotOurs;
  auto** elements = At<uint8_t**>(effect, kElements);
  if (At<uint32_t>(effect, kCount) != 2 || !Readable(elements, 2 * sizeof(void*))) return Result::kNotOurs;
  uint8_t *root = elements[0], *hit = elements[1];
  if (!Readable(root, kElementSize) || !Readable(hit, kElementSize) || strncmp(reinterpret_cast<char*>(root), "particle0", 16) ||
      strncmp(reinterpret_cast<char*>(hit), "hit", 16) || !(At<uint32_t>(hit, kFlags) & kHasHit))
    return Result::kNotOurs;
  auto* record = At<uint8_t*>(hit, kHit);
  if (!Readable(record, 0x20)) return Result::kNotOurs;
  // The visible part: transparent, and of a steady size because the blow follows it.
  bool changed = SetKeys(root, kColour, 4, 0.0f);
  changed |= SetKeys(root, kScale, 3, 1.0f);
  if (charged && At<uint16_t>(record, 2) != kCharged) {
    At<uint16_t>(record, 2) = kCharged;
    At<uint32_t>(record, 0xC) = kChargedFlags;
    changed = true;
  }
  return changed ? Result::kDressed : Result::kAlready;
}

void Update() {
  using namespace game::detail;
  for (auto* a : game::FieldActors()) {
    const auto* e = enemies::Find(*reinterpret_cast<uint16_t*>(a + kActorCharId));
    if (!e || a[kActorKind] != 1 || !Readable(a + kActorEffects, kActorEffectCount * sizeof(void*))) continue;
    for (uint32_t id : {kHitEffectId, kHitEffectId + 1})
      if (auto* effect = At<uint8_t*>(a, kActorEffects + (id - kActorFirstEffect) * sizeof(void*)))
        if (Dress(effect) == Result::kDressed) Log("field attack of %s: %s blow ready", e->name, id == kHitEffectId ? "normal" : "charged");
  }
}

}  // namespace hiteffect
