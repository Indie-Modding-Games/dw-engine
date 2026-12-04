#pragma once

#include <dwe/game/battle/moves.hpp>
#include <dwe/game/battle/state.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/session/inventory_adapter.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/world/CoopWorld.hpp"
#include "coop/world/CoopWorldState.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "world_map.hpp"

namespace dwe::app {

// The co-op world as this game sees it: the players, the shared facts, the maps and the NPCs.
class PlayCoopWorld {
public:
  explicit PlayCoopWorld(PlayParts& parts) : parts_(parts) {}

  // Whether the co-op room started this game (PlayStart::coop): only such a game joins the room.
  [[nodiscard]] bool coopGame() const { return parts_.coop.coopGame; }
  // Whether this is a co-op guest's game: the host's world in memory, never saved; its save
  // entries say so and its quit closes without saving (multiplayer.md, "Saves in co-op").
  [[nodiscard]] bool coopGuest() const { return parts_.coop.coopGuest; }
  // Co-op free roam (#450): the maps this player may go to now (StoryFieldLink::setCoopMapGate).
  void setCoopMapGate(std::function<bool(std::string_view to)> gate);
  // Whether the rules make `mapId` a map the whole group plays together (story.yaml:
  // coop_group_maps).
  [[nodiscard]] bool coopGroupMap(std::string_view mapId) const;
  // The other players on the island map (WorldMapScreen::setPlayers); none outside free roam.
  void showCoopOnWorldMap(std::vector<WorldMapPlayer> players) {
    parts_.venues.worldMapScreen.setPlayers(*parts_.core.scene, std::move(players));
  }
  // The player picked on the island map to go to («Go to», #450), once.
  [[nodiscard]] std::optional<game::coop::PlayerId> takeCoopGoTo() {
    return std::exchange(parts_.coop.coopGoTo, std::nullopt);
  }
  // The gym course this player's partner runs now (gym.yaml: courses), empty when none: the other
  // co-op players see who trains (#365).
  [[nodiscard]] std::string trainingCourse() const;
  // What co-op shares of this game's world after the last tick (#357, coop_world_state.hpp): its
  // story, its ground items and chests, and the map edits its scripts made in that tick (handed
  // once). Only a co-op game records the map edits.
  [[nodiscard]] CoopWorldView takeCoopWorld();
  // After co-op applied the shared world's changes of a tick: the NPCs the other players' story
  // changes (`facts`) bring to or take off this map, and those this game's own (`ownFacts`) bring
  // to it, shown once it stands still (coop_npc_presence.hpp).
  void followCoopFacts(std::span<const CoopFactChange> facts,
                       std::span<const CoopFactChange> ownFacts = {});
  // NPCs where the host's snapshots put them; with none or in a co-op battle they walk alone.
  void mirrorCoopNpcs(const PresentedCoopWorld* world, net::Millis now);
  // Co-op: this player's menus and pause no longer stop the world (shared_pause.hpp).
  void shareWorld(bool shared) { parts_.coop.worldShared = shared; }
  [[nodiscard]] bool worldShared() const { return parts_.coop.worldShared; }
  // A menu, partner page or dialog of this player's is open (localScreensBusy).
  [[nodiscard]] bool localScreensBusy() const { return playing::localScreensBusy(parts_); }
  // A menu or partner page of this player's covers the field (localMenusOpen).
  [[nodiscard]] bool localMenusOpen() const { return playing::localMenusOpen(parts_); }

private:
  PlayParts& parts_;
};

// What co-op holds of this game's field: the NPCs and fighters it leaves be, the sleep and the
// partner's death.
class PlayCoopPresence {
public:
  explicit PlayCoopPresence(PlayParts& parts) : parts_(parts) {}

  // The NPCs the other players' events hold here (coop_events.hpp): their contacts are dropped.
  void leaveNpcsBe(std::vector<std::int32_t> npcs) {
    parts_.coop.coopContacts.leaveNpcsBe(std::move(npcs));
  }
  // The field took this tick's confirm (an item, a pile, a bin): nothing else acts on that press.
  [[nodiscard]] bool fieldTookConfirm() const { return parts_.flags.fieldTookConfirm; }
  // The NPCs (by slot) fighting another player's battle on this map: they touch no one here.
  void leaveFightersBe(std::vector<std::size_t> slots) {
    parts_.coop.coopContacts.leaveFightersBe(std::move(slots));
  }
  // Another player's battle took NPCs off this map: an event whose NPC went with them ends.
  void endEventOfGoneNpc();
  [[nodiscard]] bool sleepWaitsForWorld() const { return parts_.story.sleepScreen.waitsForWorld(); }
  [[nodiscard]] bool asleep() const { return parts_.story.sleepScreen.active(); }
  [[nodiscard]] std::optional<std::int32_t> eventNpc() const;
  // The guest: the field holds while the host's battle runs (its figures are the host's).
  // A field bag or notice open then goes; the notice opens again once the battle is over.
  void holdForCoopBattle(bool on);
  [[nodiscard]] bool heldForCoopBattle() const { return parts_.coop.coopBattleHold; }
  [[nodiscard]] bool partnerDying() const { return parts_.story.deathScene.active(); }
  // The death holds co-op battles on its map, but not while the player picks its egg (#451).
  [[nodiscard]] bool partnerDeathHoldsBattles() const {
    return parts_.story.deathScene.active() && !parts_.story.eggBoxScreen.open();
  }
  // deathHoldsWakeMap: a co-op guest stays on its own wake map meanwhile.
  [[nodiscard]] bool ownDeathHoldsMap() const {
    return parts_.story.deathScene.active() || parts_.story.deathScript;
  }
  void holdCoopBattles(bool on) { parts_.scenes.storyScenes.battles().holdBattles(on); }
  [[nodiscard]] bool takeHeldCoopBattle() { return std::exchange(parts_.coop.battleHeld, false); }

private:
  PlayParts& parts_;
};

// The game's part in the co-op battles (apps/docs/architecture/multiplayer.md, §6 decision 3): an
// engine addition, the original has no online play. coop_battles.hpp drives these from the link.
// The host's part in a friendly duel between two players (#458;
// apps/docs/architecture/coop-combat.md, "Friendly duels") is here too: coop_duels.hpp asks for it,
// coop_battles.hpp shares it with the guests.
class PlayCoopBattles {
public:
  explicit PlayCoopBattles(PlayParts& parts) : parts_(parts) {}

