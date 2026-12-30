#include "tables.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>

#include "enemies.h"
#include "game.h"
#include "game_internal.h"
#include "log.h"
#include "portraits.h"

namespace tables {
using namespace game::detail;
using enemies::Craft;
using enemies::Enemy;

namespace {

// Objects of G holding the .tbl files (docs/NOTES-RE.fr.md). In each, lists of fixed-size records.
constexpr uint32_t kItemsEn = 0x20D960, kItemsFr = 0x20D968, kMagic = 0x20D970, kNames = 0x20D9B8, kCharData = 0x20D9D0,
                   kStatus = 0x20D9D8, kOrbs = 0x20D9F8, kLinks = 0x20DA08, kSlotCosts = 0x20DA88, kModels = 0x20D9F0, kVoices = 0x20D988;
constexpr uint32_t kObjects[] = {kItemsEn, kItemsFr, kMagic, kNames, kCharData, kStatus, kOrbs, kLinks, kSlotCosts, kModels, kVoices};
constexpr size_t kObjectCount = sizeof(kObjects) / sizeof(kObjects[0]);
constexpr uint32_t kItemIndex = 0x58;  // record* by item id
constexpr uint32_t kMaxItem = 0x1387;
constexpr uint32_t kNoItem = 9999;
constexpr size_t kItemSize = 0xD0, kMagicSize = 0xB8, kOrderSize = 0x58;

struct List {  // the game frees `data` only if notOwned is 0
  uint32_t count;
  uint32_t notOwned;
  uint8_t* data;
};

uint8_t* Object(uint32_t off) { return *reinterpret_cast<uint8_t**>(Obj() + off); }
uint16_t U16(const uint8_t* p) { return *reinterpret_cast<const uint16_t*>(p); }
template <typename T>
void Put(uint8_t* p, T v) {
  memcpy(p, &v, sizeof(v));
}

uint8_t* Alloc(size_t n) {
  return static_cast<uint8_t*>(VirtualAlloc(nullptr, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
}

// The game's strings are pointers whose low bit says "not mine, never free" (readers use
// p - (p & 1)). Ours are never freed: a table reload costs a few KB.
uint64_t Text(const char* s) {
  constexpr size_t kPool = 0x10000;
  static uint8_t* pool = nullptr;
  static size_t used = kPool;
  const size_t n = (strlen(s) + 2) & ~static_cast<size_t>(1);
  if (used + n > kPool) {
    pool = Alloc(kPool);
    used = 0;
    if (!pool) {
      used = kPool;
      return 0;
    }
  }
  uint8_t* p = pool + used;
  memcpy(p, s, strlen(s) + 1);
  used += n;
  return reinterpret_cast<uint64_t>(p) | 1;
}
const char* Str(const uint8_t* field) {
  const uint64_t v = *reinterpret_cast<const uint64_t*>(field) & ~1ull;
  return v && Readable(reinterpret_cast<const void*>(v), 1) ? reinterpret_cast<const char*>(v) : "";
}
// A copied record shares its strings with the original: the copy must not own them.
void Borrow(uint8_t* record, std::initializer_list<size_t> fields) {
  for (size_t f : fields) {
    uint64_t v;
    memcpy(&v, record + f, 8);
    if (v) Put<uint64_t>(record + f, v | 1);
  }
}

// The list at `object` + `off`, or null if it does not look like one.
List* ListAt(uint32_t object, uint32_t off, size_t stride) {
  uint8_t* o = Object(object);
  if (!o || !Readable(o + off, sizeof(List))) return nullptr;
  auto* l = reinterpret_cast<List*>(o + off);
  return l->count && l->count <= 8192 && Readable(l->data, l->count * stride) ? l : nullptr;
}

// One grown copy of a list: records are appended, then the game is given the new array at once.
class Growing {
 public:
  Growing(uint32_t object, uint32_t off, size_t stride, size_t extra) : list_(ListAt(object, off, stride)), stride_(stride) {
    if (!list_) return;
    n_ = list_->count;
    room_ = n_ + extra;
    data_ = Alloc(room_ * stride);
    if (data_) memcpy(data_, list_->data, n_ * stride);
  }
  bool ok() const { return data_ != nullptr; }
  size_t size() const { return n_; }
  uint8_t* at(size_t i) const { return data_ + i * stride_; }
  bool Has(uint16_t id) const {
    for (size_t i = 0; i < n_; ++i)
      if (U16(at(i)) == id) return true;
    return false;
  }
  void Forget(uint16_t id) {
    for (size_t i = 0; i < n_; ++i)
      if (U16(at(i)) == id) memmove(at(i), at(i + 1), (--n_ - i) * stride_), --i;
  }
  uint8_t* Add(const uint8_t* source) {
    if (n_ >= room_) return nullptr;
    memcpy(at(n_), source, stride_);
    return at(n_++);
  }
  // Copies every record of character `from` for character `to`.
  template <typename Fix>
  bool Clone(uint16_t from, uint16_t to, Fix fix) {
    if (Has(to)) return true;
    const size_t before = n_;
    for (size_t i = 0; i < before; ++i) {
      if (U16(at(i)) != from) continue;
      uint8_t* r = Add(at(i));
      if (!r) return false;
      Put<uint16_t>(r, to);
      fix(r);
    }
    return n_ > before;
  }
  void Commit() {
    list_->data = data_;  // same records first: right with the old count too
    list_->notOwned = 1;
    list_->count = static_cast<uint32_t>(n_);
  }

 private:
  List* list_;
  size_t stride_, n_ = 0, room_ = 0;
  uint8_t* data_ = nullptr;
};

bool g_missing[64] = {};  // by character id: something could not be added, never put that one in the party

void Miss(const Enemy& e, const char* what) {
  Log("tables: %s of %s could not be added", what, e.name);
  if (e.id < 64) g_missing[e.id] = true;
}

// `fill` is called for each enemy; false = the game has nothing to copy from, that enemy is left out.
template <typename Fill>
bool Grow(const char* what, uint32_t object, uint32_t off, size_t stride, size_t extra, Fill fill) {
  Growing g(object, off, stride, extra * enemies::kEnemyCount);
  if (!g.ok()) {
    Log("tables: %s not found", what);
    return false;
  }
  for (size_t i = 0; i < enemies::kEnemyCount; ++i)
    if (!fill(g, enemies::kEnemies[i])) Miss(enemies::kEnemies[i], what);
  g.Commit();
  return true;
}

void FillEffects(uint8_t* r, const enemies::Effect (&effects)[4]) {
  for (int i = 0; i < 5; ++i) {
    const enemies::Effect fx = i < 4 ? effects[i] : enemies::Effect{};
    const uint32_t v[4] = {fx.type, fx.v1, fx.v2, 0};
    memcpy(r + 0x2C + 16 * i, v, 16);
  }
}

void FillCraft(uint8_t* r, const Enemy& e, const Craft& c, int fr) {
  Put<uint16_t>(r, c.id);
  Put<uint16_t>(r + 2, e.id);
  Put<uint16_t>(r + 4, c.order);
  Put<uint64_t>(r + 0x10, Text(c.name[fr]));
  Put<uint64_t>(r + 0x18, Text(c.text[fr]));
  FillEffects(r, c.effects);
  r[0x7C] = c.shape;
  Put<float>(r + 0x80, c.range);
  r[0x84] = c.area;
  r[0x95] = c.delay;
  Put<uint16_t>(r + 0x96, c.breakPower);
  r[0x98] = c.unbalance;
  Put<uint16_t>(r + 0xA0, c.cp);
  Put<uint64_t>(r + 0xA8, Text(c.animation));
  r[0xB1] = 1;  // known from level 1
}

bool AddCrafts(int fr) {
  size_t most = 0;
  for (size_t i = 0; i < enemies::kEnemyCount; ++i)
    if (enemies::kEnemies[i].craftCount > most) most = enemies::kEnemies[i].craftCount;
  return Grow("crafts", kMagic, 0x38, kMagicSize, most + 1, [&](Growing& g, const Enemy& e) {
    for (size_t i = 0; i < e.craftCount; ++i) {
      const Craft& c = e.crafts[i];
      if (g.Has(c.id)) continue;
      const uint8_t* base = nullptr;
      for (size_t k = 0; k < g.size() && !base; ++k)
        if (U16(g.at(k)) == c.base && g.at(k)[0x99] == 0) base = g.at(k);
      uint8_t* r = base ? g.Add(base) : nullptr;
      if (!r) return false;
      FillCraft(r, e, c, fr);
    }
    const enemies::Order& o = *e.order;
    if (g.Has(o.id)) return true;
    const uint8_t* base = nullptr;
    for (size_t k = 0; k < g.size() && !base; ++k)
      if (U16(g.at(k)) == o.base) base = g.at(k);
    uint8_t* r = base ? g.Add(base) : nullptr;
    if (!r) return false;
    Put<uint16_t>(r, o.id);
    Put<uint16_t>(r + 2, e.id);
    Put<uint16_t>(r + 4, static_cast<uint16_t>(0x20 + (&e - enemies::kEnemies)));  // place, after the game's 1 to 0x1F
    Put<uint64_t>(r + 0x10, Text(o.name[fr]));
    Put<uint64_t>(r + 0x18, Text(o.text[fr]));
    FillEffects(r, o.effects);
    Put<uint16_t>(r + 0xA0, o.cost);
    Borrow(r, {0xA8});
    return true;
  });
}

// What a brave order does while it lasts: { id, 5 x { type, value, ... }, turns }.
bool AddOrders() {
  return Grow("brave orders", kMagic, 0x58, kOrderSize, 1, [](Growing& g, const Enemy& e) {
    return g.Clone(e.order->base, e.order->id, [&](uint8_t* r) {
      Put<uint32_t>(r + 8, e.order->value);
      r[0x54] = e.order->turns;
    });
  });
}

// Costumes: items like the members' own ones, that the game's menu lists by character.
bool AddOutfits(uint32_t object, int fr) {
  constexpr uint16_t kBase = 841;  // a costume without condition
  uint8_t* o = Object(object);
  if (!Readable(o + kItemIndex, (kMaxItem + 1) * 8)) return false;
  auto** index = reinterpret_cast<uint8_t**>(o + kItemIndex);
  const uint8_t* base = index[kBase];
  if (!Readable(base, kItemSize) || U16(base + 0x18) != kBase) {
    Log("tables: outfits could not be added");
    return false;
  }
  for (size_t i = 0; i < enemies::kEnemyCount; ++i) {
    const Enemy& e = enemies::kEnemies[i];
    for (size_t k = 0; k < e.outfitCount; ++k) {
      const auto& f = e.outfits[k];
      if (index[f.id]) continue;
      uint8_t* r = Alloc(kItemSize);
      if (!r) return false;
      memcpy(r, base, kItemSize);
      Put<uint16_t>(r + 0x18, f.id);
      Put<uint16_t>(r + 0x1A, e.id);
      Put<uint64_t>(r + 0x28, Text(f.name[fr]));
      Put<uint64_t>(r + 0x30, Text(f.text[fr]));
      index[f.id] = r;
    }
  }
  return true;
}

std::string ModelOf(const Enemy& e) {
  if (e.model) return e.model;
  std::string model = std::string("C_") + e.script;  // C_CHR028
  for (auto& ch : model) ch = static_cast<char>(toupper(ch));
  return model;
}

// The voices of the Cold Steel IV pack, under the numbers they have there (free here):
// { table, u16 id +8, name +0x10, text +0x18, u16, volume, ..., u16 +0x34: 0 = sound, else voice }.
bool AddVoices() {
  struct Range {
    uint16_t character, first, count;
    const char* name;
    unsigned start;  // the number in the first name
  };
  // Same as PEOPLE in tools/cs4_pack.py.
  constexpr Range kRanges[] = {{42, 17100, 85, "v35_s%04u", 0},  {43, 17400, 85, "v18_s%04u", 0},
                               {41, 15900, 90, "v28_s%04u", 5000},  {41, 16050, 3, "v28_s%04u", 5150},
                               {40, 19800, 38, "v32_s%04u", 5000},  {40, 19838, 1, "v32_s5014b", 0},
                               {40, 19839, 1, "v32_s5010b", 0},  {40, 19850, 3, "v32_s%04u", 5050},
                               {40, 19401, 1, "v46_s5001", 0}};
  constexpr uint32_t kVoiceSize = 0x38;
  size_t extra = 0;
  for (const auto& range : kRanges) extra += range.count;
  uint8_t* o = Object(kVoices);
  if (!Readable(o + 0x38, sizeof(List))) return false;
  auto* list = reinterpret_cast<List*>(o + 0x38);
  if (!list->count || list->count > 0xFFFF || !Readable(list->data, size_t{list->count} * kVoiceSize)) return false;
  const uint8_t* base = nullptr;
  for (uint32_t i = 0; i < list->count; ++i) {
    const uint8_t* r = list->data + size_t{i} * kVoiceSize;
    if (U16(r + 8) == kRanges[0].first) return true;
    if (!base && *Str(r + 0x10) && *reinterpret_cast<const float*>(r + 0x24) == 1.0f && U16(r + 0x34)) base = r;
  }
  if (!base) return false;
  uint8_t* data = nullptr;
  uint32_t n = list->count;
  for (const auto& range : kRanges) {
    const auto* e = enemies::Find(range.character);
    if (!e || !e->model) continue;
    if (!data) {
      data = Alloc((size_t{n} + extra) * kVoiceSize);
      if (!data) return false;
      memcpy(data, list->data, size_t{n} * kVoiceSize);
    }
    for (uint16_t k = 0; k < range.count; ++k) {
      char name[24];
      snprintf(name, sizeof(name), range.name, range.start + k);
      uint8_t* r = data + size_t{n++} * kVoiceSize;
      memcpy(r, base, kVoiceSize);
      Put<uint16_t>(r + 8, static_cast<uint16_t>(range.first + k));
      Put<uint64_t>(r + 0x10, Text(name));
      Put<uint64_t>(r + 0x18, Text(""));
    }
  }
  if (!data) return true;
  list->data = data;
  list->notOwned = 1;
  list->count = n;
  return true;
}

// The model each costume gives: { id, u32 slot (5 = clothes), u32 item, u32, u32 default, u32, model, bone }.
bool AddModels() {
  return Grow("models", kModels, 0x38, 0x28, 4, [](Growing& g, const Enemy& e) {
    if ((!e.outfitCount && !e.model) || g.Has(e.id)) return true;
    const uint8_t* base = nullptr;
    for (size_t i = 0; i < g.size() && !base; ++i)
      if (*reinterpret_cast<const uint32_t*>(g.at(i) + 4) == 5) base = g.at(i);
    for (size_t k = 0; k <= e.outfitCount; ++k) {
      uint8_t* r = base ? g.Add(base) : nullptr;
      if (!r) return false;
      const std::string model = ModelOf(e);
      const bool usual = k == e.outfitCount;
      Put<uint16_t>(r, e.id);
      const uint32_t v[5] = {5, usual ? kNoItem : e.outfits[k].id, 0, usual ? 1u : 0u, 0};
      memcpy(r + 4, v, sizeof(v));
      Put<uint64_t>(r + 0x18, Text(usual || !enemies::Available(e.outfits[k]) ? model.c_str() : e.outfits[k].model));
      Put<uint64_t>(r + 0x20, Text("null"));
    }
    return true;
  });
}

// Weapons are found through an index by item id, so the list itself is left alone: the shops and
// menus that go through it never offer them.
bool AddWeapons(uint32_t object, int fr) {
  uint8_t* o = Object(object);
  if (!Readable(o + kItemIndex, (kMaxItem + 1) * 8)) return false;
  auto** index = reinterpret_cast<uint8_t**>(o + kItemIndex);
  uint8_t* records = Alloc(enemies::kEnemyCount * kItemSize);
  if (!records) return false;
  for (size_t i = 0; i < enemies::kEnemyCount; ++i) {
    const Enemy& e = enemies::kEnemies[i];
    const auto& w = e.weapon;
    if (index[w.id]) continue;
    const uint8_t* base = index[w.base];
    if (!Readable(base, kItemSize) || U16(base + 0x18) != w.base) {
      Miss(e, "weapon");
      continue;
    }
    uint8_t* r = records + i * kItemSize;
    memcpy(r, base, kItemSize);
    Put<uint16_t>(r, w.power);
    Put<uint16_t>(r + 0x18, w.id);
    Put<uint16_t>(r + 0x1A, e.id);
    Put<uint64_t>(r + 0x28, Text(w.name[fr]));
    Put<uint64_t>(r + 0x30, Text(w.text[fr]));
    r[0x94] = w.shape;
    Put<float>(r + 0x98, w.range);
    r[0x9C] = w.area;
    index[w.id] = r;
  }
  return true;
}

// Statistics are found by a key ("chr021p"), given for each character id by a second list.
bool AddStatus() {
  List* map = ListAt(kStatus, 0x78, 0x10);
  if (!map) return false;
  std::string keys[64];
  for (uint32_t i = 0; i < map->count; ++i) {
    const uint8_t* r = map->data + i * 0x10;
    if (U16(r) < 64) keys[U16(r)] = Str(r + 8);
  }
  const auto keyOf = [](const Enemy& e) { return std::string(e.script) + "fp"; };
  bool ok = Grow("statistics", kStatus, 0x38, 0x108, 1, [&](Growing& g, const Enemy& e) {
    const std::string key = keyOf(e);
    const uint8_t* stats = nullptr;
    for (size_t i = 0; i < g.size(); ++i) {
      const char* k = Str(g.at(i));
      if (key == k) return true;
      if (!stats && keys[e.stats] == k) stats = g.at(i);
    }
    uint8_t* r = stats ? g.Add(stats) : nullptr;
    if (!r) return false;
    Put<uint64_t>(r, Text(key.c_str()));
    Put<uint64_t>(r + 8, Text(ModelOf(e).c_str()));
    Put<uint64_t>(r + 0x10, Text(e.script));
    r[0x9C] = e.female;            // who may wear men's and women's clothes
    static const size_t kGrowth[5] = {0x3C, 0x4C, 0x54, 0x5C, 0x64};  // floats, times the level (0x1403104B0)
    for (size_t i = 0; i < 5; ++i) {
      float perLevel;
      memcpy(&perLevel, r + kGrowth[i], 4);
      Put<float>(r + kGrowth[i], perLevel + e.growth[i]);
    }
    Put<uint64_t>(r + 0xA0, Text(e.name));
    Borrow(r, {0xA8});
    return true;
  });
  ok &= Grow("statistics keys", kStatus, 0x78, 0x10, 1, [&](Growing& g, const Enemy& e) {
    return g.Clone(e.stats, e.id, [&](uint8_t* r) { Put<uint64_t>(r + 8, Text(keyOf(e).c_str())); });
  });
  return ok;
}

bool Fill() {
  memset(g_missing, 0, sizeof(g_missing));
  const int fr = *reinterpret_cast<uint16_t*>(addr::kLanguage) != 0;
  const auto same = [](uint8_t*) {};
  bool ok = Grow("names", kNames, 0x38, 0x50, 1, [](Growing& g, const Enemy& e) {
    g.Forget(e.id);  // 40 to 47 have names left from the developers' tests, that nothing uses
    return g.Clone(e.gameId, e.id, [&](uint8_t* r) {
      Put<uint64_t>(r + 8, Text(e.name));
      Borrow(r, {0x10, 0x18, 0x20, 0x28, 0x30});
    });
  });
  ok &= AddStatus();
  ok &= Grow("field attack", kStatus, 0x48, 0x28, 1, [&](Growing& g, const Enemy& e) { return g.Clone(e.field, e.id, same); });
  ok &= Grow("character data", kCharData, 0x38, 0x30, 1, [](Growing& g, const Enemy& e) {
    return g.Clone(e.stats, e.id, [&](uint8_t* r) {
      Put<uint16_t>(r + 2, e.id);  // places in the lists of the menus, after the game's 0 to 26
      Put<uint16_t>(r + 4, e.id);
      Put<float>(r + 0x10, -20.0f);  // height of the portrait in the menus: they are framed like Rean's
      Put<float>(r + 0x14, -10.0f);
      Put<uint16_t>(r + 0x20, static_cast<uint16_t>(portraits::kFirstIcon + (&e - enemies::kEnemies)));
      Borrow(r, {0x28});
    });
  });
  // Their voices in the menus: none (the copied ids would be the donor's voice).
  ok &= Grow("voices", kCharData, 0x78, 26, 1, [](Growing& g, const Enemy& e) {
    return g.Clone(e.stats, e.id, [](uint8_t* r) { memset(r + 2, 0, 24); });
  });
  ok &= Grow("orbment", kOrbs, 0x38, 18, 1, [](Growing& g, const Enemy& e) {
    return g.Clone(e.donor, e.id, [](uint8_t* r) { memset(r + 4, 0, 14); });  // no element restriction
  });
  ok &= Grow("orbment lines", kOrbs, 0x48, 18, 4, [&](Growing& g, const Enemy& e) { return g.Clone(e.donor, e.id, same); });
  ok &= Grow("slot costs", kSlotCosts, 0x38, 20, 1, [&](Growing& g, const Enemy& e) { return g.Clone(e.donor, e.id, same); });
  ok &= Grow("links", kLinks, 0x38, 0x18, 8, [](Growing& g, const Enemy& e) {
    return g.Clone(e.donor, e.id, [](uint8_t* r) { Borrow(r, {8, 0x10}); });
  });
  ok &= AddCrafts(fr);
  ok &= AddOrders();
  ok &= AddWeapons(kItemsEn, 0);
  ok &= AddWeapons(kItemsFr, 1);
  ok &= AddOutfits(kItemsEn, 0);
  ok &= AddOutfits(kItemsFr, 1);
  ok &= AddModels();
  if (!AddVoices()) Log("tables: the voices of the Cold Steel IV pack could not be added");
  return ok;
}

}  // namespace

bool HasEnemy(uint16_t id) { return id < 64 && !g_missing[id]; }

bool EnsureEnemies(bool filesRead) {
  static std::mutex s_mu;  // map starts and ticks may be on two threads
  std::lock_guard<std::mutex> lock(s_mu);
  static uint8_t* s_done[kObjectCount] = {};
  static uint8_t* s_seen[kObjectCount] = {};
  static bool s_ok = false;
  if (!Obj()) return false;
  uint8_t* now[kObjectCount];
  for (size_t i = 0; i < kObjectCount; ++i)
    if (!(now[i] = Object(kObjects[i]))) return false;
  if (memcmp(now, s_done, sizeof(now)) == 0) return s_ok;
  // The game may still be reading its files: wait until two ticks in a row see the same tables.
  if (!filesRead && memcmp(now, s_seen, sizeof(now)) != 0) {
    memcpy(s_seen, now, sizeof(now));
    return false;
  }
  s_ok = Fill();
  memcpy(s_done, now, sizeof(now));
  Log("tables: %u enemies %s", static_cast<unsigned>(enemies::kEnemyCount), s_ok ? "added" : "added with errors (see above)");
  return s_ok;
}

}  // namespace tables
