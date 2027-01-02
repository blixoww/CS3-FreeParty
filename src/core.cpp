#include "core.h"

#include <algorithm>
#include <mutex>

#include "aniscript.h"
#include "characters.h"
#include "enemies.h"
#include "hiteffect.h"
#include "hook.h"
#include "log.h"
#include "menu.h"
#include "portraits.h"
#include "rules.h"
#include "tables.h"
#include "ui.h"

namespace {

// Cost of the mod's own work on the game's thread (Tick), shown in the heartbeat line.
LARGE_INTEGER g_qpf = {};
double g_tickTotalUs = 0.0, g_tickMaxUs = 0.0;
unsigned g_tickCount = 0;

void TimedTick();

constexpr UINT WM_APP_CORE = WM_APP + 0x50;  // posted to the game window: run Tick() now
constexpr UINT_PTR kTimerId = 0xC53F;
constexpr UINT kTickMs = 100;

enum class Pending { None, ApplyMine, RestoreGame, Repair };

std::mutex g_mu;  // guards everything below
Config g_cfg;
Snapshot g_snap;
Pending g_pending = Pending::None;
HWND g_ui = nullptr;
std::wstring g_markerPath;  // exists while the game runs; left behind by a crash
// A fatal exception was seen: the process may still end through ExitProcess (so DllMain's
// detach runs), and the crash marker must then stay for the safe mode of the next launch.
volatile LONG g_fatalSeen = 0;

// Main-thread only.
HWND g_gameWnd = nullptr;
WNDPROC g_origProc = nullptr;
bool g_unicodeWnd = false;
game::Party g_lastSeen;     // party seen at the previous tick
game::Party g_lastWritten;  // party the mod wrote last
game::Party g_gameReserve;  // reserve that came with the story's party
bool g_storyKnown = false;  // that party is the one of the save being played, not one remembered from another

// Time `at` (GetTickCount) reached, wrap-around safe.
bool Due(DWORD at) { return static_cast<LONG>(GetTickCount() - at) >= 0; }

void NotifyUi() {
  if (g_ui) PostMessageW(g_ui, WM_APP_REFRESH, 0, 0);
}

// --- writes (main thread, g_mu held) ---------------------------------------------------

// The enemies' data and animations are in place: without them they must never enter the party.
bool g_enemyScripts = false, g_enemyTables = false;
bool Usable(uint16_t id) {
  const CharInfo* c = FindChar(id);
  return !c || c->group != kGroupEnemy || (g_enemyScripts && g_enemyTables && enemies::Find(id) && tables::HasEnemy(id));
}
game::Party Usable(const game::Party& ids) {
  game::Party out;
  for (auto id : ids)
    if (Usable(id)) out.push_back(id);
  return out;
}

game::Party BuildTeam() { return rules::Sanitize(Usable(g_cfg.team)); }

// New 3D models stream their textures for a few seconds: opening the formation menu right
// away shows them invisible / white. The window says so until it is done.
DWORD g_modelsReadyAt = 0;
void MarkModelsLoading() {
  g_modelsReadyAt = GetTickCount() + 3000;
  g_snap.modelsLoading = true;
}

// After the player applied a formation: free the actors nobody needs any more (formation
// changed many times in one zone = no pile-up of models).
void ReleaseUnneeded() {
  if (g_cfg.preloadAll) return;
  game::Party keep = game::ReadParty();
  for (auto id : g_snap.gameParty) keep.push_back(id);
  for (auto id : g_cfg.team) keep.push_back(id);
  for (auto id : game::StoryCast(g_cfg.team)) keep.push_back(id);
  hook::ReleaseActorsExcept(keep);
}

// Models of the party just written. With a menu open that shows characters, it waits until it closes.
bool g_actorsPending = false;
void UpdateActors() {
  g_actorsPending = !hook::RefreshFieldActors();
  if (g_actorsPending) return;
  hook::EnsureLeaderInParty(game::ReadParty());
  ReleaseUnneeded();
  MarkModelsLoading();
}

void WriteMine() {
  game::Party team = BuildTeam();
  if (team.empty()) return;
  if (g_cfg.giveStarterKit) {
    const uint16_t level = g_cfg.raiseLevel ? game::ReferenceLevel(g_snap.gameParty) : 0;
    for (auto id : team) game::GiveStarterKit(id, KitFor(g_cfg, id), level);
  }
  const game::Party recent = rules::MostRecent(team, g_cfg.recent);
  if (recent != g_cfg.recent) ConfigSaveRecent(g_cfg.recent = recent);
  game::ClearFollowers(team);
  game::WriteParty(team, rules::ReserveOf(team), false);
  if (g_storyKnown) game::WriteStory(g_snap.gameParty, g_gameReserve, team);
  g_lastWritten = game::ReadParty();
  g_lastSeen = g_lastWritten;
  g_snap.mineActive = true;
  UpdateActors();  // new members get their 3D actor now, no zone change needed
  Log("wrote player party: %ls | reserve: %ls", TeamToString(g_lastWritten).c_str(),
      TeamToString(game::ReadReserve()).c_str());
}

bool WriteGame() {
  if (g_snap.gameParty.empty()) return false;
  game::WriteParty(g_snap.gameParty, g_gameReserve, true);
  game::RestoreFollowers();
  g_lastWritten = game::ReadParty();
  g_lastSeen = g_lastWritten;
  g_snap.mineActive = false;
  UpdateActors();
  Log("restored game party: %ls | reserve: %ls", IdsToString(g_snap.gameParty).c_str(),
      IdsToString(g_gameReserve).c_str());
  return true;
}

void RememberGameParty(const game::Party& party, const game::Party& reserve) {
  g_snap.gameParty = party;
  g_gameReserve = reserve;
  g_storyKnown = true;
  g_cfg.lastGameParty = party;
  g_cfg.lastGameReserve = reserve;
  ConfigSaveGameParty(party, reserve);
}

// --- main-thread tick -------------------------------------------------------------------
// Tick() runs every 100 ms on the game's thread, g_mu held. Each step below is one concern;
// they run in this order.

// Characters kept loaded on every map: the story's party (its scenes need them), the player's
// formation (field switch) and, as an option, everyone playable. Read by the actor hook, on
// this same thread.
void UpdatePreload() {
  game::Party preload;
  if (g_cfg.preloadAll)
    for (const auto& c : kChars)
      if (c.group != kGroupEnemy) preload.push_back(c.id);  // they come with the formation only (30 at most)
  for (auto id : g_snap.gameParty) preload.push_back(id);
  for (auto id : g_cfg.team) preload.push_back(id);
  hook::SetPreload(Usable(preload), Usable(g_snap.gameParty), g_snap.mineActive ? g_lastWritten : game::Party(), g_cfg.team);
}

bool g_byStory = false;  // the pending Apply comes from the priority setting, not from a click

// `cur` is a formation of the player's: the current one, the one the save says, or with people the story never has.
bool WrittenByTheMod(const game::Party& cur) {
  game::Party story, reserve;
  uint16_t formation = 0;
  return (!g_cfg.team.empty() && rules::SameSet(cur, BuildTeam())) ||
         std::any_of(cur.begin(), cur.end(), [](uint16_t id) { return id >= rules::kStoryIds; }) ||
         (game::ReadStory(&story, &reserve, &formation) && formation == rules::FormationKey(cur));
}

// The story's party is the one of the save being played. Only one used to be remembered, for all of them: an earlier
// save was played with the party of a later moment, and its next scene waited forever for those who were not loaded.
void FollowSave() {
  if (!g_snap.inGame) return;
  game::Party story, reserve;
  uint16_t formation = 0;
  const bool kept = game::ReadStory(&story, &reserve, &formation);
  if (!g_snap.mineActive) {
    if (kept) game::WriteStory({}, {}, {});
  } else if (kept) {
    if (rules::SameSet(story, g_snap.gameParty)) {
      g_storyKnown = true;
    } else {
      RememberGameParty(story, reserve);
      Log("story's party of this save: %ls", IdsToString(story).c_str());
    }
  } else {
    static game::Party s_said;
    g_storyKnown = false;
    const game::Party cast = game::StoryCast(g_cfg.team);
    if (cast != s_said) Log("save without the story's party: kept loaded: %ls", IdsToString(cast).c_str());
    s_said = cast;
  }
}

// The party in memory changed since the last tick: formation menu, loaded save, or the story.
// Returns true if it changed.
bool FollowPartyChanges(const game::Party& cur) {
  if (cur == g_lastSeen) return false;
  const bool inPlace = g_snap.mineActive && cur == g_lastWritten;  // not after the title screen, whatever was written before it
  if (!g_lastWritten.empty() && cur != g_lastWritten && g_snap.mineActive && rules::SameSet(cur, g_lastWritten)) {
    // Same members, new order: the player used the formation menu. Keep that order for
    // the player's own picks.
    g_lastWritten = cur;
    game::Party picks;
    for (auto id : cur)
      if (std::find(g_cfg.team.begin(), g_cfg.team.end(), id) != g_cfg.team.end()) picks.push_back(id);
    g_cfg.team = picks;
    ConfigSaveGeneral(g_cfg);
    Log("formation reordered in game: %ls", TeamToString(cur).c_str());
  } else if (!inPlace && g_snap.inGame && rules::Consistent(cur, game::ReadReserve()) && WrittenByTheMod(cur)) {
    // A save made with the player's formation was loaded: it is still "mine", and is not the
    // story's party (FollowSave finds that one).
    g_lastWritten = cur;
    g_snap.mineActive = true;
    Log("loaded party is the player's formation: %ls", TeamToString(cur).c_str());
  } else if (!inPlace) {
    // The game (script, loaded save, title screen...) set a new party.
    g_snap.mineActive = false;
    game::ForgetFollowers();  // the story (or another save) decides again
    if (g_snap.inGame) RememberGameParty(cur, game::ReadReserve());
    Log("game set party: %ls", IdsToString(cur).c_str());
    if (g_snap.priorityMine && !g_snap.safeMode && g_snap.inGame && !g_cfg.team.empty()) {
      g_pending = Pending::ApplyMine;  // done by RunPendingRequest, after the battle if there is one
      g_byStory = true;
      g_snap.message = Tr(L"The story changed the party: your formation was put back.", L"L'histoire a changé l'équipe : ta formation a été remise.");
    } else if (g_snap.inGame) {
      g_snap.message = Tr(L"The story changed the party.", L"L'histoire a changé l'équipe.");
    }
  }
  g_lastSeen = game::ReadParty();
  return true;
}

// Safety net: while our party is in place, it must stay consistent (reserve included).
// Returns true if it had to be repaired.
bool KeepPartyConsistent() {
  if (!g_snap.mineActive || game::InBattle()) return false;
  game::Party p = game::ReadParty(), r = game::ReadReserve();
  if (rules::Consistent(p, r)) return false;
  Log("inconsistent party detected (party=%ls reserve=%ls): fixing", IdsToString(p).c_str(), IdsToString(r).c_str());
  WriteMine();
  g_snap.message = Tr(L"Inconsistent party detected and repaired automatically.", L"Équipe incohérente détectée et réparée automatiquement.");
  return true;
}

// Requests from the window (Apply, Restore, Repair). Returns true if there was one.
bool RunPendingRequest() {
  const Pending todo = g_pending;
  if (todo == Pending::None) return false;
  // Never while fighting: the battle holds on to the party it started with.
  if (g_snap.inGame && game::InBattle()) {
    if (g_snap.waitingBattle) return false;
    g_snap.waitingBattle = true;
    return true;
  }
  g_snap.waitingBattle = false;
  g_pending = Pending::None;
  const bool byStory = g_byStory;
  g_byStory = false;
  if (!g_snap.inGame) {
    g_snap.message = Tr(L"Load a save first.", L"Charge une partie d'abord.");
  } else if (todo == Pending::ApplyMine) {
    if (BuildTeam().empty()) {
      g_snap.message = Tr(L"Tick at least one character.", L"Coche au moins un personnage.");
    } else {
      WriteMine();
      if (!byStory) g_snap.message = Tr(L"Your formation is applied.", L"Ta formation est appliquée.");
    }
  } else if (todo == Pending::RestoreGame) {
    if (!g_snap.mineActive)
      g_snap.message = Tr(L"This already is the game's formation.", L"C'est déjà la formation prévue par le jeu.");
    else if (WriteGame())
      g_snap.message = Tr(L"The game's formation is back.", L"Formation prévue par le jeu remise.");
    else
      g_snap.message = Tr(L"No game formation known yet.", L"Aucune formation du jeu connue pour l'instant.");
  } else if (todo == Pending::Repair) {
    if (WriteGame()) {
      g_snap.message = Tr(L"Repaired: story formation back, priority to the game.", L"Réparé : formation de l'histoire remise, priorité au jeu.");
    } else {
      // No story party known: at least make the current one consistent.
      game::Party p = rules::Sanitize(game::ReadParty());
      if (p.empty()) p = {0};  // Rean alone is always valid
      game::WriteParty(p, rules::ReserveOf(p), false);
      g_lastWritten = g_lastSeen = game::ReadParty();
      hook::RefreshFieldActors();
      g_snap.mineActive = false;
      g_snap.message = Tr(L"Repaired: current party put in order, priority to the game.", L"Réparé : équipe actuelle remise en ordre, priorité au jeu.");
    }
    g_snap.safeMode = false;
  }
  return true;
}

// Heartbeat: proves in the log that this loop keeps running.
void Heartbeat() {
  static DWORD s_nextBeat = 0;
  static unsigned s_ticks = 0;
  ++s_ticks;
  if (!Due(s_nextBeat)) return;
  s_nextBeat = GetTickCount() + 60000;
  Log("alive: %u ticks, party %ls | mod work: %.0f us avg, %.0f us max per tick | party actors on the map: %d",
      s_ticks, IdsToString(game::ReadParty()).c_str(), g_tickCount ? g_tickTotalUs / g_tickCount : 0.0, g_tickMaxUs,
      game::PartyActorCount());
  g_tickTotalUs = g_tickMaxUs = 0.0;
  g_tickCount = 0;
}

uint16_t g_savedLeader = 0xFFFF;  // who the player controlled before the story took over
bool g_mapDuringScene = false;    // a map started since: the scene may go on there

// Who must have control if the game is about to give it to `leader`: 0xFFFF outside scenes.
uint16_t StoryLeader(uint16_t leader) {
  const auto& story = g_snap.gameParty;
  if (g_savedLeader == 0xFFFF || !g_snap.mineActive || story.empty()) return 0xFFFF;
  return std::find(story.begin(), story.end(), leader) != story.end() ? leader : story[0];
}

// Scenes: if the controlled character is not one the story expects, control goes to the story's
// leader for the scene and comes back afterwards (never during a battle: some are fought in the
// middle of a scene). The player's own actions (jump, chest...) keep control, and so does a mount:
// a chest opens for the character standing next to it, and stayed shut when control went away.
void FollowScenes() {
  static uint16_t s_kind = rules::kNone;
  if (!g_snap.inGame) {
    s_kind = rules::kNone;
    g_savedLeader = 0xFFFF;
    return;
  }
  if (game::InBattle()) return;
  static DWORD s_backAt = 0;  // when to give control back, once the event is over
  const uint16_t kind = game::EventKind();
  if (kind != s_kind) {
    s_kind = kind;  // may change without a pause: some switches start a scene
    if (kind != rules::kNone) {
      const uint16_t leader = game::FieldLeader();
      const auto& story = g_snap.gameParty;
      const std::string function = game::EventFunction();
      const bool scene = rules::IsScene(kind, function.c_str());
      Log("map event, kind %u, %s%s", kind, function.c_str(), scene ? "" : " (player's action, control kept)");
      if (scene && g_snap.mineActive && g_savedLeader == 0xFFFF && !story.empty() && leader != 0xFFFF &&
          game::ControlledCharId() < rules::kMaxCharId && std::find(story.begin(), story.end(), leader) == story.end()) {
        g_savedLeader = leader;  // first: the leader hook then lets a member in reserve have control
        g_mapDuringScene = false;
        if (hook::ChangeLeader(story[0])) Log("scene: control goes from %u to the story's leader %u", leader, game::FieldLeader());
        else g_savedLeader = 0xFFFF;
      }
    } else {
      s_backAt = GetTickCount() + (g_mapDuringScene ? 400 : 0);
    }
  }
  if (kind == rules::kNone && g_savedLeader != 0xFFFF && Due(s_backAt)) {
    const uint16_t back = g_savedLeader;
    g_savedLeader = 0xFFFF;
    const game::Party now = game::ReadParty();
    if (std::find(now.begin(), now.end(), back) != now.end() && hook::ChangeLeader(back)) Log("scene over: control back to %u", back);
  }
}

// For the log: what the game does with an object the controlled character can reach (chest, thing to
// pick up, door...). It must be offered, and its balloon shown, for the button to do anything.
void FollowObjects() {
  static game::ObjectInReach s_last{};
  static int s_lines = 0;
  game::ObjectInReach o;
  if (!g_snap.inGame || s_lines >= 200 || game::InBattle() || !game::FindObjectInReach(o)) return;
  if (o == s_last) return;
  s_last = o;
  ++s_lines;
  Log("object in reach of %u: %s (type %u) %s, balloon %s | free %d, held %d, script %d, person %u, state %X, visible %.2f, mode %X",
      game::ControlledCharId(), o.name, o.type, o.offered ? "offered" : "NOT offered", o.balloon ? "shown" : "hidden", o.free, o.held,
      o.scriptRuns, o.person, o.state, o.visible, static_cast<unsigned>(o.mode));
}

// What the window shows. Returns true if something it shows changed.
bool UpdateSnapshot() {
  bool changed = false;
  if (g_snap.modelsLoading && Due(g_modelsReadyAt)) {
    g_snap.modelsLoading = false;
    changed = true;
  }
  g_snap.current = game::ReadParty();
  g_snap.team = g_cfg.team;
  // Field check: keep the last answer while there is no field (battle, menus, loading).
  int missing = g_snap.inGame ? game::MissingFieldActors(g_snap.current) : 0;
  bool stale = missing < 0 ? g_snap.fieldStale : missing > 0;
  if (stale != g_snap.fieldStale) {
    g_snap.fieldStale = stale;
    changed = true;
  }
  return changed;
}

uint64_t g_statsDone = 0;  // enemies whose statistics were computed again since the map was loaded

// Before each map is loaded, and the first one comes before the first tick: the game resumes the
// last save by itself. Without the story's party in the preload list, its next scene started a
// battle with characters who were not there ("Designated character that does not exist").
void BeforeMap() {
  const bool tables = tables::EnsureEnemies(true);
  std::unique_lock<std::mutex> lock(g_mu, std::try_to_lock);
  for (int i = 0; i < 20 && !lock.owns_lock(); ++i) Sleep(5), (void)lock.try_lock();  // the window reads it
  if (!lock.owns_lock()) return Log("map start: busy, characters to keep unchanged");
  g_enemyTables = tables;
  g_mapDuringScene = true;
  g_statsDone = 0;
  UpdatePreload();
}

// What an enemy who came once must have, whatever version of the mod set them up: the party's at every
// tick, the others in turn, since the camp menu shows them too.
void CompleteEnemies() {
  static size_t s_next = 0;
  game::Party ids = game::ReadParty();
  ids.push_back(enemies::kEnemies[s_next++ % enemies::kEnemyCount].id);
  for (auto id : ids)
    if (enemies::Find(id) && tables::HasEnemy(id)) {
      game::OpenQuartzSlots(id);
      game::FillEmptyOrbment(id);
      game::ImproveQuartz(id);
      game::GiveHealing(id);
      game::CompleteSecondQuartz(id);
      game::LearnCrafts(id);
      game::LearnBraveOrder(id);
      game::GiveOutfits(id);
      if (!(g_statsDone >> id & 1)) game::RefreshStats(id);
      g_statsDone |= 1ull << id;
    }
}

// Everybody who already came, for the reserve of the sub-menus, which has no room for all of them: the story's party
// first (the player's formation hides it), then the last ones the player had, then the others.
game::Party AwayCharacters() {
  game::Party ids = rules::MostRecent(g_snap.gameParty, g_cfg.recent), out;
  for (const auto& c : kChars) ids.push_back(c.id);
  for (auto id : Usable(rules::MostRecent(ids, {})))
    if (!game::NeverSetUp(id) && !game::OnlyFollows(id)) out.push_back(id);
  return out;
}

// The game keeps the combat links from one battle to the next, but cuts those of whoever leaves the party, which
// happens each time the story takes its own back. They are remembered, and put back when both fight again.
void FollowLinks() {
  static game::Party s_fighting;
  static rules::Links s_links;
  static DWORD s_chosenUntil = 0;  // the player can change them in battle and in the menu; a battle gives them back a little later
  static bool s_chosen = false;
  if (!g_snap.inGame) return;
  if (game::InBattle() || game::MenuOpen()) {
    s_chosen = true;
    s_chosenUntil = GetTickCount() + 3000;
    return;
  }
  const game::Party fighting = game::ReadFighting();
  if (fighting.size() < 2) return;
  if (s_chosen && Due(s_chosenUntil)) s_chosen = false;
  const bool same = rules::SameSet(fighting, s_fighting);
  rules::Links now = game::ReadLinks(fighting);
  if (same && now == s_links) return;
  // A link gone during a scene, or along with a change of party, was cut by the story.
  rules::Links known = rules::Remember(g_cfg.links, now, fighting, same && s_chosen && game::EventKind() == 0xFFFF);
  for (const auto& l : rules::MissingLinks(known, now, fighting))
    Log("combat link of %ls and %ls %s", CharName(l.first).c_str(), CharName(l.second).c_str(),
        game::SetLink(l.first, l.second) ? "put back" : "refused by the game");
  now = game::ReadLinks(fighting);
  known = rules::Remember(known, now, fighting, false);
  if (known != g_cfg.links) ConfigSaveLinks(g_cfg.links = known);
  s_fighting = fighting;
  s_links = now;
}

void Tick() {
  std::lock_guard<std::mutex> lock(g_mu);
  // Another thread is in the actor sync: the party in memory is the temporary, extended one.
  if (!g_snap.versionOk || !game::Ready() || hook::SyncRunning()) return;
  g_enemyTables = tables::EnsureEnemies();  // before anything can create one of them
  UpdatePreload();

  const game::Party cur = game::ReadParty();
  g_snap.inGame = !cur.empty();
  bool changed = FollowPartyChanges(cur);
  FollowSave();
  changed |= KeepPartyConsistent();
  changed |= RunPendingRequest();
  FollowLinks();

  if (g_snap.inGame && g_enemyTables && !game::InBattle()) CompleteEnemies();
  menu::SetAway(g_snap.inGame && g_cfg.menuEveryone ? AwayCharacters() : game::Party());
  if (g_actorsPending && g_snap.inGame && !game::InBattle()) UpdateActors();
  if (game::SkipModeLesson(cur)) Log("battle lesson on changing mode: nobody here can, marked as learned");
  hook::RepairEnemyActors();
  hook::FlyEnemies(g_savedLeader != 0xFFFF);
  hiteffect::Update();
  hiteffect::FaceTarget();
  portraits::UseIcons();

  Heartbeat();
  FollowScenes();
  if (g_snap.inGame && g_savedLeader == 0xFFFF) {
    hook::PutAwayStrays(game::ReadParty(), rules::MostRecent(g_snap.gameParty, game::StoryCast(g_cfg.team)));
    hook::KeepPeople();
  }
  FollowObjects();
  changed |= UpdateSnapshot();
  if (changed) NotifyUi();
}

// The game often never finishes closing: once its objects are being freed there is nothing left to save, so a
// process still there after kClosingMs is ended, and the log says where its main thread was.
constexpr DWORD kClosingMs = 4000;
struct Stuck {
  HANDLE thread;
  CONTEXT context;
  uintptr_t stack[512];
  SIZE_T read;
} g_stuck;

DWORD WINAPI EndIfStuck(void*) {
  Sleep(kClosingMs + 1000);  // the thread below may itself wait for a lock of the stuck one
  TerminateProcess(GetCurrentProcess(), 0);
  return 0;
}

DWORD WINAPI ReportIfStuck(void*) {
  Sleep(kClosingMs);
  Stuck& s = g_stuck;
  s.context.ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
  if (s.thread && SuspendThread(s.thread) != static_cast<DWORD>(-1)) {
    if (GetThreadContext(s.thread, &s.context))
      ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(s.context.Rsp), s.stack, sizeof(s.stack), &s.read);
    ResumeThread(s.thread);
  }
  std::string calls;
  char text[24];
  size_t found = 0;
  for (size_t i = 0; i < s.read / 8 && found < 24; ++i)
    if (s.stack[i] > 0x140001000 && s.stack[i] < 0x1407EA000) {  // may be a return address in the game's code
      snprintf(text, sizeof(text), " %llX", static_cast<unsigned long long>(s.stack[i]));
      calls += text;
      ++found;
    }
  Log("still closing after %lu ms: ended by the mod. At %llX, rcx %llX, stack:%s", kClosingMs,
      static_cast<unsigned long long>(s.context.Rip), static_cast<unsigned long long>(s.context.Rcx), calls.c_str());
  TerminateProcess(GetCurrentProcess(), 0);
  return 0;
}

