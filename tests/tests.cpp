// Offline tests of the parts that do not need the game: party rules, character sheet, .ini, hook.
#include <windows.h>

#include <cstdio>
#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <vector>

#include "aniscript.h"
#include "characters.h"
#include "config.h"
#include "enemies.h"
#include "hiteffect.h"
#include "patch.h"
#include "rules.h"

using rules::Party;
static int g_failed = 0, g_run = 0;
#define CHECK(x) (++g_run, (x) ? (void)0 : (void)(++g_failed, printf("FAILED %s:%d %s\n", __FILE__, __LINE__, #x)))

static void Rules() {
  CHECK((rules::Sanitize({0, 0, 48, 16, 0xFFFF, 3}) == Party{0, 16, 3}));
  CHECK(rules::Sanitize({0, 1, 2, 3, 4, 5, 6, 7, 8}).size() == rules::kMaxParty);
  CHECK(rules::ReserveOf({0, 1, 2, 3}).empty());
  CHECK((rules::ReserveOf({0, 1, 2, 3, 4, 5}) == Party{4, 5}));
  CHECK((rules::MostRecent({5, 6}, {6, 7, 5, 99}) == Party{5, 6, 7}));
  // The story's party kept in the save.
  {
    const Party party = {0, 3, 5, 8, 1, 13, 7, 10, 15, 4, 11, 6, 2}, reserve = {1, 13, 7}, mine = {34, 40, 35, 43, 37, 41, 39};
    Party p, r;
    uint16_t key = 0;
    CHECK(rules::UnpackStory(rules::PackStory(party, reserve, mine), &p, &r, &key));
    CHECK((p == Party{0, 3, 5, 8, 1, 13, 7, 2, 4, 6, 10, 11, 15}) && r == reserve);
    CHECK(key == rules::FormationKey({39, 34, 40, 35, 43, 37, 41}) && key != rules::FormationKey({34, 40, 35, 43, 37, 41, 38}));
    CHECK(rules::UnpackStory(rules::PackStory({0}, {}, {0, 34}), &p, &r, &key) && p == Party{0} && r.empty());
    CHECK(rules::UnpackStory(rules::PackStory({27, 0, 26}, {}, {1}), &p, &r, &key) && (p == Party{27, 0, 26}));
    CHECK(!rules::UnpackStory(rules::PackStory({}, {}, mine), &p, &r, &key) && !rules::UnpackStory(rules::PackStory(mine, {}, mine), &p, &r, &key));
    CHECK(!rules::UnpackStory({}, &p, &r, &key) && !rules::UnpackStory({1, 1, 1, 1, 1}, &p, &r, &key) &&
          !rules::UnpackStory({0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}, &p, &r, &key));
  }
  // Combat links: remembered, put back when both fight again, forgotten when the player cuts them.
  {
    using rules::Links;
    const Links known = {{0, 10}, {34, 40}, {37, 41}, {34, 37}};
    CHECK((rules::MissingLinks(known, {}, {34, 37, 40, 41}) == Links{{34, 40}, {37, 41}}));
    CHECK((rules::MissingLinks(known, {{34, 41}}, {34, 37, 40, 41}).empty()));
    CHECK((rules::MissingLinks(known, {}, {34, 37, 0}) == Links{{34, 37}}));
    CHECK((rules::Remember(known, {{34, 41}}, {34, 37, 40, 41}, true) == Links{{34, 41}, {0, 10}}));
    CHECK((rules::Remember(known, {{0, 11}}, {0, 10, 11, 13}, false) == Links{{0, 11}, {0, 10}, {34, 40}, {37, 41}, {34, 37}}));
    CHECK((rules::Remember(known, {{0, 10}}, {0, 10}, true) == known));
    Links many;
    for (uint16_t i = 0; i < 40; ++i) many = rules::Remember(many, {{i, 47}}, {i, 47}, false);
    CHECK(many.size() == rules::kMaxLinks && many.front().first == 39);
  }
  // Sub-menus: never more than 25 faces, whatever the story's party and the number of characters.
  CHECK((rules::MenuExtras({3, 40, 3, 0, 99}, {0, 1}) == Party{3, 40}));
  for (size_t shown = 0; shown < 30; ++shown) {
    Party in, all;
    for (uint16_t i = 0; i < 48; ++i) all.push_back(i);
    for (uint16_t i = 0; i < shown; ++i) in.push_back(i);
    const size_t extra = rules::MenuExtras(all, in).size();
    CHECK(shown >= rules::kMenuRoom ? extra == 0 : shown + extra == rules::kMenuRoom);
  }
  // Faces of the sub-menus: the game's space while they fit, never wider than the screen.
  CHECK(rules::FacesWidth(4, 3, 18, 60) == 1560 && rules::FaceSpace(4, 3, 18, 1796) == 60);
  for (size_t others = 0; others <= 18; ++others) {
    const int space = rules::FaceSpace(4, 3, others, 1220);
    CHECK(space <= 60 && space >= 44 && rules::FacesWidth(4, 3, others, space) <= 1220);
    CHECK(space == 60 || rules::FacesWidth(4, 3, others, space + 1) > 1220);
  }
  // Better quartz: each replaces one that is no longer in the sheet by one that is.
  for (const auto& b : kBetterQuartz) {
    const CharInfo* c = FindChar(b.id);
    int before = 0, after = 0;
    for (const auto& q : c->quartz) before += q.item == b.before, after += q.item == b.after;
    CHECK(c->group == kGroupEnemy && before == 0 && after == 1);
  }
  for (const auto& b : kHealingQuartz) {
    const CharInfo* c = FindChar(b.id);
    int before = 0, after = 0;
    for (const auto& q : c->quartz) before += q.item == b.before, after += q.item == b.after;
    CHECK(c->group == kGroupEnemy && before == 0 && after == 1);
  }
  // Accessories: two of different families for each enemy, better with the level.
  std::set<uint16_t> dressed;
  for (const auto& a : kAccessories)
    CHECK(FindChar(a.id)->group == kGroupEnemy && dressed.insert(a.id).second && a.first != a.second);
  CHECK(dressed.size() == 16);
  CHECK(rules::Accessory(kOcher, 10) == 635 && rules::Accessory(kOcher, 35) == 636 && rules::Accessory(kDark, 53) == 649);
  // Second master quartz: the 28 of the game, each once; all the enemies who fit beside 14 already lent get one.
  std::set<uint16_t> lent = {3200, 3201, 3202, 3203, 3205, 3206, 3208, 3209, 3211, 3212, 3213, 3215, 3222, 3227};
  int served = 0;
  for (const auto& c : kChars) {
    if (c.group != kGroupEnemy) continue;
    const auto order = rules::SecondQuartzOrder(c.subMaster);
    const std::set<uint16_t> all(order.begin(), order.end());
    CHECK(order.front() == c.subMaster && order.size() == 28 && all.size() == 28 && *all.begin() == 3200 && *all.rbegin() == 3227);
    for (uint16_t item : order)
      if (item != c.masterQuartz && lent.insert(item).second) { ++served; break; }
  }
  CHECK(served == 14 && lent.size() == 28);
  CHECK(rules::MasterQuartzLevel(1) == 2 && rules::MasterQuartzLevel(45) == 6 && rules::MasterQuartzLevel(99) == 7);
  CHECK(rules::Consistent({0, 1, 2, 3, 4}, {4}));
  CHECK(!rules::Consistent({0, 1, 2, 3, 4}, {}));
  CHECK(!rules::Consistent({}, {}));
  CHECK(rules::SameSet({1, 2}, {2, 1}) && !rules::SameSet({1, 2}, {1, 3}));
}

