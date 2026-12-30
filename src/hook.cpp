#include "hook.h"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>

#include "addresses.h"
#include "enemies.h"
#include "game_internal.h"
#include "log.h"
#include "patch.h"

namespace hook {
namespace {

using namespace game::detail;

// 48 8B C4 / 55 / 41 54 / 41 55 / 41 56 / 41 57 / 48 8D A8 88 FB FF FF: whole instructions, none
// relative to its own address.
const uint8_t kSyncPrologue[19] = {0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
                                   0x41, 0x57, 0x48, 0x8D, 0xA8, 0x88, 0xFB, 0xFF, 0xFF};
using SyncFn = void (*)(void* field);
SyncFn g_sync = nullptr;  // trampoline to the original
std::mutex g_preloadMu;   // the game may load maps from another thread
game::Party g_preload;
game::Party g_storyParty;
std::atomic<int> g_running{0};

uint16_t IdOf(const uint8_t* actor) { return *reinterpret_cast<const uint16_t*>(actor + kActorCharId); }

void SyncHook(void* field) {
  game::Party extras;
  {
    std::lock_guard<std::mutex> lock(g_preloadMu);
    extras = g_preload;
  }
  // The sync destroys and recreates any model of a listed character that was not made for the
  // party: a character the scene has placed on the map must not be listed because of the mod.
  const auto actors = game::FieldActors();
  extras.erase(std::remove_if(extras.begin(), extras.end(),
                              [&](uint16_t id) {
                                return std::any_of(actors.begin(), actors.end(), [&](uint8_t* a) {
                                  return IdOf(a) == id && a[kActorKind] != 1;
                                });
                              }),
               extras.end());
  ++g_running;
  game::WithPartyExtended(extras, [&] { g_sync(field); });
  --g_running;
  static std::atomic<int> s_lines{0};
  if (s_lines++ < 2000)
    Log("actor sync (thread %lu): %u characters kept loaded, %d party models on the map", GetCurrentThreadId(),
        static_cast<unsigned>(extras.size()), game::PartyActorCount());
}

using TidyFn = void (*)(void* field);
TidyFn g_tidy = nullptr;

// Scenes end with it. It only knows the party's members: somebody of the story kept loaded while the player's
// formation goes without them stayed where the scene had left them, walking on the spot.
void TidyHook(void* field) {
  game::Party story;
  {
    std::lock_guard<std::mutex> lock(g_preloadMu);
    story = g_storyParty;
  }
  const auto actors = game::FieldActors();
  story.erase(std::remove_if(story.begin(), story.end(),
                             [&](uint16_t id) {
                               return std::none_of(actors.begin(), actors.end(), [&](uint8_t* a) { return IdOf(a) == id; }) ||
                                      std::any_of(actors.begin(), actors.end(), [&](uint8_t* a) { return IdOf(a) == id && a[kActorKind] != 1; });
                             }),
              story.end());
  ++g_running;
  game::WithPartyExtended(story, [&] { g_tidy(field); });
  --g_running;
}

using StartMapFn = void* (*)(void* field);
StartMapFn g_startMap = nullptr;
void (*g_beforeMap)() = nullptr;

void* StartMapHook(void* field) {
  if (g_beforeMap) g_beforeMap();
  return g_startMap(field);
}

using SetLeaderFn = bool (*)(void* field, int how, uint16_t id);
SetLeaderFn g_setLeader = nullptr;
uint16_t (*g_story)(uint16_t leader) = nullptr;
constexpr uint16_t kNobody = 0xFFFF;

bool SetLeaderHook(void* field, int how, uint16_t id) {
  constexpr int kOnlyId = 3, kByScript = 4;
  if (!g_story || how == kOnlyId || g_story(id) == kNobody) return g_setLeader(field, how, id);
  bool changed = false;
  game::WithoutReserve([&] {
    changed = g_setLeader(field, how, id);
    // A new map in the middle of a scene gives control to the first active member.
    const uint16_t now = game::FieldLeader(), want = g_story(now);
    const auto actors = game::FieldActors();
    if (want == now || std::none_of(actors.begin(), actors.end(), [&](uint8_t* a) { return IdOf(a) == want; })) return;
    changed |= g_setLeader(field, kByScript, want);
    Log("scene: the game chose %u, control goes to the story's leader %u", now, game::FieldLeader());
  });
  return changed;
}

using CloseGameFn = int (*)(void* game);
CloseGameFn g_closeGame = nullptr;
void (*g_closing)() = nullptr;

int CloseGameHook(void* game) {
  if (g_closing) g_closing();
  // The lock is closed a few instructions later, and each model destroyed after that waits for it.
  // Null is what the game itself uses to destroy models without the lock, when it changes map.
  *reinterpret_cast<void**>(addr::kModelLockOwner) = nullptr;
  return g_closeGame(game);
}

using ChatterFn = uint8_t (*)(void* lines, uint16_t kind);
ChatterFn g_chatter = nullptr;

uint8_t ChatterHook(void* lines, uint16_t kind) {
  constexpr size_t kLine = 0x38, kWho = 0x12, kKind = 0x32;
  const auto* table = *reinterpret_cast<uint8_t**>(game::detail::Obj() + kOffChatter);
  if (!Readable(table, 0x48)) return 0;
  const uint32_t count = *reinterpret_cast<const uint32_t*>(table + 0x38);
  const auto* line = *reinterpret_cast<uint8_t* const*>(table + 0x40);
  if (!Readable(line, count * kLine)) return 0;
  const auto speaks = [&](uint16_t id) {
    for (uint32_t i = 0; i < count; ++i)
      if (*reinterpret_cast<const uint16_t*>(line + i * kLine + kWho) == id &&
          *reinterpret_cast<const uint16_t*>(line + i * kLine + kKind) == kind)
        return true;
    return false;
  };
  const game::Party all = game::ReadParty();
  game::Party kept;
  for (auto id : all)
    if (speaks(id)) kept.push_back(id);
  if (kept.empty()) return 0;
  if (kept.size() == all.size()) return g_chatter(lines, kind);
  uint8_t said = 0;
  game::WithPartyOnly(kept, [&] { said = g_chatter(lines, kind); });
  return said;
}

void GameDebugPrintf(int level, const char* fmt, ...) {
  static char last[512];
  static int lines = 0;
  if (lines > 20000 || !fmt) return;
  char buf[512];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  size_t n = strlen(buf);
  while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) buf[--n] = 0;
  if (!n || strcmp(buf, last) == 0) return;
  memcpy(last, buf, n + 1);
  ++lines;
  Log("[game %d] %s", level, buf);
}

}  // namespace