// The game starts closing normally (game thread): its objects go away one after the other.
bool g_closing = false;
void OnGameClosing() {
  g_closing = true;
  Log("game closing");
  if (!g_fatalSeen && !g_markerPath.empty()) DeleteFileW(g_markerPath.c_str());
  DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_stuck.thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
  for (auto run : {&ReportIfStuck, &EndIfStuck})
    if (HANDLE t = CreateThread(nullptr, 0, run, nullptr, 0, nullptr)) CloseHandle(t);
}

void TimedTick() {
  if (g_closing) return;
  if (!g_qpf.QuadPart) QueryPerformanceFrequency(&g_qpf);
  LARGE_INTEGER a, b;
  QueryPerformanceCounter(&a);
  Tick();
  QueryPerformanceCounter(&b);
  const double us = static_cast<double>(b.QuadPart - a.QuadPart) * 1e6 / static_cast<double>(g_qpf.QuadPart);
  g_tickTotalUs += us;
  if (us > g_tickMaxUs) g_tickMaxUs = us;
  ++g_tickCount;
}

LRESULT CALLBACK GameWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  if (msg == WM_APP_CORE) {
    if (wp == 1) SetTimer(hwnd, kTimerId, kTickMs, nullptr);
    TimedTick();
    return 0;
  }
  if (msg == WM_TIMER && wp == kTimerId) {
    TimedTick();
    return 0;
  }
  return g_unicodeWnd ? CallWindowProcW(g_origProc, hwnd, msg, wp, lp)
                      : CallWindowProcA(g_origProc, hwnd, msg, wp, lp);
}