static void Aim() {
  const float me[3] = {1, 0, 1}, ahead[3] = {1, 0, 5}, side[3] = {3, 0, 3}, behind[3] = {1, 0, -3}, remote[3] = {1, 0, 12};
  float angle, distance;
  CHECK(hiteffect::AimAt(me, 0, ahead, angle, distance) && std::fabs(angle) < 1e-4f && std::fabs(distance - 4) < 1e-4f);
  CHECK(hiteffect::AimAt(me, 0, side, angle, distance) && std::fabs(angle - 0.785398f) < 1e-4f);
  CHECK(!hiteffect::AimAt(me, 0, behind, angle, distance) && hiteffect::AimAt(me, 3.1f, behind, angle, distance));
  CHECK(hiteffect::AimAt(me, -3.1f, behind, angle, distance));  // across the turn of the angle
  CHECK(!hiteffect::AimAt(me, 0, remote, angle, distance));
  CHECK(hiteffect::BreakForce(0, 3, 2) == 3 && hiteffect::BreakForce(1, 3, 2) == 3);  // a cracked pillar of Einhel Keep
  CHECK(hiteffect::BreakForce(0, 1, 0) == 0);                                          // a switch: nothing asked, nothing changed
  CHECK(hiteffect::BreakForce(3, 0, 0) == 3 && hiteffect::BreakForce(5, 3, 2) == 5);
  CHECK(hiteffect::BreakForce(0, 1000, 2) == 0);  // cannot be broken
}