bool InstallPartyActorHook() {
  if (g_sync) return true;
  g_sync = reinterpret_cast<SyncFn>(
      patch::InstallHook(addr::kSyncPartyActors, kSyncPrologue, reinterpret_cast<void*>(&SyncHook), "actor hook"));
  return g_sync != nullptr;
}

bool InstallTidyHook() {
  static const uint8_t kPrologue[16] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0xD8, 0x08, 0x00, 0x00, 0x48, 0x8B, 0xF9};
  if (!g_tidy)
    g_tidy = reinterpret_cast<TidyFn>(patch::InstallHook(addr::kTidyParty, kPrologue, reinterpret_cast<void*>(&TidyHook), "party tidy hook"));
  return g_tidy != nullptr;
}

bool InstallMapStartHook(void (*before)()) {
  g_beforeMap = before;
  static const uint8_t kPrologue[19] = {0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
                                        0x41, 0x57, 0x48, 0x8D, 0xA8, 0x28, 0xFB, 0xFF, 0xFF};
  if (!g_startMap)
    g_startMap = reinterpret_cast<StartMapFn>(
        patch::InstallHook(addr::kStartMap, kPrologue, reinterpret_cast<void*>(&StartMapHook), "map start hook"));
  return g_startMap != nullptr;
}

bool InstallLeaderHook(uint16_t (*story)(uint16_t leader)) {
  static const uint8_t kPrologue[14] = {0x40, 0x53, 0x55, 0x41, 0x54, 0x41, 0x57, 0x48, 0x81, 0xEC, 0xF8, 0x00, 0x00, 0x00};
  g_story = story;
  if (!g_setLeader)
    g_setLeader = reinterpret_cast<SetLeaderFn>(
        patch::InstallHook(addr::kSetLeader, kPrologue, reinterpret_cast<void*>(&SetLeaderHook), "leader hook"));
  return g_setLeader != nullptr;
}

bool InstallCloseHook(void (*closing)()) {
  static const uint8_t kPrologue[17] = {0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC,
                                        0x20, 0x80, 0xB9, 0x84, 0x05, 0x00, 0x00, 0x00};
  g_closing = closing;
  if (!g_closeGame)
    g_closeGame = reinterpret_cast<CloseGameFn>(
        patch::InstallHook(addr::kCloseGame, kPrologue, reinterpret_cast<void*>(&CloseGameHook), "close hook"));
  return g_closeGame != nullptr;
}