// --- crash diagnostics --------------------------------------------------------------------

LONG CALLBACK CrashLogger(EXCEPTION_POINTERS* ep) {
  static LONG logged = 0;
  DWORD code = ep->ExceptionRecord->ExceptionCode;
  bool fatal = code == EXCEPTION_ACCESS_VIOLATION || code == EXCEPTION_ILLEGAL_INSTRUCTION ||
               code == EXCEPTION_STACK_OVERFLOW || code == EXCEPTION_INT_DIVIDE_BY_ZERO ||
               code == 0xC0000374 /* heap corruption */;
  if (fatal) InterlockedExchange(&g_fatalSeen, 1);
  if (fatal && InterlockedIncrement(&logged) <= 5) {
    // Only reads plain fields: safe enough inside an exception handler.
    Log("EXCEPTION 0x%08lX at %p (mod party active=%d, party=%ls)", code,
        ep->ExceptionRecord->ExceptionAddress, g_snap.mineActive ? 1 : 0,
        IdsToString(g_lastSeen).c_str());
    const CONTEXT* c = ep->ContextRecord;
    Log("  rax=%016llX rbx=%016llX rcx=%016llX rdx=%016llX rsi=%016llX rdi=%016llX", c->Rax, c->Rbx, c->Rcx, c->Rdx,
        c->Rsi, c->Rdi);
    Log("  r8=%016llX r9=%016llX r12=%016llX r13=%016llX r14=%016llX r15=%016llX rsp=%016llX", c->R8, c->R9, c->R12,
        c->R13, c->R14, c->R15, c->Rsp);
    // Return addresses on the stack (callers), for locating the crash.
    const auto* sp = reinterpret_cast<const uint64_t*>(c->Rsp);
    char line[256];
    int len = 0, shown = 0;
    for (int i = 0; i < 256 && shown < 12; ++i) {
      uint64_t v = 0;
      SIZE_T got = 0;
      if (!ReadProcessMemory(GetCurrentProcess(), sp + i, &v, 8, &got)) break;
      if (v >= 0x140001000 && v < 0x1407EA000) {  // the game's code
        len += wsprintfA(line + len, " %lX", static_cast<unsigned long>(v - 0x140000000));
        ++shown;
      }
    }
    line[len] = 0;
    Log("  stack:%s", line);
  }
  return EXCEPTION_CONTINUE_SEARCH;  // never swallow: the game's own crash reporter runs
}