static void Scenes() {
  // Somebody of the formation whom the story wants elsewhere on the map: who has control instead.
  CHECK(rules::StandIn({0, 12, 10}, 12, 12) == 10 && rules::StandIn({12, 0, 10}, 12, 12) == 0 && rules::StandIn({0, 10, 12}, 12, 12) == 0);
  CHECK(rules::StandIn({0, 12, 10}, 12, 0) == 10 && rules::StandIn({0, 12, 10}, 12, 10) == 0);  // the player's buttons, both ways
  CHECK(rules::StandIn({0, 12}, 12, 0) == 0 && rules::StandIn({12}, 12, 12) == rules::kNone && rules::StandIn({0, 10}, 12, 0) == rules::kNone);
  {
    const uint16_t moments[] = {3, 9, 20};
    const uint8_t settings[] = {1, 0, 4};
    uint8_t flags[3] = {};
    CHECK(rules::SettingNow(moments, 3, settings, flags) == 0);
    flags[0] = 1 << 3;
    CHECK(rules::SettingNow(moments, 3, settings, flags) == 1);
    flags[1] = 1 << 1;
    CHECK(rules::SettingNow(moments, 3, settings, flags) == 0);  // there earlier, gone now
    flags[2] = 1 << 4;
    CHECK(rules::SettingNow(moments, 3, settings, flags) == 4 && rules::SettingNow(moments, 0, settings, flags) == 0);
  }
  CHECK(rules::IsScene(0, "EV_00_01_00") && rules::IsScene(0, "LP_switch_r") && rules::IsScene(10, "TK_Enter"));
  CHECK(rules::IsScene(21, "LP_FISHPOINT_00") && rules::IsScene(21, "LP_fishpoint01"));
  CHECK(!rules::IsScene(20, "LP_tbox") && !rules::IsScene(21, "LP_tbox") && !rules::IsScene(20, ""));
  CHECK(!rules::IsScene(4, "EV_DoJump") && !rules::IsScene(rules::kNone, ""));
}

static void Characters() {
  std::set<uint16_t> ids, weapons, quartz;
  for (const auto& c : kChars) {
    CHECK(c.id < rules::kMaxCharId && ids.insert(c.id).second && FindChar(c.id) == &c);
    CHECK(FindCharByName(c.name) == &c);
    CHECK(weapons.insert(c.weapon).second);
    // One each, but for the enemies who share the one of a member of the same school or style, and the Cold Steel IV ones.
    CHECK(quartz.insert(c.masterQuartz).second || (c.id == 33 && c.masterQuartz == 3202) || (c.id == 38 && c.masterQuartz == 3218) ||
          (c.id == 40 && c.masterQuartz == 3210) || (c.id == 41 && c.masterQuartz == 3205));
    // t_magic: 50 ids per character from 2000, S-craft at +20, brave order at +30.
    if (c.group != kGroupEnemy) CHECK(c.order / 50 * 50 == c.order - 30 && (c.sCraft == 0 || c.sCraft == c.order - 10));
    uint16_t last = 1;
    for (const auto& q : c.quartz) {
      if (!q.item) break;
      CHECK(q.position > last && q.position < 9 && q.item >= 3300 && q.item < 3700);
      last = q.position;
    }
  }
  CHECK(ids.size() == 41);
}