  // Co-op battles (play/session/PlaySessionCoop.cpp, coop_battles.hpp;
  // apps/docs/architecture/multiplayer.md, §6 decision 3): one battle at a time, on the host's
  // game.
  [[nodiscard]] BattleScreen& battleScreen() { return parts_.scenes.battleScreen; }
  [[nodiscard]] const BattleScreen& battleScreen() const { return parts_.scenes.battleScreen; }
  // The host: whether a battle cannot start now (one runs, or a screen, a scene or a script holds
  // the game).
  [[nodiscard]] bool coopBattleBlocked() const;
  // The host: starts guest `owner`'s battle against the map's NPCs in `npcs` with that guest's
  // partner, where the guest and its partner stand in this field. This player's partner joins it
  // when BattleScreen::setCoopAllies names it; otherwise this player watches and helps.
  core::Result<void> startVisitorBattle(game::field::PlayerId owner,
                                        const std::vector<std::int32_t>& npcs,
                                        session::VisitingPartner visitor, bool fixedFight,
                                        bool predefined);
  // The host: a friendly duel (#458, play/session/PlaySessionDuel.cpp): `rival`'s partner against
  // this player's own, or against `visitor`'s when two guests duel, where they stand in this field.
  // Nothing of it reaches the session (BattleScreen::duelRival).
  struct DuelFighter {
    game::field::PlayerId owner = 0;
    session::VisitingPartner partner;
  };
  core::Result<void> startDuelBattle(std::optional<DuelFighter> visitor, DuelFighter rival);
  // The guest: the battles its story asks for go to the host (StorySceneGlue::handBattlesOver).
  void handBattlesToHost(bool on) { parts_.scenes.storyScenes.battles().handBattlesOver(on); }
  [[nodiscard]] std::optional<HandedStoryBattle> takeHandedBattle() {
    return std::exchange(parts_.coop.handedBattle, std::nullopt);
  }
  void finishHandedBattle(game::story::BattleOutcome outcome) {
    parts_.coop.handedBattle.reset();
    parts_.scenes.storyScenes.battles().finishHandedBattle(outcome);
  }
  // The guest: the handed battle runs in this game, solo (the host could not run it).
  void runHandedBattleHere() { parts_.scenes.storyScenes.battles().runHandedBattleHere(); }
  // The guest: what the host's battle left its partner, given as its own battle's result.
  core::Result<void> applyCoopSpoils(const game::battle::BattleResult& result);
  void useCoopBattleSounds(std::span<const std::string> enemies,
                           std::span<const std::string> partners);
  // The guest: its partner as the host's battle builds its fighter.
  [[nodiscard]] session::VisitingPartner coopFighter() const;
  [[nodiscard]] std::optional<game::battle::Fighter> coopBattleFighter() const;
  [[nodiscard]] game::story::SoundPort* coopSound();
  [[nodiscard]] const game::battle::EffectRules* coopEffectRules() const;

private:
  PlayParts& parts_;
};

// The items and names co-op shares with the other players.
class PlayCoopItems {
public:
  explicit PlayCoopItems(PlayParts& parts) : parts_(parts) {}

  [[nodiscard]] const assets::DigimonTable* speciesTable() const {
    return parts_.core.species.table();
  }
  [[nodiscard]] const game::battle::MoveCatalog* coopMoves() const;
  // The guest: the items of its bag that can be thrown in a battle, with how many it has.
  [[nodiscard]] std::vector<std::pair<std::string, std::int32_t>> coopThrowableItems() const;
  // The guest: takes one of an item from its bag for a throw; false when it has none.
  bool takeCoopItem(std::string_view itemId);
  // The text keys of the species' and the items' names, for the guest's battle document.
  [[nodiscard]] screens::NameKeys coopNameKeys() const;
  // The bag a co-op trade swaps items on (coop_trades.hpp); null in a game without one.
  [[nodiscard]] session::InventoryAdapter* coopInventory();
  [[nodiscard]] const session::InventoryAdapter* coopInventory() const;

private:
  PlayParts& parts_;
};

} // namespace dwe::app
