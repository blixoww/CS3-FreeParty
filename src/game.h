#pragma once
// Direct access to the game's data (ed8_3_PC.exe): party, field, actors, starter kits.
// Every function here must run on the game's main thread (see core.cpp).
// Code addresses: addresses.h; data layouts: game_internal.h and docs/NOTES-RE.fr.md.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "rules.h"

namespace game {

using rules::Party;
using rules::kMaxParty;

// === game.cpp: version, party, field and actors ============================================

// Checks that the running exe is the one the addresses were taken from.
bool CheckVersion(std::string* why);

// False before the game object exists (very early boot).
bool Ready();

Party ReadParty();
Party ReadReserve();

// Replaces the party (and reserve list), see rules.h for what a valid party is. The ids are
// copied into buffers owned by the mod and flagged so that the game never frees them. A player
// party is sanitized and its reserve forced consistent; a party that came from the game
// (fromGame) is put back as-is.
void WriteParty(const Party& party, const Party& reserve, bool fromGame);

// The story's party in the save, while the player's formation is in its place. An empty party erases it.
bool ReadStory(Party* party, Party* reserve, uint16_t* formation);
void WriteStory(const Party& party, const Party& reserve, const Party& formation);
// Who the story may put in its next scene although the party in memory goes without them: a scene waits forever for
// somebody who is not loaded. Nobody when the party is the story's own. Saves made before the mod kept the story's
// party in them: everybody it has available. `team`: the player's current selection.
Party StoryCast(const Party& team);

// Combat links. Those who fight: the first 4 members not in reserve, nobody while the story splits the party.
Party ReadFighting();
rules::Links ReadLinks(const Party& fighting);  // between two of them
bool SetLink(uint16_t a, uint16_t b);           // false if the game refuses (the story broke their link)
bool MenuOpen();

// "Only follows" flag of the first members: a guest the story left as a follower could not be
// played. Cleared for `party`; RestoreFollowers puts the story's flags back.
void ClearFollowers(const Party& party);
void RestoreFollowers();
void ForgetFollowers();

// Runs `fn` while the party array temporarily also contains `extras`, then puts the exact
// previous array back. Used around the game's actor sync so that extra characters get a model.
void WithPartyExtended(const Party& extras, const std::function<void()>& fn);
// Runs `fn` while the party array only contains `kept`.
void WithPartyOnly(const Party& kept, const std::function<void()>& fn);

// Number of active members (first 4) with no model on the current map, -1 without a map.
int MissingFieldActors(const Party& party);
int PartyActorCount();  // models created for the party, -1 without a map

// The field ("map") object, or null when there is none / it is not readable.
void* FieldObject();

// All the models of the map.
std::vector<uint8_t*> FieldActors();

bool InBattle();
// The battle that teaches Juna's Gunner Mode keeps an enemy from dying until somebody changes mode. When nobody who
// fights can, marks the lesson as learned, as the game does afterwards. True when it had to.
bool SkipModeLesson(const Party& party);
bool SyncAllowed();

// A menu is showing 3D characters of its own (camp, formation, costumes): not the moment to create
// or repair the ones on the map, their scripts would work on the menu's copies.
bool MenuShowsActors();  // the game's own condition before it creates the party's models

uint16_t FieldLeader();

// Runs `fn` while the game believes nobody is in reserve.
void WithoutReserve(const std::function<void()>& fn);       // character id the player controls, 0xFFFF if no map
uint16_t ControlledCharId();  // same, read from the controlled model

// Kind of the running map event (rules::IsScene), 0xFFFF when there is none.
uint16_t EventKind();
std::string EventFunction();  // script function running on the map, "" when there is none

// The object (chest, item, door...) within reach of the controlled character, and what the game makes of it.
struct ObjectInReach {
  char name[32];
  uint16_t type;
  bool offered, balloon;  // the button works when both are true
  bool free, held, scriptRuns;
  uint16_t person, state;
  uint32_t mode;
  float visible;
  bool operator==(const ObjectInReach& o) const;
};
bool FindObjectInReach(ObjectInReach& out);

// === kits.cpp: what the mod gives (docs/EQUIPEMENT-DES-PERSONNAGES.md) =====================

// Never set up by the story: no weapon, no master quartz, no craft.
bool NeverSetUp(uint16_t id);

struct Kit {
  uint16_t weapon, armor, boots, masterQuartz;
};

// Level newcomers start at: Rean's, or, when the story has not set them up (the opening battle is
// fought without them, at level 1 in memory), the highest of the story's party.
uint16_t ReferenceLevel(const Party& storyParty);

// Makes a character the story has not brought yet ready to fight, with the same game functions
// as the story's own scripts: `level` (if theirs is lower, 0 = keep theirs), weapon, armor, boots, orbment
// slots, master quartz, quartz, crafts of their level, S-craft and brave order. Does nothing for
// a character that already has something. Returns true if it was given.
bool GiveStarterKit(uint16_t id, const Kit& kit, uint16_t level);

// The orbment shop does not know the enemies: opens the quartz slots of `id`, and the one of the
// second master quartz, with the one of the sheet in it, if Rean's is open. Does nothing for a
// character without equipment.
void OpenQuartzSlots(uint16_t id);

// Gives the quartz of the sheet to an enemy who has none but the master quartz: the kits of the
// first versions came without them. Once per enemy and per save: taking them all off never brings new ones.
void FillEmptyOrbment(uint16_t id);

// The brave order of `id`, for an enemy set up before the mod had one for them.
void LearnBraveOrder(uint16_t id);

// The crafts of the sheet that `id` should know at their level: a character set up before the mod had
// one of them would only learn it at their next level.
void LearnCrafts(uint16_t id);

// Exchanges the quartz of the sheets of earlier versions for those of this one, once per enemy and per save.
// Those the player changed stay.
void ImproveQuartz(uint16_t id);

// The healing quartz and the two accessories of an enemy set up before the sheets had them. Once per enemy and per
// save; an accessory only goes to an empty place, a quartz only replaces the one the sheet had.
void GiveHealing(uint16_t id);

// The second master quartz of an enemy left without one by an earlier version, and full CP. Once per enemy
// and per save: one taken off stays off.
void CompleteSecondQuartz(uint16_t id);

// Statistics of an enemy computed again: the save keeps those of the version of the mod that wrote it.
void RefreshStats(uint16_t id);

// Puts the costumes of an enemy in the bag, unless they are there or worn.
void GiveOutfits(uint16_t id);

uint16_t Level(uint16_t id);

// In the party of the story, but only following.
bool OnlyFollows(uint16_t id);

}  // namespace game
