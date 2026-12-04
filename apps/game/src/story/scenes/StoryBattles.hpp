#pragma once

#include <EventBus.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/session/story_scenes.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "field/FieldFeature.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

class StoryTournament;

// The battles the story asks for (session::StoryScenes): started on the battle screen, their
// outcome reported back to the story's script.
class StoryBattles {
public:
  // A co-op guest's battles run on the host (apps/docs/architecture/multiplayer.md, §6 decision 3):
  // with this on, a battle the story asks for is handed over (takeHandedBattle) instead of started,
  // and the story waits until finishHandedBattle gives its outcome.
  struct HandedBattle {
    // The map NPC slots the enemies are, joiners included.
    std::vector<std::int32_t> npcs;
    bool fixedFight = false;
    bool predefined = false;
  };

  explicit StoryBattles(modules::EventBus* events) : events_(events) {}

  // The battle screen's outcome and the handed battle's, then the story's next battle.
  void update(session::StoryScenes& scenes, BattleScreen& battle,
              const assets::DigimonTable* species, FieldFeature& scene,
              StoryTournament& tournament);
  // The battle screen's end, kept until the next update reads it.
  void onEvent(const BattleEnded& event) { ended_ = event.outcome; }
  void handBattlesOver(bool on) { handOver_ = on; }
  [[nodiscard]] bool handsBattlesOver() const { return handOver_; }
  // On while a partner dies: the original starts no battle while its death script holds the player.
  // A battle refused meanwhile publishes StoryBattleHeld.
  void holdBattles(bool on) { holdBattles_ = on; }
  [[nodiscard]] std::optional<HandedBattle> takeHandedBattle() {
    return std::exchange(handed_, std::nullopt);
  }
  // The handed battle's outcome, given to the story's script on the next update.
  void finishHandedBattle(game::story::BattleOutcome outcome);
  // The handed battle runs in this game after all (the host could not run it), on the next update.
  void runHandedBattleHere();

private:
  void startBattle(session::StoryScenes& scenes, BattleScreen& battle,
                   const assets::DigimonTable* species, const FieldFeature& scene,
                   const game::story::ScriptedBattle& request);
  void handOver(session::StoryScenes& scenes, const std::vector<std::size_t>& npcs,
                const game::story::ScriptedBattle& request);

  modules::EventBus* events_;
  // Whether the battle on the screen is the story's.
  bool storyBattle_ = false;
  bool handOver_ = false;
  bool holdBattles_ = false;
  std::optional<HandedBattle> handed_;
  bool handedWaits_ = false;
  // The story's ask of the battle handed over, kept to run it here; and whether to.
  std::optional<game::story::ScriptedBattle> handedRequest_;
  bool runHandedHere_ = false;
  std::optional<game::story::BattleOutcome> handedOutcome_;
  std::optional<game::battle::Outcome> ended_;
};

} // namespace dwe::app