// --- boot -----------------------------------------------------------------------------------

struct FindCtx {
  DWORD pid;
  HWND found;
};

BOOL CALLBACK FindGameWindow(HWND hwnd, LPARAM lp) {
  auto* ctx = reinterpret_cast<FindCtx*>(lp);
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid != ctx->pid || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
  if (IsUiWindow(hwnd)) return TRUE;
  RECT r;
  GetClientRect(hwnd, &r);
  if (r.right - r.left < 320) return TRUE;  // splash / helper windows
  ctx->found = hwnd;
  return FALSE;
}

void Hook(HWND hwnd) {
  g_gameWnd = hwnd;
  g_unicodeWnd = IsWindowUnicode(hwnd);
  g_origProc = reinterpret_cast<WNDPROC>(
      g_unicodeWnd ? SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameWndProc))
                   : SetWindowLongPtrA(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameWndProc)));
  PostMessageW(hwnd, WM_APP_CORE, 1, 0);  // starts the timer from the game thread
  Log("hooked game window %p (unicode=%d)", hwnd, g_unicodeWnd);
}

// The folder above bin\\x64, where the game's program is.
std::wstring GameDir() {
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  std::wstring dir = path;
  for (int i = 0; i < 3; ++i) dir.resize(std::min(dir.find_last_of(L'\\'), dir.size()));
  return dir;
}