static void Ini() {
  wchar_t dir[MAX_PATH];
  GetTempPathW(MAX_PATH, dir);
  const std::wstring ini = std::wstring(dir) + L"cs3fp-test.ini";
  FILE* f = _wfopen(ini.c_str(), L"w");
  CHECK(f != nullptr);
  if (!f) return;
  fputs("[General]\nTeam = Rean, Aurelia, Nobody, Rean, 3\nLanguage = fr\nPriority = Mine\n"
        "[Preset.Boss]\nTeam = Claire, Lechter\n[State]\nGameParty = 0,10,11\n[Kits]\nTio = 1,2,3,4\n", f);
  fclose(f);
  ConfigSetPath(ini);
  const Config c = ConfigLoad();
  CHECK((c.team == Party{0, 16, 3}));
  CHECK(c.language == L"fr" && c.priorityMine && c.giveStarterKit && c.raiseLevel && !c.preloadAll);
  CHECK(c.presets.count(L"Boss") && (c.presets.at(L"Boss") == Party{23, 24}));
  CHECK((c.lastGameParty == Party{0, 10, 11}));
  CHECK(KitFor(c, 21).weapon == 1 && KitFor(c, 21).masterQuartz == 4);
  CHECK(KitFor(c, 16).weapon == 1450 && KitFor(c, 16).armor == 414);
  DeleteFileW(ini.c_str());
}

