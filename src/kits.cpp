#include <windows.h>

#include "characters.h"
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

bool GiveQuartz(uint16_t id, uint16_t item, uint16_t slot) {
  if (item == 0xFFFF || slot >= 9 || Orb(id)[slot] != kEmptySlot) return false;
  AddItem(item);
  using Fn = uint8_t (*)(void*, uint16_t, uint16_t, uint16_t);
  if (At<Fn>(addr::kSetQuartz)(Inv(), id, item, slot)) return true;
  Log("kit: quartz %u refused by slot %u of char %u (left in the bag)", item, slot, id);
  return false;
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

  // Orbment: the kit gives positions along the orbment's lines, as the story's scripts do;
  // the game converts them to slots.
  uint16_t order[9];
  for (auto& o : order) o = 0xFFFF;
  At<void (*)(void*, uint16_t, uint16_t*, uint16_t*, uint16_t*)>(addr::kSlotOrder)(Inv(), id, order, nullptr, nullptr);
  const auto open = At<void (*)(void*, uint16_t, uint16_t, uint16_t)>(addr::kSetSlotLevel);
  open(Inv(), id, 0, 1);
  GiveQuartz(id, kit.masterQuartz, 0);
  int quartz = 0;
  for (const auto& q : c->quartz) {
    if (!q.item || q.position >= 9 || order[q.position] >= 9) continue;
    open(Inv(), id, order[q.position], 1);
    quartz += GiveQuartz(id, q.item, order[q.position]);
  }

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
  Log("kit given to char %u: level %u, weapon %u, master quartz %u, %d quartz, %u crafts, HP %u", id, Level(id),
      Equip(id)[0], Orb(id)[0], quartz, crafts->count, *reinterpret_cast<uint32_t*>(s));
  return true;
}

void OpenQuartzSlots(uint16_t id) {
  if (!Ready() || id >= kMaxCharId || NeverSetUp(id)) return;
  const auto levels = [](uint16_t c) { return reinterpret_cast<uint16_t*>(Obj() + kOffSlotLevels + c * kOrbStride); };
  int opened = 0;
  for (uint16_t slot = 0; slot < 9; ++slot) {
    if (levels(id)[slot] || (slot == 1 && !levels(0)[1])) continue;
    At<void (*)(void*, uint16_t, uint16_t, uint16_t)>(addr::kSetSlotLevel)(Inv(), id, slot, 1);
    ++opened;
  }
  if (opened) Log("char %u: %d quartz slots opened", id, opened);
}

}  // namespace game
