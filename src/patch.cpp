#include "patch.h"

#include <windows.h>

#include <cstring>

#include "log.h"

namespace patch {
namespace {

// Bytes overwritten by the mod's own patches, so that checks still see the game's code.
struct Saved {
  uintptr_t address;
  size_t size;
  uint8_t bytes[24];
};
Saved g_saved[16];
size_t g_savedCount = 0;

void PutJump(uint8_t* at, const void* to) {
  static const uint8_t kJmp[6] = {0xFF, 0x25, 0, 0, 0, 0};
  memcpy(at, kJmp, 6);
  memcpy(at + 6, &to, 8);
}

}  // namespace

bool Matches(uintptr_t address, const uint8_t* expected, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    const uintptr_t at = address + i;
    uint8_t b = *reinterpret_cast<const uint8_t*>(at);
    for (size_t k = 0; k < g_savedCount; ++k)
      if (at >= g_saved[k].address && at < g_saved[k].address + g_saved[k].size)
        b = g_saved[k].bytes[at - g_saved[k].address];
    if (b != expected[i]) return false;
  }
  return true;
}

void* InstallHook(uintptr_t address, const uint8_t* prologue, size_t size, void* detour, const char* name) {
  if (size < kJumpSize || size > 24 || g_savedCount >= sizeof(g_saved) / sizeof(g_saved[0]) ||
      !Matches(address, prologue, size)) {
    Log("%s: unexpected bytes at 0x%llX, not installed", name, static_cast<unsigned long long>(address));
    return nullptr;
  }
  auto* target = reinterpret_cast<uint8_t*>(address);
  auto* tramp = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
  if (!tramp) return nullptr;
  memcpy(tramp, target, size);
  PutJump(tramp + size, target + size);
  FlushInstructionCache(GetCurrentProcess(), tramp, 64);

  uint8_t code[24];
  memset(code, 0x90, sizeof(code));
  PutJump(code, detour);
  DWORD old;
  if (!VirtualProtect(target, size, PAGE_EXECUTE_READWRITE, &old)) {
    VirtualFree(tramp, 0, MEM_RELEASE);
    return nullptr;
  }
  Saved& s = g_saved[g_savedCount];
  s.address = address;
  s.size = size;
  memcpy(s.bytes, target, size);
  ++g_savedCount;
  memcpy(target, code, size);
  VirtualProtect(target, size, old, &old);
  FlushInstructionCache(GetCurrentProcess(), target, size);
  Log("%s installed at 0x%llX", name, static_cast<unsigned long long>(address));
  return tramp;
}

bool PutByte(uintptr_t address, uint8_t value) {
  auto* at = reinterpret_cast<uint8_t*>(address);
  if (*at == value) return true;
  DWORD old;
  if (!VirtualProtect(at, 1, PAGE_EXECUTE_READWRITE, &old)) return false;
  *at = value;
  VirtualProtect(at, 1, old, &old);
  FlushInstructionCache(GetCurrentProcess(), at, 1);
  return true;
}

}  // namespace patch
