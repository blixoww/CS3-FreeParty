#include "aniscript.h"

#include <windows.h>

#include <cstring>
#include <string>

#include "addresses.h"
#include "game_internal.h"
#include "log.h"
#include "patch.h"

namespace aniscript {
namespace {

// Header of a script: 8 u32. Functions are found by name, first match, in the name table.
enum { kFuncTable = 2, kFuncTableSize = 3, kNameTable = 4, kCount = 5, kNamesEnd = 6, kMagic = 7 };
constexpr uint32_t kMagicValue = 0xABCDEF00;
constexpr size_t kClipRecord = 0x44;  // u32 mask, char package[32], char clip[32]; mask 0 ends the list
const char kClipTable[] = "AnimeClipTable";

uint32_t U32(const uint8_t* p) {
  uint32_t v;
  memcpy(&v, p, 4);
  return v;
}
void Put32(uint8_t* p, uint32_t v) { memcpy(p, &v, 4); }
size_t Align4(size_t n) { return (n + 3) & ~static_cast<size_t>(3); }

}  // namespace

uint64_t Hash(const uint8_t* data, size_t size) {
  uint64_t h = 0xCBF29CE484222325ull;  // FNV-1a
  for (size_t i = 0; i < size; ++i) h = (h ^ data[i]) * 0x100000001B3ull;
  return h;
}

std::vector<uint8_t> Extend(const uint8_t* script, const enemies::Enemy& e) {
  if (!game::detail::Readable(script, 0x20) || U32(script) != 0x20 || U32(script + 4 * kMagic) != kMagicValue) return {};
  size_t size = 0;
  for (int i = 0; i < 2 && !size; ++i)
    if (game::detail::Readable(script, e.scriptSize[i]) && Hash(script, e.scriptSize[i]) == e.scriptHash[i]) size = e.scriptSize[i];
  if (!size) return {};
  // From here the content is known byte for byte (the hash): no bounds to check in it.
  const uint32_t count = U32(script + 4 * kCount);
  const uint8_t* funcs = script + U32(script + 4 * kFuncTable);
  const uint8_t* nameTable = script + U32(script + 4 * kNameTable);
  struct Entry {
    std::string name;
    uint32_t offset;
  };
  std::vector<Entry> entries;
  uint32_t clips = 0;
  for (uint32_t i = 0; i < count; ++i) {
    uint16_t at;
    memcpy(&at, nameTable + 2 * i, 2);
    entries.push_back({reinterpret_cast<const char*>(script + at), U32(funcs + 4 * i)});
    if (entries.back().name == kClipTable) clips = entries.back().offset;
  }
  if (!clips) return {};
  size_t oldClips = 0;
  while (U32(script + clips + oldClips * kClipRecord)) ++oldClips;

  std::vector<uint8_t> out(script, script + size);
  // The game's shared battle walk plays, for a party member, a clip these enemies do not have: their
  // calls to it (function 0x13 = shared script, 0x0B = own) go to our AniBtlPace, a name as long.
  static const char kShared[] = "\x02\x13" "AniBtlMove", kOwn[] = "\x02\x0B" "AniBtlPace";
  for (size_t i = 0x20; i + sizeof(kShared) <= size; ++i)
    if (!memcmp(&out[i], kShared, sizeof(kShared))) memcpy(&out[i], kOwn, sizeof(kOwn));
  // Our functions, after the script; the addresses they hold are relative to their start.
  const uint32_t code = static_cast<uint32_t>(Align4(size));
  out.resize(code);
  out.insert(out.end(), e.code, e.code + e.codeSize);
  for (size_t i = 0; i < e.jumpCount; ++i) {
    uint8_t* p = out.data() + code + e.jumps[i];
    Put32(p, U32(p) + code);
  }
  // The clip list, moved to the end with ours.
  const uint32_t newClips = static_cast<uint32_t>(Align4(out.size()));
  out.resize(newClips + (oldClips + e.clipCount + 1) * kClipRecord);
  memcpy(out.data() + newClips, script + clips, oldClips * kClipRecord);
  for (size_t i = 0; i < e.clipCount; ++i) {
    uint8_t* r = out.data() + newClips + (oldClips + i) * kClipRecord;
    Put32(r, e.clips[i].mask);
    strncpy(reinterpret_cast<char*>(r + 4), e.clips[i].package, 31);
    strncpy(reinterpret_cast<char*>(r + 36), e.clips[i].name, 31);
  }
  // Function table: the originals we replace stay under another name.
  for (auto& f : entries)
    if (f.name == kClipTable) f.offset = newClips;
  for (size_t i = 0; i < e.funcCount; ++i) {
    if (e.funcs[i].replaces)
      for (auto& f : entries)
        if (f.name == e.funcs[i].name) f.name += "_org";
  }
  for (size_t i = 0; i < e.funcCount; ++i) entries.push_back({e.funcs[i].name, code + e.funcs[i].offset});
  // It goes where the clip list was: near the start, because names have 16-bit addresses.
  const size_t room = clips + (oldClips + 1) * kClipRecord;
  const size_t table = Align4(clips), names16 = table + 4 * entries.size();
  size_t at = names16 + 2 * entries.size();
  for (size_t i = 0; i < entries.size(); ++i) {
    const size_t n = entries[i].name.size() + 1;
    if (at + n > room || at > 0xFFFF) return {};
    Put32(out.data() + table + 4 * i, entries[i].offset);
    const uint16_t a = static_cast<uint16_t>(at);
    memcpy(out.data() + names16 + 2 * i, &a, 2);
    memcpy(out.data() + at, entries[i].name.c_str(), n);
    at += n;
  }
  Put32(out.data() + 4 * kFuncTable, static_cast<uint32_t>(table));
  Put32(out.data() + 4 * kFuncTableSize, static_cast<uint32_t>(4 * entries.size()));
  Put32(out.data() + 4 * kNameTable, static_cast<uint32_t>(names16));
  Put32(out.data() + 4 * kCount, static_cast<uint32_t>(entries.size()));
  Put32(out.data() + 4 * kNamesEnd, static_cast<uint32_t>(at));
  return out;
}

// --- the Cold Steel IV pack ---------------------------------------------------------------------
namespace {

struct PackScript {
  uint16_t id;
  std::vector<uint8_t> data;
};
std::vector<PackScript> g_pack;  // filled once, before the hooks

std::vector<uint8_t> ReadAll(const std::wstring& path) {
  std::vector<uint8_t> d;
  HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  if (f == INVALID_HANDLE_VALUE) return d;
  const DWORD size = GetFileSize(f, nullptr);
  DWORD got = 0;
  if (size && size < (4u << 20)) {
    d.resize(size);
    if (!ReadFile(f, d.data(), size, &got, nullptr) || got != size) d.clear();
  }
  CloseHandle(f);
  return d;
}

}  // namespace

int LoadPack(const std::wstring& game) {
  const std::wstring dir = game + L"\\bin\\x64\\CS3FreeParty-cs4\\";
  const auto list = ReadAll(dir + L"liste.txt");
  if (list.empty()) return 0;
  // A clip or a model missing would freeze a fight: all the files, or the pack is not used.
  std::wstring line;
  size_t files = 0;
  for (const uint8_t c : list) {
    if (c != '\n') {
      line += c == '/' ? L'\\' : static_cast<wchar_t>(c);
      continue;
    }
    if (!line.empty() && GetFileAttributesW((game + L"\\" + line).c_str()) == INVALID_FILE_ATTRIBUTES) {
      Log("Cold Steel IV pack: %ls is missing, pack not used", line.c_str());
      return 0;
    }
    files += !line.empty();
    line.clear();
  }
  std::vector<PackScript> pack;
  for (size_t i = 0; i < enemies::kCs4EnemyCount; ++i) {
    const auto& e = enemies::kCs4Enemies[i];
    auto d = ReadAll(dir + std::wstring(e.script, e.script + strlen(e.script)) + L".dat");
    if (d.size() != e.scriptSize[0] || Extend(d.data(), e).empty()) {
      Log("Cold Steel IV pack: made by another version, pack not used (run tools/cs4_pack.py again)");
      return 0;
    }
    pack.push_back({e.id, std::move(d)});
  }
  g_pack = std::move(pack);
  for (size_t i = 0; i < enemies::kCs4EnemyCount; ++i) enemies::UseCs4(enemies::kCs4Enemies[i]);
  enemies::g_hasPack = true;
  Log("Cold Steel IV pack: %u files, used", static_cast<unsigned>(files));
  return static_cast<int>(enemies::kCs4EnemyCount);
}

// --- hooks ------------------------------------------------------------------------------------
namespace {

using SetupFn = void (*)(uint8_t* actor, const char* script, uint8_t flag);
using LoadFn = uint8_t* (*)(uint8_t* holder, const char* path, uint32_t kind, uint8_t report);
SetupFn g_setup = nullptr;
LoadFn g_load = nullptr;
// The enemy whose script this thread is loading, if any.
thread_local const enemies::Enemy* t_loading = nullptr;

constexpr uint32_t kHolderOwned = 0x6B8;  // buffer the game frees
constexpr uint32_t kHolderBase = 0x6C0;   // the script it reads

void SetupDetour(uint8_t* actor, const char* script, uint8_t flag) {
  const auto* before = t_loading;
  t_loading = enemies::Find(*reinterpret_cast<uint16_t*>(actor + game::detail::kActorCharId));
  // Only their own script: never a costume or an event model wearing their id.
  if (t_loading && (!script || _stricmp(script, t_loading->script) != 0)) t_loading = nullptr;
  g_setup(actor, script, flag);
  t_loading = before;
}

uint8_t* LoadDetour(uint8_t* holder, const char* path, uint32_t kind, uint8_t report) {
  uint8_t* base = g_load(holder, path, kind, report);
  const auto* e = t_loading;
  if (!e || !base || !strstr(path, e->script)) return base;
  const uint8_t* source = base;
  for (const auto& p : g_pack)
    if (p.id == e->id) source = p.data.data();
  const auto grown = Extend(source, *e);
  if (grown.empty()) {
    Log("script of %s is not the one the mod knows (%s): left as it is", e->name, path);
    return base;
  }
  using AllocFn = uint8_t* (*)(size_t, uint32_t, const char*, uint32_t, void*);
  auto* mine = reinterpret_cast<AllocFn>(addr::kAlloc)(grown.size(), 16, "CS3FreeParty", 0, nullptr);
  if (!mine) return base;
  memcpy(mine, grown.data(), grown.size());
  auto** owned = reinterpret_cast<uint8_t**>(holder + kHolderOwned);
  reinterpret_cast<void (*)(void*)>(addr::kFree)(*owned);
  *owned = mine;
  *reinterpret_cast<uint8_t**>(holder + kHolderBase) = mine;
  Log("script of %s: %u functions and %u clips added (%s)", e->name, static_cast<unsigned>(e->funcCount),
      static_cast<unsigned>(e->clipCount), path);
  return mine;
}

}  // namespace

bool InstallHooks() {
  static const uint8_t kSetupPrologue[15] = {0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x80, 0, 0, 0};
  static const uint8_t kLoadPrologue[16] = {0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x8D, 0xAC, 0x24, 0x60, 0xFC, 0xFF, 0xFF};
  // The loader first: without it the other one would do nothing.
  g_load = reinterpret_cast<LoadFn>(
      patch::InstallHook(addr::kLoadScript, kLoadPrologue, reinterpret_cast<void*>(&LoadDetour), "enemy scripts"));
  if (!g_load) return false;
  g_setup = reinterpret_cast<SetupFn>(
      patch::InstallHook(addr::kSetupActorScript, kSetupPrologue, reinterpret_cast<void*>(&SetupDetour), "actor scripts"));
  return g_setup != nullptr;
}

}  // namespace aniscript
