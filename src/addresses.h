#pragma once
// Every address of ed8_3_PC.exe the mod relies on, in one place.
// Steam build 16668702, md5 be89036e8ec0a1317f224c7b7e6770c2, 64 bits, no ASLR: the addresses
// are absolute. Offsets inside the game's objects are in game_internal.h.
//
// Each function is in kCode with its first bytes: CheckVersion (game.cpp) compares them all at
// start-up, and if any differs the mod touches nothing (another build of the exe would crash).
// A new game function must be added here AND in kCode (tests/check_exe.py checks them offline).
#include <cstddef>
#include <cstdint>

namespace addr {

constexpr uintptr_t kGameObjectPtr = 0x140C53290;  // global pointer to the game object, "G"

// --- party and field actors ---------------------------------------------------------------
constexpr uintptr_t kIsInParty = 0x1403173F0;         // G, id (only checked: party layout)
constexpr uintptr_t kSyncPartyActors = 0x1402CBD20;   // Field::SyncPartyActors() (hooked)
constexpr uintptr_t kTidyParty = 0x1402CC730;         // Field: puts away every party model but the leader's (hooked)
constexpr uintptr_t kPutAway = 0x1402C2080;           // (Field, actor): hides a party model, far above the map
constexpr uintptr_t kHitBreakable = 0x1402CA280;       // Field, object, u16 force, position: a field attack hits a wall, a crate... (hooked)
constexpr uintptr_t kReleaseCharacter = 0x1402CB8D0;  // Field::releaseCharacter(actor)
constexpr uintptr_t kSetLeader = 0x1402B9CB0;         // Field, how, u16 id: every change of the controlled character (hooked)
constexpr uintptr_t kChangeLeader = 0x1402CE950;      // Field::ChangeLeader(u16 id)
constexpr uintptr_t kPlacePerson = 0x1402BDBD0;       // people table, u16 id, u8 mode, setting for each moment of the story (hooked)
constexpr uintptr_t kPeopleDone = 0x1402CCE80;        // people table: everybody has been placed (hooked)
constexpr uintptr_t kPlacePeople = 0x1402CD480;       // Field: runs the map's "Reinit", which places its people again

constexpr uintptr_t kSetLink = 0x1404243D0;           // links, u16 id, u16 id, u8 report, u8 color (0xFF = a free one), u8 0

// --- characters: level, stats --------------------------------------------------------------
constexpr uintptr_t kSetLevel = 0x140329790;     // G, id, level, heal: raises only, sets the EXP
constexpr uintptr_t kUpdateStats = 0x1402FE8E0;  // G, id: stats from level + equipment
constexpr uintptr_t kHasSecondMode = 0x1403385F0;  // G, id: their weapon has another mode (Juna's gunbreakers)

// --- inventory object (G + kOffInventory): what the story's scripts call when someone joins --
constexpr uintptr_t kAddItem = 0x1403377A0;       // item, count, bag, sort, trophies, log
constexpr uintptr_t kEquip = 0x140340D10;         // id, item, slot (0xFF = the item's own)
constexpr uintptr_t kSetQuartz = 0x140340F20;     // id, item, slot
constexpr uintptr_t kMasterLevel = 0x14033FA30;   // master quartz -> its level, 1 to 7
constexpr uintptr_t kSetMasterLevel = 0x140341A30;  // master quartz, level, 1 = its EXP too
constexpr uintptr_t kSetSlotLevel = 0x140341C00;  // id, slot, level
constexpr uintptr_t kSlotOrder = 0x140341C40;     // id, u16 slots[9], null, null
constexpr uintptr_t kLearnByLevel = 0x140337480;  // id, level, null
constexpr uintptr_t kLearnCraft = 0x140337410;    // id, craft, 0
constexpr uintptr_t kLearnOrder = 0x1403370F0;    // id, brave order
constexpr uintptr_t kSetSCraft = 0x140340C00;     // id, S-craft used by S-Break

// --- sub-menus: people who are not in the party (menu.cpp) - ----------------------------------
constexpr uintptr_t kCampList = 0x140226BD0;     // list, who: fills a list of the menu (hooked)
constexpr uintptr_t kListAppend = 0x140139750;   // list of u16, u16*
// Return address of kCampList where the faces of the sub-menus and shops (equipment, orbment, status...)
// ask for their "Reserve": those the story made available outside the party.
constexpr uintptr_t kFacesReserve = 0x14044A3F7;
constexpr uintptr_t kSwapMembers = 0x140240DB0;  // team screen: picks two people and swaps them (hooked)
// The rest of the same function places the faces, 60 apart: that number is in five of its instructions.
constexpr uintptr_t kFacesWidth = 0x14044A509;

// --- animation scripts and memory (playable enemies) ---------------------------------------
constexpr uintptr_t kLanguage = 0x1416C0D74;          // u16: 0 = English files, else French
constexpr uintptr_t kSetupActorScript = 0x14025E310;  // actor, script, flag (hooked)
constexpr uintptr_t kLoadScript = 0x1403CA410;        // holder, path, kind, report -> script (hooked)
constexpr uintptr_t kRunFunction = 0x14025A970;       // actor, function name, true: runs it in the actor's script
constexpr uintptr_t kLoadTexture = 0x14024BBD0;       // G + kOffTextures, name, null, 0, 0xFFFF -> entry
constexpr uintptr_t kStartMap = 0x1402C5D70;          // Field::initField(): every map, loaded saves included (hooked)
constexpr uintptr_t kChatter = 0x14013AD60;           // G + 0x373908, kind: a random member says a line (hooked)
constexpr uintptr_t kCloseGame = 0x1406C5AE0;         // G: frees everything when the game closes (hooked)
constexpr uintptr_t kModelLockOwner = 0x140A85430;    // not null: models are destroyed under the lock G + 0x28
constexpr uintptr_t kAlloc = 0x1404DAFA0;             // size, alignment, file, line, null
constexpr uintptr_t kFree = 0x1404DAF70;              // pointer

// --- diagnostics ----------------------------------------------------------------------------
constexpr uintptr_t kDebugPrintf = 0x1404DAE30;  // (level, fmt, ...), replaced if GameDebugLog=1

struct Signature {
  uintptr_t address;
  const char* bytes;
  size_t size;
};

inline constexpr Signature kCode[] = {
    {kIsInParty, "\x44\x8B\x81\x20\xE2\x34\x00\x33\xC0\x45\x85\xC0\x74\x15", 14},  // [rcx+0x34E220]
    {kSyncPartyActors, "\x48\x8B\xC4\x55\x41\x54\x41\x55\x41\x56\x41\x57\x48\x8D\xA8\x88\xFB\xFF\xFF", 19},
    {kTidyParty, "\x40\x57\x48\x83\xEC\x20\x48\x8B\x81\xD8\x08\x00\x00\x48\x8B\xF9", 16},
    {kPutAway, "\x40\x53\x48\x83\xEC\x30\x48\x8B\xDA\x41\xB0\x01\x48\x8B\xCB\xBA\x10\x00\x00\x00", 20},
    {kHitBreakable, "\x48\x8B\xC4\x48\x89\x58\x18\x55\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57", 18},
    {kReleaseCharacter, "\x48\x85\xD2\x0F\x84\x0D\x03\x00\x00\x48\x8B\xC4\x55\x56\x57", 15},
    {kSetLeader, "\x40\x53\x55\x41\x54\x41\x57\x48\x81\xEC\xF8\x00\x00\x00", 14},
    {kChangeLeader, "\x66\x39\x91\xA0\xA6\x05\x00\x75\x0A\x48\x83\xB9\x48\x9F\x03\x00\x00", 17},
    {kPlacePerson, "\x48\x8B\xC4\x55\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57", 14},
    {kPeopleDone, "\x33\xC0\xC6\x41\x01\x00\x48\x89\x41\x02\x48\x89\x41\x0A", 14},
    {kPlacePeople, "\x41\xB9\xFF\xFF\x00\x00\x48\x8D\x15\xBF\x79\x54\x00\x48\x81\xC1\x00\xCF\x03\x00\x41\xB0\x01\xE9", 24},
    {kSetLink, "\x40\x53\x55\x56\x57\x41\x54\x41\x56\x41\x57\x48\x81\xEC\x50\x04", 16},
    {kSetLevel, "\x66\x83\xFA\x30\x0F\x83\xE7\x00\x00\x00\x48\x89\x6C\x24\x18", 15},
    {kUpdateStats, "\x66\x83\xFA\x30\x0F\x83\x90\x01\x00\x00\x4C\x8B\xDC\x55", 14},
    {kHasSecondMode, "\x48\x83\xEC\x28\x66\x83\xFA\x30\x73\x4A\x66\x83\x3D", 13},
    {kAddItem, "\x40\x55\x53\x56\x57\x41\x54\x41\x56\x41\x57\x48\x8D\xAC\x24", 15},
    {kEquip, "\x40\x53\x55\x56\x57\x41\x56\x41\x57\x48\x81\xEC\x58\x04\x00\x00", 16},
    {kSetQuartz, "\x40\x53\x55\x56\x57\x41\x54\x41\x55\x41\x56\x41\x57\x48\x81\xEC", 16},
    {kStartMap, "\x48\x8B\xC4\x55\x41\x54\x41\x55\x41\x56\x41\x57\x48\x8D\xA8\x28\xFB\xFF\xFF", 19},
    {kMasterLevel, "\x8D\x82\x58\xF3\xFF\xFF\x83\xF8\x09\x77\x15\x48\x98\x48\x05\x50", 16},
    {kSetMasterLevel, "\x48\x89\x5C\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xEC\x20\x8D", 16},
    {kFacesWidth, "\x44\x6B\x45\x0F\x3C\x44\x03\xC2\x44\x89\x87\xE4\x02\x00\x00\x41", 16},
    {kCloseGame, "\x48\x89\x5C\x24\x20\x57\x48\x83\xEC\x20\x80\xB9\x84\x05\x00\x00\x00", 17},
    {kChatter, "\x48\x8B\xC4\x48\x89\x48\x08\x57\x41\x54\x41\x55\x41\x56\x41\x57", 16},
    {kSetSlotLevel, "\x66\x83\xFA\x30\x73\x34\x66\x41\x83\xF8\x09\x73\x2D", 13},
    {kSlotOrder, "\x66\x83\xFA\x30\x0F\x83\x54\x01\x00\x00\x41\x54\x41\x56", 14},
    {kLearnByLevel, "\x66\x83\xFA\x30\x0F\x83\xB1\x01\x00\x00\x4C\x8B\xDC\x57", 14},
    {kLearnCraft, "\x48\x89\x5C\x24\x08\x48\x89\x74\x24\x10\x57\x48\x83\xEC\x30\x45", 16},
    {kLearnOrder, "\x48\x89\x5C\x24\x08\x48\x89\x6C\x24\x20\x56\x57\x41\x56\x48\x81", 16},
    {kSetSCraft, "\x48\x89\x5C\x24\x08\x57\x48\x83\xEC\x20\x48\x8B\x0D\x7F\x26\x91", 16},
    {kSetupActorScript, "\x40\x55\x56\x57\x41\x56\x41\x57\x48\x81\xEC\x80\x00\x00\x00", 15},
    {kLoadScript, "\x40\x55\x56\x57\x41\x56\x41\x57\x48\x8D\xAC\x24\x60\xFC\xFF\xFF", 16},
    {kRunFunction, "\x40\x55\x56\x57\x48\x8D\xAC\x24\xB0\xFC\xFF\xFF\x48\x81\xEC\x50\x04", 17},
    {kLoadTexture, "\x40\x53\x55\x56\x57\x41\x54\x41\x56\x41\x57\x48\x81\xEC\x60\x04", 16},
    {kAlloc, "\xE9\xCB\x53\x10\x00\xCC\xCC\xCC", 8},
    {kFree, "\xE9\x2B\x53\x10\x00\xCC\xCC\xCC", 8},
    {kCampList, "\x40\x53\x55\x41\x54\x41\x56\x41\x57\x48\x83\xEC\x30\x45\x33\xE4", 16},
    {kListAppend, "\x48\x89\x5C\x24\x10\x48\x89\x74\x24\x18\x41\x56\x48\x83\xEC\x30", 16},
    {kSwapMembers, "\x48\x8B\xC4\x48\x89\x58\x10\x48\x89\x68\x18\x48\x89\x70\x20\x57\x41\x54", 18},
    {kFacesReserve, "\x41\x8B\xDF\x44\x39\x7D\x0F\x76", 8},
    {kDebugPrintf, "\x48\x89\x54\x24\x10\x4C\x89\x44\x24\x18\x4C\x89\x4C\x24\x20\x53\x57", 17},
};

}  // namespace addr