// A real detour on a page laid out like the game's function: same prologue, then a body that
// undoes it and returns a constant.
static int g_detoured = 0;
static int (*g_original)(void*) = nullptr;
static int Detour(void* p) {
  ++g_detoured;
  return g_original(p) + 1;
}
static void Hook() {
  static const uint8_t kPrologue[19] = {0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56,
                                        0x41, 0x57, 0x48, 0x8D, 0xA8, 0x88, 0xFB, 0xFF, 0xFF};
  static const uint8_t kBody[] = {0x41, 0x5F, 0x41, 0x5E, 0x41, 0x5D, 0x41, 0x5C, 0x5D,  // pops
                                  0xB8, 41, 0, 0, 0, 0xC3};                             // return 41
  auto* code = static_cast<uint8_t*>(VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
  CHECK(code != nullptr);
  if (!code) return;
  memcpy(code, kPrologue, sizeof(kPrologue));
  memcpy(code + sizeof(kPrologue), kBody, sizeof(kBody));
  auto fn = reinterpret_cast<int (*)(void*)>(code);
  CHECK(fn(nullptr) == 41);
  g_original = reinterpret_cast<int (*)(void*)>(
      patch::InstallHook(reinterpret_cast<uintptr_t>(code), kPrologue, reinterpret_cast<void*>(&Detour), "test"));
  CHECK(g_original != nullptr);
  if (!g_original) return;
  CHECK(fn(nullptr) == 42 && g_detoured == 1);
  CHECK(patch::Matches(reinterpret_cast<uintptr_t>(code), kPrologue, sizeof(kPrologue)));  // still "original"
  code[64] = 0x90;
  CHECK(!patch::InstallHook(reinterpret_cast<uintptr_t>(code) + 64, kPrologue, nullptr, "refused"));
}

// Enemy sheets, and their animation scripts extended by the mod's own code. `game` is the game's
// folder; `out`, if given, receives the results for tests/check_scripts.py. `pack`: the scripts of the
// Cold Steel IV pack (tools/cs4_pack.py scripts <folder>), for the sheets that go with it.
void Enemies(const enemies::Enemy* list, size_t count, const char* game, const char* out, const char* pack) {
  std::set<int> crafts, second;
  for (size_t i = 0; i < count; ++i) {
    const auto& e = list[i];
    CHECK((e.model != nullptr) == (pack != nullptr || list == enemies::kCs4Enemies));
    const CharInfo* c = FindChar(e.id);
    CHECK(c && c->group == kGroupEnemy && c->weapon == e.weapon.id);
    if (!c) continue;
    bool sCraft = !c->sCraft;
    for (size_t k = 0; k < e.craftCount; ++k) {
      CHECK(crafts.insert(e.crafts[k].id).second);
      sCraft |= e.crafts[k].id == c->sCraft;
    }
    CHECK(sCraft);
    // Second master quartz: a normal one (the EX ones and Aurelia's and Olivier's are theirs), not their first.
    CHECK(c->subMaster >= 3200 && c->subMaster < 3228 && c->subMaster != c->masterQuartz &&
          second.insert(c->subMaster).second);  // the game lends one to one person only
    CHECK(e.order && c->order == e.order->id && crafts.insert(e.order->id).second && c->quartz[6].item);
    for (size_t k = 0; k < e.outfitCount; ++k)
      CHECK(crafts.insert(e.outfits[k].id).second && e.outfits[k].id > 1500 && e.outfits[k].id < 1600 && !strncmp(e.outfits[k].model, "C_CHR", 5));
    bool lent = e.order->base == 2032;  // Rean's Divine Song, learned later in the story
    for (const auto& m : kChars) lent |= m.group != kGroupEnemy && m.order == e.order->base;
    CHECK(lent && e.order->cost >= 1 && e.order->cost <= 5 && e.order->turns >= 4 && e.order->turns <= 12);
    for (uint16_t from : {e.donor, e.stats, e.field}) CHECK(FindChar(from) && FindChar(from)->group != kGroupEnemy);
    for (int fr = 0; (e.model ? pack : game) && fr < 2; ++fr) {
      char path[1024];
      if (e.model) snprintf(path, sizeof(path), "%s/%s.dat", pack, e.script);
      else snprintf(path, sizeof(path), "%s/data/scripts/ani/%s/%s.dat", game, fr ? "dat_fr" : "dat_en", e.script);
      FILE* f = fopen(path, "rb");
      CHECK(f != nullptr);
      if (!f) continue;
      std::vector<uint8_t> script(1 << 20);
      script.resize(fread(script.data(), 1, script.size(), f));
      fclose(f);
      const auto grown = aniscript::Extend(script.data(), e);
      CHECK(grown.size() > script.size() + e.codeSize);
      script[script.size() / 2] ^= 1;  // somebody else's version of the file is left alone
      CHECK(aniscript::Extend(script.data(), e).empty());
      if (!out) continue;
      snprintf(path, sizeof(path), "%s/%s%s_%s.dat", out, e.script, e.model ? "cs4" : "", fr ? "fr" : "en");
      f = fopen(path, "wb");
      CHECK(f && fwrite(grown.data(), 1, grown.size(), f) == grown.size());
      if (f) fclose(f);
    }
  }
}

// The blow of the field attack: an effect as the game loads it, from the game's own file.
static void HitEffect(const char* game) {
  static uint8_t effect[0x48], root[0x270], hit[0x270], scale[4 * 0x30], colour[0x30], record[0x20];
  static uint8_t* elements[] = {root, hit};
  const auto put = [](uint8_t* p, uint32_t at, auto v) { memcpy(p + at, &v, sizeof(v)); };
  const auto real = [](const uint8_t* p, uint32_t at) { float f; memcpy(&f, p + at, 4); return f; };
  const auto make = [&](const char* name) {
    memset(effect, 0, sizeof(effect));
    strcpy(reinterpret_cast<char*>(effect), name);
    strcpy(reinterpret_cast<char*>(root), "particle0");
    strcpy(reinterpret_cast<char*>(hit), "hit");
    put(effect, 0x30, uint32_t{2}), put(effect, 0x38, &elements[0]);
    put(root, 0x128, uint32_t{4}), put(root, 0x130, &scale[0]), put(root, 0x148, uint32_t{1}), put(root, 0x150, &colour[0]);
    put(hit, 0x34, uint32_t{5}), put(hit, 0x228, &record[0]);
    for (int i = 0; i < 4; ++i) put(scale, i * 0x30, 0.2f), put(scale, i * 0x30 + 32, 0.1f * i);
    put(colour, 12, 1.0f), put(record, 2, uint16_t{0}), put(record, 0xC, uint32_t{0x80});
  };
  using hiteffect::Dress;
  using hiteffect::Result;
  make("atk951_0.eff");  // the scene's own copy
  CHECK(Dress(effect) == Result::kNotOurs && real(colour, 12) == 1.0f);
  make("Atk951_0.eff");
  CHECK(Dress(effect) == Result::kDressed && Dress(effect) == Result::kAlready);
  CHECK(real(colour, 12) == 0.0f && real(scale, 0x30) == 1.0f && real(scale, 0x30 + 32) == 0.1f);
  CHECK(record[2] == 0 && record[0xC] == 0x80);
  make("ATK951_0.eff");
  CHECK(Dress(effect) == Result::kDressed && Dress(effect) == Result::kAlready);
  CHECK(record[2] == (1000 & 0xFF) && record[3] == 1000 >> 8 && record[0xC] == 0xC0);
  hit[0x34] = 1;  // another version of the file, without its hit
  CHECK(Dress(effect) == Result::kNotOurs);
  CHECK(Dress(nullptr) == Result::kNotOurs);
  if (!game) return;
  FILE* f = fopen((std::string(game) + "/data/effects/battle/atk951_0.eff").c_str(), "rb");
  CHECK(f != nullptr);
  if (!f) return;
  static uint8_t d[4096];
  CHECK(fread(d, 1, sizeof(d), f) == 1396);
  fclose(f);
  CHECK(!strcmp(reinterpret_cast<char*>(d + 0x24), "particle0") && !strcmp(reinterpret_cast<char*>(d + 0x318), "hit"));
  CHECK(d[0x34C] == 5 && d[0x554] == 0x80 && real(d, 0x470) == 4.0f);
}

int main(int argc, char** argv) {
  const char *game = argc > 1 ? argv[1] : nullptr, *out = argc > 2 ? argv[2] : nullptr;
  Enemies(enemies::kEnemies, enemies::kEnemyCount, game, out, nullptr);
  Enemies(enemies::kCs4Enemies, enemies::kCs4EnemyCount, game, out, argc > 3 ? argv[3] : nullptr);
  CHECK(aniscript::LoadPack(L"C:\\nowhere") == 0 && enemies::kEnemyCount == 12);
  for (uint16_t id : {40, 41, 42, 43}) CHECK(!enemies::Find(id));
  // With a fifth argument, the pack is installed in the game and must be accepted.
  if (argc > 4) {
    const std::string dir = argv[1];
    CHECK(aniscript::LoadPack(std::wstring(dir.begin(), dir.end())) == 4);
    for (uint16_t id : {40, 41, 42, 43}) CHECK(enemies::Find(id) && enemies::Find(id)->model);
    printf("Cold Steel IV files accepted, %u failed\n", static_cast<unsigned>(g_failed));
    return g_failed != 0;
  }
  enemies::UseCs4(enemies::kCs4Enemies[0]);
  CHECK(enemies::Find(42) && enemies::Find(42)->model && !enemies::Find(43));
  for (size_t i = 0; i < enemies::kCs4EnemyCount; ++i) enemies::UseCs4(enemies::kCs4Enemies[i]);
  CHECK(enemies::kEnemyCount == 12 + enemies::kCs4EnemyCount && enemies::Find(40)->model && enemies::Find(41)->model);
  Rules();
  Scenes();
  Aim();
  Characters();
  Ini();
  Hook();
  HitEffect(argc > 1 ? argv[1] : nullptr);
  printf("%d checks, %d failed\n", g_run, g_failed);
  return g_failed != 0;
}