DWORD WINAPI BootThread(LPVOID) {
  std::string why;
  bool ok = game::CheckVersion(&why);
  {
    std::lock_guard<std::mutex> lock(g_mu);
    g_snap.versionOk = ok;
    if (!ok) g_snap.message = Tr(L"Unknown game version: the mod is turned off.", L"Version du jeu non reconnue : le mod est désactivé.");
  }
  if (ok) {
    Log("game version OK");
    bool hooked = hook::InstallPartyActorHook();
    aniscript::LoadPack(GameDir());
    const bool scripts = aniscript::InstallHooks();
    const bool enemiesOn = hook::InstallMapStartHook(&BeforeMap) && hook::InstallChatterHook() && scripts;
    if (enemiesOn) portraits::Start();
    else Log("enemy animations unavailable: enemies turned off");
    hook::InstallCloseHook(&OnGameClosing);
    hook::InstallLeaderHook(&StoryLeader);
    hook::InstallTidyHook();
    hook::InstallPeopleHook();
    hiteffect::InstallBreakHook();
    if (!menu::InstallHooks()) Log("menus: not all of them could be adapted");
    if (g_cfg.gameDebugLog) hook::InstallGameDebugLog();
    std::lock_guard<std::mutex> lock(g_mu);
    g_snap.actorHook = hooked;
    g_enemyScripts = enemiesOn;
  }
  if (!ok)
    Log("game version NOT recognised (%s): mod disabled", why.c_str());
  UiStart(g_cfg.hotkey);
  if (!ok) return 0;

  // Find the game window, and find it again if the game recreates it (display mode change).
  for (;;) {
    if (!g_gameWnd || !IsWindow(g_gameWnd)) {
      FindCtx ctx{GetCurrentProcessId(), nullptr};
      EnumWindows(FindGameWindow, reinterpret_cast<LPARAM>(&ctx));
      if (ctx.found) Hook(ctx.found);
    }
    Sleep(1000);
  }
}

