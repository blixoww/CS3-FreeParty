#pragma once
// Shared by game.cpp and kits.cpp (the code behind game.h): the game object and the layout of
// its data. The rest of the mod only uses game.h. Found by reading the exe: docs/NOTES-RE.fr.md.
#include <cstddef>
#include <cstdint>

#include "addresses.h"
#include "rules.h"

namespace game {
namespace detail {

// --- game object G ---
constexpr uint32_t kOffField = 0x1CE8;      // field ("map") object F
constexpr uint32_t kOffMode = 0x368C;       // u32: 0x2 event, 0x10 menu, 0x80 battle or event, 0x1000 no actor sync
constexpr uint32_t kOffIcons = 0x4030;      // texture of the second sheet of small icons (faces, equipment)
constexpr uint32_t kOffTextures = 0x4648;   // textures loaded by name
constexpr uint32_t kOffParty = 0x34E220;    // DynArray of u16
constexpr uint32_t kOffReserve = 0x34E230;  // DynArray of u16: members not fighting
constexpr uint32_t kOffTeams = 0x34E2E8;    // DynArray of u16 for each team, when the story splits the party
constexpr uint32_t kTeamCount = 6;
constexpr uint32_t kOffLinks = 0x34E210;    // object of the combat links
constexpr uint32_t kLinkPartner = 0x6316;   // in it, per character: u16 id they are linked to, 0xFFFF = nobody
constexpr uint32_t kModeMenu = 0x10;        // bit of kOffMode
constexpr uint32_t kOffInventory = 0x356628;
constexpr uint32_t kOffBag = 0x356630;     // { u32 count, -, item*[] }: 0x20 bytes each, id and number first (u16)
constexpr uint32_t kOffOrders = 0x356660;  // same, brave orders learned: 0x10 bytes each, order and character first (u16)
constexpr uint32_t kOffStats = 0x3566F0;    // per character, kStatsStride
constexpr uint32_t kStatsStride = 0x5C;     // +0 HP, +4 max HP (u32); +8 EP, +A max, +C CP, +E max; +34 EXP; +38 level
constexpr uint32_t kOffEquip = 0x3596F0;    // per character 10 u16: weapon, armor, boots, accessories...
constexpr uint32_t kEquipStride = 0x14;
constexpr uint32_t kOffCrafts = 0x359AB0;   // per character DynArray of u16 (0x10 bytes)
constexpr uint32_t kOffOrb = 0x35AAD0;      // per character 9 u16: master, sub-master, 7 quartz
constexpr uint32_t kOffSlotLevels = 0x35A3B0;  // same layout: 0 closed, 1 open
// The game saves the slot levels of 48 characters and nobody is number 47: its last one holds the mod's
// "quartz already given" marks, one bit per enemy from 28 on. They follow each save.
constexpr uint16_t kMarksChar = 47, kMarksSlot = 8, kFirstMarked = 28;
constexpr uint16_t kBetterMarksSlot = 6;  // same marks for the better quartz of the later sheets
constexpr uint16_t kSecondMarksSlot = 7;  // same marks for the second master quartz and the first full CP
constexpr uint16_t kHealingMarksSlot = 5;  // same marks for the healing quartz and the accessories
constexpr uint16_t kStoryMarkSlots = 5;  // its first ones hold the story's party (rules::StoryMark)
constexpr uint32_t kOffChatter = 0x374180;     // table of the lines said in passing (t_active)
constexpr uint32_t kOrbStride = 0x12;
constexpr uint32_t kOffFlags = 0x35C4F8;    // per character u32
constexpr uint32_t kFlagAvailable = 0x3;        // one of these two bits for everybody the story's party is made of
constexpr uint32_t kFlagJoined = 0x20000000;    // the story made them join at least once
constexpr uint32_t kFlagFollower = 0x01000000;  // in the party but only follows (not controllable)

// --- field object F ---
constexpr uint32_t kFieldActorCount = 0xDD0;  // u32
constexpr uint32_t kFieldActorList = 0xDD8;   // actor*[]
constexpr uint32_t kFieldPlayer = 0x39F48;    // actor the player controls
constexpr uint32_t kFieldCamera = 0x39F50;    // actor next to it (camera target)
constexpr uint32_t kFieldFollowers = 0x39F58;  // 3 actors that walk behind the leader
constexpr uint32_t kFieldLeaderId = 0x5A6A0;  // u16
constexpr uint32_t kFieldEventKind = 0x5A6C8; // u16, kind of the running map event, 0xFFFF = none
constexpr uint32_t kFieldBattle = 0x5A778;    // battle object: exists as long as the map does
constexpr uint32_t kBattleNumber = 0x20;     // u32 in it: 15 for btl0015
constexpr uint32_t kOffStoryFlags = 0x2A8A;  // in G: the story's flags, one bit each
constexpr uint32_t kBattleState = 0xC;        // u32 in it: 0 = no battle, 1 to 11 = its phases
// Screens showing 3D characters of their own. While one does, "me" in an animation script is the
// screen's copy of the character, not the one on the map (0x1403C8590).
struct ScreenActors {
  uint32_t object, offset, none;  // F + object -> screen; none = value at `offset` when it shows nobody
};
constexpr ScreenActors kScreens[] = {{0x5A720, 0x4C, 0xFFFFFFFF}, {0x5A740, 0xEE0, 0xFFFFFFFF}, {0x5A748, 0x50, 0}};
constexpr uint32_t kFieldEnd = 0x5AF00;
// Chests, things to pick up, doors...: "look points" { char name[], +40 position, +68 radius, +6C flags
// (1 = active), +6E type (4 = chest) }. The nearest one is offered with a balloon; the button works
// only while the balloon shows (0x1402BE540, then 0x1402E1580).
constexpr uint32_t kFieldPoints = 0x39E78;     // u32 count, then point*[] at +8
constexpr uint32_t kFieldScriptName = 0x3A824; // char[], function the map script was started with
constexpr uint32_t kFieldScriptRuns = 0x3A86C; // u32
constexpr uint32_t kFieldBalloon = 0x5A630;    // u16: 1 = placed, 2 = hidden
constexpr uint32_t kFieldNearChar = 0x5A690;   // u16 id of the person offered, 0xFFFF = nobody
constexpr uint32_t kFieldNearPoint = 0x5A694;  // u16 index of the point offered, 0xFFFF = none
constexpr uint32_t kFieldFree = 0x5ADEC;       // u8: 0 while an attack animation holds the character
constexpr uint32_t kFieldHeld = 0x5AE22;       // u8

// --- actor ---
constexpr uint32_t kActorCharId = 0x7D8;  // u16
constexpr uint32_t kActorKind = 0x7DC;    // u8, 1 = created for the party
constexpr uint32_t kActorScript = 0xA50;      // its script's state; numbered registers (u32[32]) at kScriptRegisters
constexpr uint32_t kScriptRegisters = 0x34;   // written by the script instruction 0x0A (0x1403EED60)
constexpr uint32_t kActorAngles = 0x374, kActorAngles2 = 0x1FE0, kActorAngles3 = 0x2000;  // 3 floats each, set together (0x1402511C0)
constexpr uint32_t kActorHidden = 0x7E8, kActorGone = 0x7EC;  // not a target if & 0x41, if & 2 (0x1402BB600)
constexpr uint32_t kActorClips = 0x820;      // loaded animations: node { next, -, clip }, clip + 0x40 = name
constexpr uint32_t kActorAttached = 0x828;   // u32: models attached to it (weapon...)
constexpr uint32_t kActorEffects = 0x940;    // effects loaded by its script, by number from kActorFirstEffect
constexpr uint32_t kActorFirstEffect = 128, kActorEffectCount = 32;
constexpr uint32_t kHitEffectId = 157;       // HIT in tools/enemy_anim.py; the charged one follows
constexpr uint32_t kActorSetting = 0x21C0;   // u16: not 0 = the map's table of people has placed them there (0x1402BDBD0)
constexpr uint32_t kActorPosition = 0x364;   // 3 floats
constexpr uint32_t kActorVisible = 0x610;    // float: 1 = fully drawn; the game offers no object below that
constexpr uint32_t kActorState = 0x1A54;     // u16: 0x64 running, 0x66 attacking, 0x67 putting the weapon away
constexpr uint32_t kMaxActors = 0x400;

// --- object of the map a field attack can break ---
constexpr uint32_t kBreakHealth = 0x6A8;  // u16: 0 = breaks at the first blow, 1000 and more = never
constexpr uint32_t kBreakKinds = 0x6AE;   // u16: attack it asks for: 1 slash, 2 strike, 4 thrust, 8 pierce; 0 = any

constexpr uint16_t kEmptySlot = 9999;
constexpr uint16_t kMaxCharId = rules::kMaxCharId;

// The game frees `data` only when `notOwned` is 0 (seen in 0x140139750, 0x140328240).
struct DynArrayU16 {
  uint32_t count;
  uint32_t notOwned;
  uint16_t* data;
};
static_assert(sizeof(DynArrayU16) == 0x10, "64-bit layout");

inline uint8_t* Obj() { return *reinterpret_cast<uint8_t**>(addr::kGameObjectPtr); }

// True if the memory is committed and readable: one byte of each page is read through
// ReadProcessMemory on our own process, which fails cleanly instead of raising an exception.
bool Readable(const void* p, size_t n);

}  // namespace detail
}  // namespace game
