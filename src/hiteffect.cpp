#include "hiteffect.h"

#include <cmath>
#include <cstring>

#include "enemies.h"
#include "game.h"
#include "game_internal.h"
#include "log.h"
#include "patch.h"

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

uint16_t BreakForce(uint16_t force, uint16_t health, uint16_t kinds) {
  constexpr uint16_t kNever = 1000;
  return kinds & 0xF && health < kNever && force < health ? health : force;
}

namespace {

using HitBreakableFn = uint64_t (*)(uint8_t* field, uint8_t* object, uint16_t force, float* at);
HitBreakableFn g_hitBreakable = nullptr;

// Only called by the field attack of the controlled character (0x1402B03F0).
uint64_t HitBreakableHook(uint8_t* field, uint8_t* object, uint16_t force, float* at) {
  using namespace game::detail;
  auto* player = *reinterpret_cast<uint8_t**>(field + kFieldPlayer);
  const auto* e = player ? enemies::Find(At<uint16_t>(player, kActorCharId)) : nullptr;
  if (e) {
    const uint16_t health = At<uint16_t>(object, kBreakHealth), kinds = At<uint16_t>(object, kBreakKinds);
    const uint16_t now = BreakForce(force, health, kinds);
    if (now != force) Log("%s breaks an obstacle: force %u instead of %u (kind of attack asked %u)", e->name, now, force, kinds);
    force = now;
  }
  return g_hitBreakable(field, object, force, at);
}

}  // namespace

bool InstallBreakHook() {
  static const uint8_t kPrologue[18] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57};
  if (!g_hitBreakable)
    g_hitBreakable = reinterpret_cast<HitBreakableFn>(patch::InstallHook(addr::kHitBreakable, kPrologue, reinterpret_cast<void*>(&HitBreakableHook), "obstacle hook"));
  return g_hitBreakable != nullptr;
}

bool AimAt(const float* from, float yaw, const float* to, float& angle, float& distance) {
  constexpr float kPi = 3.14159265f, kReach = 8.0f, kCone = kPi / 3;  // the blow reaches about 7
  const float x = to[0] - from[0], z = to[2] - from[2];
  distance = std::sqrt(x * x + z * z);
  if (!(distance > 0.1f && distance < kReach) || std::fabs(to[1] - from[1]) > 3.0f) return false;
  angle = std::atan2(x, z);  // yaw 0 looks along +z (0x1400FEF50)
  return std::fabs(std::remainder(angle - yaw, 2 * kPi)) <= kCone;
}

void FaceTarget() {
  using namespace game::detail;
  constexpr uint16_t kShooters[] = {28, 34, 37, 39};  // shot=True in tools/make_enemies.py
  constexpr uint16_t kAttacking = 0x66;
  constexpr uint8_t kMonster = 2;
  static uint8_t* s_last = nullptr;  // attack already dealt with
  const auto actors = game::FieldActors();
  const uint16_t id = game::ControlledCharId();
  uint8_t* me = nullptr;
  for (auto* a : actors)
    if (*reinterpret_cast<uint16_t*>(a + kActorCharId) == id && a[kActorKind] == 1) me = a;
  bool shooter = false;
  for (auto s : kShooters) shooter |= s == id;
  if (!me || !shooter || game::InBattle() || !Readable(me + kActorPosition, 0x24) || !Readable(me + kActorState, 2) ||
      !Readable(me + kActorAngles2, 0x2C) || At<uint16_t>(me, kActorState) != kAttacking) {
    s_last = nullptr;
    return;
  }
  if (s_last == me) return;
  s_last = me;
  float best = 1e9f, turn = 0.0f;
  for (auto* a : actors) {
    float angle, distance;
    if (a[kActorKind] != kMonster || !Readable(a + kActorPosition, 12) || (a[kActorHidden] & 0x41) || (a[kActorGone] & 2) ||
        !AimAt(&At<float>(me, kActorPosition), At<float>(me, kActorAngles2 + 4), &At<float>(a, kActorPosition), angle, distance) ||
        distance >= best)
      continue;
    best = distance;
    turn = angle;
  }
  if (best > 1e8f) return;
  for (uint32_t o : {kActorAngles, kActorAngles2, kActorAngles3}) At<float>(me, o + 4) = turn;
  Log("field attack of %u: turned to a monster %.1f away", id, best);
}

}  // namespace hiteffect
