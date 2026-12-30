#include <windows.h>

#include "characters.h"
#include "enemies.h"
#include "game.h"
#include "game_internal.h"
#include "log.h"

namespace game {
using namespace detail;

namespace {

// Same calls, with the same arguments, as the script instructions 0x48, 0x66 and 0x70 that the
// story runs when somebody joins (docs/NOTES-RE.fr.md).
void* Inv() { return Obj() + kOffInventory; }

template <typename Fn>
Fn At(uintptr_t address) {
  return reinterpret_cast<Fn>(address);
}

uint16_t* Equip(uint16_t id) { return reinterpret_cast<uint16_t*>(Obj() + kOffEquip + id * kEquipStride); }
uint16_t* Orb(uint16_t id) { return reinterpret_cast<uint16_t*>(Obj() + kOffOrb + id * kOrbStride); }
uint8_t* Stats(uint16_t id) { return Obj() + kOffStats + id * kStatsStride; }

// Stats with the new equipment; HP and EP never above the new maximum.
void UpdateStats(uint16_t id) {
  At<void (*)(void*, uint16_t)>(addr::kUpdateStats)(Obj(), id);
  auto* hp = reinterpret_cast<uint32_t*>(Stats(id));
  auto* ep = reinterpret_cast<uint16_t*>(Stats(id) + 8);
  if (hp[0] > hp[1]) hp[0] = hp[1];
  if (ep[0] > ep[1]) ep[0] = ep[1];
}

// The first two u16 of a record in a list of the inventory.
bool Listed(uint32_t list, size_t stride, uint16_t first, uint16_t second, bool anySecond) {
  const uint32_t count = *reinterpret_cast<uint32_t*>(Obj() + list);
  const uint8_t* r = *reinterpret_cast<uint8_t**>(Obj() + list + 8);
  for (uint32_t i = 0; i < count; ++i, r += stride) {
    const auto* v = reinterpret_cast<const uint16_t*>(r);
    if (v[0] == first && (anySecond ? v[1] != 0 : v[1] == second)) return true;
  }
  return false;
}
bool InBag(uint16_t item) { return Listed(kOffBag, 0x20, item, 0, true); }

bool AddItem(uint16_t item) {
  // Straight to the bag function: sorted, but without the "collection" trophies check, so that
  // the mod's gifts never unlock a Steam achievement.
  using Fn = uint32_t (*)(void*, uint16_t, uint16_t, void*, uint8_t sort, uint8_t trophies, uint8_t log);
  At<Fn>(addr::kAddItem)(Inv(), item, 1, Obj() + kOffBag, 1, 0, 1);
  return true;
}

bool GiveAndEquip(uint16_t id, uint16_t item, size_t slot) {
  if (item == 0xFFFF || Equip(id)[slot] != kEmptySlot) return false;
  AddItem(item);
  using Fn = uint8_t (*)(void*, uint16_t, uint16_t, uint16_t);
  if (At<Fn>(addr::kEquip)(Inv(), id, item, 0xFF)) return true;
  Log("kit: char %u cannot wear item %u (left in the bag)", id, item);
  return false;
}

bool SetQuartz(uint16_t id, uint16_t item, uint16_t slot) {
  using Fn = uint8_t (*)(void*, uint16_t, uint16_t, uint16_t);
  if (At<Fn>(addr::kSetQuartz)(Inv(), id, item, slot)) return true;
  Log("kit: quartz %u refused by slot %u of char %u (left in the bag)", item, slot, id);
  return false;
}

bool GiveQuartz(uint16_t id, uint16_t item, uint16_t slot) {
  if (item == kNoItem || slot >= 9 || Orb(id)[slot] != kEmptySlot) return false;
  AddItem(item);
  return SetQuartz(id, item, slot);
}

uint16_t* SlotLevels(uint16_t id) {
  return reinterpret_cast<uint16_t*>(Obj() + kOffSlotLevels + id * kOrbStride);
}
bool OpenSlot(uint16_t id, uint16_t slot) {
  if (SlotLevels(id)[slot]) return false;
  At<void (*)(void*, uint16_t, uint16_t, uint16_t)>(addr::kSetSlotLevel)(Inv(), id, slot, 1);
  return true;
}

// Marks `id` as having received the quartz of the sheet, in the save. False if it was already.
bool MarkQuartzGiven(uint16_t id) {
  if (id < kFirstMarked || id >= kFirstMarked + 16) return false;
  uint16_t& marks = SlotLevels(kMarksChar)[kMarksSlot];
  const uint16_t bit = static_cast<uint16_t>(1u << (id - kFirstMarked));
  if (marks & bit) return false;
  marks |= bit;
  return true;
}

// True if somebody wears `item` in this slot of the orbment.
bool Worn(uint16_t item, uint16_t slot) {
  for (uint16_t id = 0; id < kMaxCharId; ++id)
    if (Orb(id)[slot] == item) return true;
  return false;
}

// The game's rules (its help, I_NOTE_HELP085): the second master quartz is borrowed, from the bag or from
// somebody's first slot, by one person at most, and only its first ability works. If somebody has the one
// of the sheet already: protection from ailments, from death, from magic.
bool GiveSubMaster(const CharInfo& c) {
  const uint16_t* orb = Orb(c.id);
  if (c.subMaster == kNoItem || !SlotLevels(c.id)[1] || orb[1] != kEmptySlot) return false;
  for (uint16_t item : {c.subMaster, uint16_t{3208}, uint16_t{3210}, uint16_t{3203}, uint16_t{3214}}) {
    if (item == orb[0] || Worn(item, 1)) continue;
    if (!InBag(item) && !Worn(item, 0)) AddItem(item);
    return SetQuartz(c.id, item, 1);
  }
  return false;
}

// The quartz of the character sheet, in the empty slots. The sheet gives positions along the orbment's
// lines, as the story's scripts do; the game converts them to slots.
int FillOrbment(const CharInfo& c) {
  uint16_t order[9];
  for (auto& o : order) o = 0xFFFF;
  At<void (*)(void*, uint16_t, uint16_t*, uint16_t*, uint16_t*)>(addr::kSlotOrder)(Inv(), c.id, order, nullptr, nullptr);
  int quartz = 0;
  for (const auto& q : c.quartz) {
    if (!q.item) continue;
    if (q.position >= 9 || order[q.position] >= 9) {
      Log("kit: char %u has no slot at position %u of the lines", c.id, q.position);
      continue;
    }
    OpenSlot(c.id, order[q.position]);
    quartz += GiveQuartz(c.id, q.item, order[q.position]);
  }
  return quartz;
}

}  // namespace

uint16_t Level(uint16_t id) {
  return Ready() && id < kMaxCharId ? *reinterpret_cast<uint16_t*>(Stats(id) + 0x38) : 0;
}

bool NeverSetUp(uint16_t id) {
  if (!Ready() || id >= kMaxCharId) return false;
  return Equip(id)[0] == kEmptySlot && Orb(id)[0] == kEmptySlot;
}

uint16_t ReferenceLevel(const Party& storyParty) {
  if (!Ready()) return 0;
  if (Equip(0)[0] != kEmptySlot) return Level(0);
  uint16_t best = 0;
  for (auto id : storyParty)
    if (id < kMaxCharId && Equip(id)[0] != kEmptySlot && Level(id) > best) best = Level(id);
  return best;
}

bool GiveStarterKit(uint16_t id, const Kit& kit, uint16_t level) {
  const CharInfo* c = FindChar(id);
  if (!c || !NeverSetUp(id)) return false;
  uint8_t* g = Obj();

  if (Level(id) < level)
    At<void (*)(void*, uint16_t, uint16_t, uint8_t)>(addr::kSetLevel)(g, id, level, 0);

  GiveAndEquip(id, kit.weapon, 0);
  GiveAndEquip(id, kit.armor, 1);
  GiveAndEquip(id, kit.boots, 2);

  OpenSlot(id, 0);
  GiveQuartz(id, kit.masterQuartz, 0);
  const int quartz = FillOrbment(*c);
  if (c->group == kGroupEnemy) OpenQuartzSlots(id), GiveSubMaster(*c), MarkQuartzGiven(id);

  // Crafts: those of their level, then the S-craft and the brave order the story teaches apart.
  At<void (*)(void*, uint16_t, uint16_t, void*)>(addr::kLearnByLevel)(Inv(), id, Level(id), nullptr);
  if (c->sCraft) {
    At<void (*)(void*, uint16_t, uint16_t, uint8_t)>(addr::kLearnCraft)(Inv(), id, c->sCraft, 0);
    At<void (*)(void*, uint16_t, uint16_t)>(addr::kSetSCraft)(Inv(), id, c->sCraft);
  }
  if (c->order) At<void* (*)(void*, uint16_t, uint16_t)>(addr::kLearnOrder)(Inv(), id, c->order);

  At<void (*)(void*, uint16_t)>(addr::kUpdateStats)(g, id);
  uint8_t* s = Stats(id);  // full HP and EP with the new equipment, as the game's reset does
  *reinterpret_cast<uint32_t*>(s) = *reinterpret_cast<uint32_t*>(s + 4);
  *reinterpret_cast<uint16_t*>(s + 8) = *reinterpret_cast<uint16_t*>(s + 0xA);

  const auto* crafts = reinterpret_cast<DynArrayU16*>(Obj() + kOffCrafts) + id;
  Log("kit given to char %u: level %u, weapon %u, master quartz %u and %u, %d quartz, %u crafts, HP %u", id, Level(id),
      Equip(id)[0], Orb(id)[0], Orb(id)[1], quartz, crafts->count, *reinterpret_cast<uint32_t*>(s));
  return true;
}

void FillEmptyOrbment(uint16_t id) {
  const CharInfo* c = FindChar(id);
  if (!c || !Ready() || NeverSetUp(id) || !MarkQuartzGiven(id)) return;
  const uint16_t* orb = Orb(id);
  for (uint16_t slot = 2; slot < 9; ++slot)
    if (orb[slot] != kEmptySlot) return;
  const int quartz = FillOrbment(*c);
  GiveSubMaster(*c);
  UpdateStats(id);
  Log("char %u had no quartz: %d given, master quartz %u and %u", id, quartz, orb[0], orb[1]);
}

void LearnBraveOrder(uint16_t id) {
  const CharInfo* c = FindChar(id);
  if (!c || !c->order || !Ready() || NeverSetUp(id) || Listed(kOffOrders, 0x10, c->order, id, false)) return;
  static uint64_t refused = 0;  // once is enough: the game says no when its table or its list has no room
  if (refused >> id & 1) return;
  At<void* (*)(void*, uint16_t, uint16_t)>(addr::kLearnOrder)(Inv(), id, c->order);
  const bool learned = Listed(kOffOrders, 0x10, c->order, id, false);
  if (!learned) refused |= 1ull << id;
  Log("char %u: brave order %u %s", id, c->order, learned ? "learned" : "refused");
}

void GiveOutfits(uint16_t id) {
  const auto* e = enemies::Find(id);
  if (!e || !Ready() || NeverSetUp(id)) return;
  for (size_t i = 0; i < e->outfitCount; ++i) {
    const uint16_t item = e->outfits[i].id;
    if (Equip(id)[5] == item || InBag(item)) continue;
    AddItem(item);
    Log("char %u: outfit %u %s", id, item, InBag(item) ? "given" : "refused");
  }
}

void OpenQuartzSlots(uint16_t id) {
  const CharInfo* c = FindChar(id);
  if (!c || !Ready() || NeverSetUp(id)) return;
  int opened = 0;
  bool second = false;
  for (uint16_t slot = 0; slot < 9; ++slot) {
    if (slot == 1 && !SlotLevels(0)[1]) continue;
    const bool now = OpenSlot(id, slot);
    opened += now;
    second |= now && slot == 1;
  }
  if (second && GiveSubMaster(*c)) UpdateStats(id);
  if (opened) Log("char %u: %d quartz slots opened, second master quartz %u", id, opened, Orb(id)[1]);
}

}  // namespace game