void Kick() {
  if (g_gameWnd) PostMessageW(g_gameWnd, WM_APP_CORE, 0, 0);
}

}  // namespace

void CoreStart(HMODULE, const std::wstring& iniPath) {
  ConfigSetPath(iniPath);
  g_cfg = ConfigLoad();
  SetLang(LangFromCode(g_cfg.language));
  if (!g_cfg.enabled) {
    Log("Enabled=0 in the .ini: mod off");
    return;
  }
  AddVectoredExceptionHandler(0, CrashLogger);

  // Crash marker: present at startup means the previous session did not end normally.
  g_markerPath = iniPath.substr(0, iniPath.find_last_of(L'\\') + 1) + L"CS3FreeParty.running";
  bool crashed = GetFileAttributesW(g_markerPath.c_str()) != INVALID_FILE_ATTRIBUTES;
  HANDLE h = CreateFileW(g_markerPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
  if (h != INVALID_HANDLE_VALUE) CloseHandle(h);

  g_snap.priorityMine = g_cfg.priorityMine;
  g_snap.team = g_cfg.team;
  g_snap.gameParty = g_cfg.lastGameParty;
  g_gameReserve = g_cfg.lastGameReserve;
  g_snap.message = Tr(L"Ready.", L"Prêt.");
  if (crashed) {
    g_snap.safeMode = true;
    g_snap.priorityMine = false;  // nothing is applied automatically until the player says so
    g_snap.message =
Tr(L"The game did not close normally last time: safe mode (priority to the game). "
           L"Use \"Repair\" if the party looks wrong.",
           L"Le jeu ne s'est pas fermé normalement la dernière fois : mode sûr (priorité au jeu). "
           L"Utilise « Réparer » si l'équipe semble anormale.");
    Log("previous session did not exit cleanly: safe mode");
  }
  Log("config: hotkey=%ls priority=%s team=%ls presets=%u", HotkeyName(g_cfg.hotkey).c_str(),
      g_cfg.priorityMine ? "mine" : "game", TeamToString(g_cfg.team).c_str(),
      static_cast<unsigned>(g_cfg.presets.size()));
  CloseHandle(CreateThread(nullptr, 0, BootThread, nullptr, 0, nullptr));
}

void CoreShutdown() {
  if (g_fatalSeen) {
    Log("exit after a crash: crash marker kept (safe mode next time)");
    return;
  }
  if (!g_markerPath.empty()) DeleteFileW(g_markerPath.c_str());
  Log("clean exit");
}

Snapshot CoreSnapshot() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_snap;
}

