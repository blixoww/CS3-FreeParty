#pragma once
// Patching the game's code. ed8_3_PC.exe has no ASLR: every address is absolute. Before touching
// (or calling) game code, its first bytes are compared to the expected ones, so a different build
// of the exe is left alone instead of crashing.
#include <cstddef>
#include <cstdint>

namespace patch {

// True if the `n` bytes at `address` are exactly `expected`, as the game's code was before the
// mod's own patches (a hooked function still matches its original prologue).
bool Matches(uintptr_t address, const uint8_t* expected, size_t n);

constexpr size_t kJumpSize = 14;  // jmp [rip+0] followed by the 64-bit address

// Detour of a game function: its first `size` bytes (kJumpSize to 24, whole instructions, none
// relative to its own address) must be `prologue`; they are replaced by a jump to `detour`.
// Returns the trampoline that calls the original function, or null if nothing was patched.
void* InstallHook(uintptr_t address, const uint8_t* prologue, size_t size, void* detour, const char* name);

template <size_t N>
void* InstallHook(uintptr_t address, const uint8_t (&prologue)[N], void* detour, const char* name) {
  static_assert(N >= kJumpSize && N <= 24, "prologue size");
  return InstallHook(address, prologue, N, detour, name);
}

// Replaces one byte of the game's code (nothing to do if it is there already).
bool PutByte(uintptr_t address, uint8_t value);

}  // namespace patch