bool InstallChatterHook() {
  static const uint8_t kPrologue[16] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x48, 0x08, 0x57,
                                        0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57};
  if (!g_chatter)
    g_chatter = reinterpret_cast<ChatterFn>(
        patch::InstallHook(addr::kChatter, kPrologue, reinterpret_cast<void*>(&ChatterHook), "battle lines hook"));
  return g_chatter != nullptr;
}

bool InstallGameDebugLog() {
  static const uint8_t kPrologue[15] = {0x48, 0x89, 0x54, 0x24, 0x10, 0x4C, 0x89, 0x44,
                                        0x24, 0x18, 0x4C, 0x89, 0x4C, 0x24, 0x20};
  return patch::InstallHook(addr::kDebugPrintf, kPrologue, reinterpret_cast<void*>(&GameDebugPrintf),
                            "game debug log") != nullptr;
}

void SetPreload(const game::Party& ids, const game::Party& story) {
  std::lock_guard<std::mutex> lock(g_preloadMu);
  g_preload = ids;
  g_storyParty = story;
}

bool SyncRunning() { return g_running != 0; }

bool RefreshFieldActors() {
  if (!g_sync || !game::SyncAllowed() || game::MenuShowsActors()) return false;
  void* field = game::FieldObject();
  if (!field || game::InBattle()) return false;
  SyncHook(field);
  return true;
}

namespace {

// -1 = the list cannot be read.
int HasBattleClips(uint8_t* actor) {
  struct Node {
    Node* next;
    void* unused;
    uint8_t* clip;
  };
  auto* node = *reinterpret_cast<Node**>(actor + kActorClips);
  for (int i = 0; node && i < 1024; ++i, node = node->next) {
    if (!Readable(node, sizeof(Node)) || !Readable(node->clip + 0x40, 8)) return -1;
    const uintptr_t name = *reinterpret_cast<uintptr_t*>(node->clip + 0x40) & ~uintptr_t{1};  // bit 0: not owned
    if (Readable(reinterpret_cast<void*>(name), 9) && memcmp(reinterpret_cast<void*>(name), "BTL_WAIT", 9) == 0) return 1;
  }
  return 0;
}

}  // namespace

void RepairEnemyActors() {
  struct Seen {
    uint8_t* actor;
    uint16_t id;
    int tries;
    bool ok;
  };
  static std::vector<Seen> s_seen;
  static DWORD s_next = 0;
  if (!g_sync || SyncRunning() || game::MenuShowsActors()) return;
  const bool due = static_cast<LONG>(GetTickCount() - s_next) >= 0;
  if (due) s_next = GetTickCount() + 1000;
  std::vector<Seen> now;
  for (auto* a : game::FieldActors()) {
    const uint16_t id = IdOf(a);
    const auto* e = std::find_if(enemies::kEnemies, enemies::kEnemies + enemies::kEnemyCount, [&](const enemies::Enemy& x) { return x.id == id; });
    if (e == enemies::kEnemies + enemies::kEnemyCount || a[kActorKind] != 1 || !Readable(a + kActorClips, 16)) continue;
    Seen s{a, id, 0, false};
    for (const auto& old : s_seen)
      if (old.actor == a && old.id == id) s = old;
    if (due || (!s.ok && !s.tries)) {
      int has = HasBattleClips(a);
      if (has == 0 && s.tries < 3) {
        ++s.tries;
        const uint32_t attached = *reinterpret_cast<uint32_t*>(a + kActorAttached);
        // Init loads the clips and gives the weapon; never twice the weapon.
        reinterpret_cast<void (*)(void*, const char*, bool)>(addr::kRunFunction)(a, attached ? "AniBtlLoad" : "Init", true);
        has = HasBattleClips(a);
        Log("%s had no battle animations: %s (weapon parts: %u, then %u)", e->name, has == 1 ? "loaded" : "still missing", attached,
            *reinterpret_cast<uint32_t*>(a + kActorAttached));
      }
      if (has == 1) s.tries = 0;
      s.ok = has == 1;
    }
    now.push_back(s);
  }
  s_seen = std::move(now);
}

void FlyEnemies(bool scene) {
  constexpr size_t kRegister = 20;  // FLY in tools/enemy_anim.py
  if (!g_sync || SyncRunning() || game::MenuShowsActors() || game::InBattle()) return;
  for (auto* a : game::FieldActors()) {
    const auto* e = enemies::Find(IdOf(a));
    if (!e || strcmp(e->script, "chr032") || a[kActorKind] != 1 || HasBattleClips(a) != 1) continue;
    auto* script = *reinterpret_cast<uint8_t**>(a + kActorScript);
    if (!script || !Readable(script + kScriptRegisters, 32 * 4)) continue;
    uint32_t& fly = reinterpret_cast<uint32_t*>(script + kScriptRegisters)[kRegister];
    const uint32_t want = !scene;
    if (fly == want) continue;
    fly = want;
    if (want) reinterpret_cast<void (*)(void*, const char*, bool)>(addr::kRunFunction)(a, "AniFly", true);
    Log("%s %s", e->name, want ? "floats" : "stays on the ground for the scene");
  }
}

