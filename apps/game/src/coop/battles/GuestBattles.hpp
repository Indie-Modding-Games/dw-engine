#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/battles/BattleRole.hpp"
#include "coop/battles/FollowedBattle.hpp"
#include "coop/battles/GuestBattleCommands.hpp"
#include "coop/battles/GuestBattleDocument.hpp"
#include "coop/battles/GuestBattleScene.hpp"
#include "routes/CommandPort.hpp"
#include "routes/RouteRun.hpp"

namespace dwe::app {

// What GuestBattles keeps between ticks: the battle it follows as its field and documents show it,
// and its asks.
struct GuestBattleState {
  explicit GuestBattleState(ui::Ui& ui)
      : scene{followed}, document{ui, followed}, commands{document, followed} {}
  GuestBattleState(const GuestBattleState&) = delete;
  GuestBattleState& operator=(const GuestBattleState&) = delete;

  FollowedBattle followed;
  GuestBattleScene scene;
  GuestBattleDocument document;
  GuestBattleCommands commands;
  std::uint64_t ticks = 0;
  std::vector<game::coop::PlayerId> here;
  bool roamShared = false;
  // The player whose game runs the battles this guest follows: the host, or its map's lead.
  game::coop::PlayerId runner = game::coop::HostPlayerId;
  // The ask waiting for its answer and its enemies, and those of an asked battle run here, once.
  std::optional<std::uint32_t> asked;
  std::vector<std::int16_t> askedEnemies;
  std::optional<std::vector<std::int16_t>> ranHere;
  std::optional<std::string_view> notice;
  // Whether the battle shown is the one this player asked for, whether its partner fights in it
  // beside the runner's, and whether it is a duel.
  bool ownBattle = false;
  bool allyBattle = false;
  bool duelShown = false;
  // The map of the battle, watched or not, and its enemies' NPC slots there.
  std::string battleMap;
  std::vector<std::size_t> battleNpcs;
};

// The battles a guest follows (coop-combat.md): the story's battles go to the game that runs them
// (the host, or its map's lead; PlaySession::handBattlesToHost) while it stands on the same map;
// elsewhere, or when that game cannot run one, they are the guest's own solo battles. The guest's
// field holds while a battle on its map runs, its fighters drawn where the frames put them, and the
// guest's own script gets the outcome when it ends. The guest offers its partner for the others'
// battles while it stands free on their map.
class GuestBattles final : public CommandPort {
public:
  explicit GuestBattles(ui::Ui& ui) : state_{ui} {}

  // Once per tick after the game's tick, over the link to the game that runs the battles.
  void tick(const BattleTick& tick, const CoopBattlePeer& runner, game::coop::PlayerId self,
            const CoopBattleLabelOf& labelOf);
  // This game runs its battles itself now: what it still followed goes.
  void dropWhenAlone(PlaySession& play);
  // The game that ran the battles went: the battle shown and the ask waiting go.
  void hostLeft(PlaySession* play);
  // A guest in free roam on a map the host is not on, shared with another guest: its battles are
  // asked of the host, which answers NotHere (its own) or Busy (another fights that enemy).
  void setRoamShared(bool shared) { state_.roamShared = shared; }
  // Its ask waits, or it shows the battle on its map.
  [[nodiscard]] bool followsBattle() const {
    return state_.followed.mirror.pendingAsk().has_value() ||
           (state_.followed.mirror.running().has_value() && state_.followed.watching);
  }
  [[nodiscard]] std::vector<game::coop::PlayerId> fighting() const {
    return state_.followed.mirror.fighting();
  }
  // The players of the host's duel whose partners this player does not draw (it plays on beside
  // the duel), none while it fights it or none runs.
  [[nodiscard]] std::vector<game::coop::PlayerId> hiddenPartners() const;
  [[nodiscard]] std::optional<std::vector<std::int16_t>> takeEnemiesRunHere() {
    return std::exchange(state_.ranHere, std::nullopt);
  }
  [[nodiscard]] std::optional<std::string_view> takeNotice() {
    return std::exchange(state_.notice, std::nullopt);
  }
  // The guest's battle document's commands, and the battle HUD's while it shows.
  [[nodiscard]] GuestBattleCommands& commands() { return state_.commands; }
  // The battle document's commands and the bag's Use while this player watches a battle on its
  // HUD.
  [[nodiscard]] bool takes(contract::CommandId id) const override {
    return routeTakes(state_.commands, id);
  }
  void act(contract::CommandId id, const ui::UiValue& value) override {
    static_cast<void>(routeCommand(state_.commands, id, value));
  }
  void press(const input::InputState& input) { state_.document.press(input); }
  void reset();

private:
  GuestBattleState state_;
};

} // namespace dwe::app