Config CoreConfig() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_cfg;
}

void CoreSetTeam(const game::Party& team) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_cfg.team = team;
  g_snap.team = team;
  ConfigSaveGeneral(g_cfg);
}

void CoreSetPriority(bool mine) {
  {
    std::lock_guard<std::mutex> lock(g_mu);
    g_cfg.priorityMine = mine;
    g_snap.priorityMine = mine;
    if (mine) g_snap.safeMode = false;  // explicit choice of the player
    ConfigSaveGeneral(g_cfg);
    g_pending = mine ? Pending::ApplyMine : Pending::RestoreGame;
  }
  Kick();
}

void CoreApplyMine() {
  {
    std::lock_guard<std::mutex> lock(g_mu);
    g_pending = Pending::ApplyMine;
  }
  Kick();
}

void CoreRestoreGame() {
  {
    std::lock_guard<std::mutex> lock(g_mu);
    g_pending = Pending::RestoreGame;
    // Going back to the game's party while "my formation" has priority would be undone at
    // the next story change, so priority goes back to the game as well.
    g_cfg.priorityMine = false;
    g_snap.priorityMine = false;
    ConfigSaveGeneral(g_cfg);
  }
  Kick();
}

void CoreRepair() {
  {
    std::lock_guard<std::mutex> lock(g_mu);
    g_pending = Pending::Repair;
    g_cfg.priorityMine = false;
    g_snap.priorityMine = false;
    ConfigSaveGeneral(g_cfg);
  }
  Kick();
}

void CoreSetHideAfterApply(bool on) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_cfg.hideAfterApply = on;
  ConfigSaveGeneral(g_cfg);
}

void CoreSetLanguage(Lang lang) {
  std::lock_guard<std::mutex> lock(g_mu);
  SetLang(lang);
  g_cfg.language = LangCode(lang);
  ConfigSaveGeneral(g_cfg);
}

HWND CoreGameWindow() { return g_gameWnd; }

void CoreSetUiWindow(HWND ui) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_ui = ui;
}

void CoreSavePreset(const std::wstring& name, const game::Party& team) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_cfg.presets[name] = team;
  ConfigSavePreset(name, team);
}

void CoreDeletePreset(const std::wstring& name) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_cfg.presets.erase(name);
  ConfigDeletePreset(name);
}