void PutAwayStrays(const game::Party& party) {
  constexpr float kHiddenHeight = 900.0f;  // hidden models are at 1000
  constexpr DWORD kDelay = 1000;           // the game itself may be about to do it
  struct Stray {
    uint8_t* actor;
    DWORD since;
  };
  static std::vector<Stray> s_seen;
  auto* field = static_cast<uint8_t*>(game::FieldObject());
  if (!g_sync || !field || party.empty() || SyncRunning() || game::MenuShowsActors() || game::InBattle()) {
    s_seen.clear();
    return;
  }
  auto* player = *reinterpret_cast<uint8_t**>(field + kFieldPlayer);
  auto* camera = *reinterpret_cast<uint8_t**>(field + kFieldCamera);
  auto* const* followers = reinterpret_cast<uint8_t**>(field + kFieldFollowers);
  std::vector<Stray> now;
  for (auto* a : game::FieldActors()) {
    const uint16_t id = IdOf(a);
    if (!player || a == player || a == camera || a[kActorKind] != 1 || id >= kMaxCharId || id == game::FieldLeader()) continue;
    if (std::find(party.begin(), party.end(), id) != party.end() || std::find(followers, followers + 3, a) != followers + 3) continue;
    const float* at = reinterpret_cast<const float*>(a + kActorPosition);
    if (at[1] >= kHiddenHeight) continue;
    Stray s{a, GetTickCount()};
    for (const auto& old : s_seen)
      if (old.actor == a) s = old;
    if (GetTickCount() - s.since >= kDelay) {
      Log("char %u was left on the map at (%.1f, %.1f, %.1f) without being in the party: put away", id, at[0], at[1], at[2]);
      reinterpret_cast<void (*)(void*, void*)>(addr::kPutAway)(field, a);
      continue;
    }
    now.push_back(s);
  }
  s_seen = std::move(now);
}

bool ChangeLeader(uint16_t id) {
  if (!g_sync || id >= kMaxCharId || game::InBattle()) return false;
  void* field = game::FieldObject();
  if (!field) return false;
  const auto actors = game::FieldActors();
  if (std::none_of(actors.begin(), actors.end(), [&](uint8_t* a) { return IdOf(a) == id; })) return false;
  reinterpret_cast<void (*)(void*, uint16_t)>(addr::kChangeLeader)(field, id);
  return true;
}

bool EnsureLeaderInParty(const game::Party& party) {
  const uint16_t leader = game::FieldLeader();
  if (party.empty() || leader == 0xFFFF) return false;
  for (size_t i = 0; i < party.size() && i < 4; ++i)
    if (party[i] == leader) return false;  // already one of the active members
  Log("controlled character %u not in the active members: control goes to %u", leader, party[0]);
  return ChangeLeader(party[0]);
}

int ReleaseActorsExcept(const game::Party& keep) {
  if (!g_sync || game::InBattle()) return 0;
  auto* field = static_cast<uint8_t*>(game::FieldObject());
  if (!field) return 0;
  const uint16_t leader = game::FieldLeader();
  auto* player = *reinterpret_cast<uint8_t**>(field + kFieldPlayer);
  auto* camera = *reinterpret_cast<uint8_t**>(field + kFieldCamera);

  std::vector<uint8_t*> victims;  // collected first: releasing changes the list
  for (auto* a : game::FieldActors()) {
    if (a == player || a == camera || a[kActorKind] != 1) continue;
    const uint16_t id = IdOf(a);
    if (id >= kMaxCharId || id == leader) continue;
    if (std::find(keep.begin(), keep.end(), id) == keep.end()) victims.push_back(a);
  }
  int released = 0;
  for (auto* a : victims) {
    const auto now = game::FieldActors();  // releasing one may have freed another
    if (std::find(now.begin(), now.end(), a) == now.end()) continue;
    Log("releasing model of char %u (no longer needed)", IdOf(a));
    reinterpret_cast<void (*)(void*, void*)>(addr::kReleaseCharacter)(field, a);
    ++released;
  }
  return released;
}

}  // namespace hook
