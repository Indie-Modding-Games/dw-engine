#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "coop/battles/BattleRole.hpp"
#include "coop/battles/FollowedBattle.hpp"
#include "coop/battles/GuestBattleHud.hpp"

namespace dwe::app {

class PlaySession;

// The guest's battle document (packages/content/packs/game/ui/coop_battle): the host's battle as
// this player sees it, with the orders of the starter and the help of the other player.
inline constexpr std::string_view CoopBattleDocument = "coop_battle";
// Its commands: an order for the partner (a game::battle::Command's number), a cheer, an item of
// the bag thrown (its id) and the end box closed.
inline constexpr std::string_view CoopBattleOrderCommand = "coop_battle_order";
inline constexpr std::string_view CoopBattleCheerCommand = "coop_battle_cheer";
inline constexpr std::string_view CoopBattleItemCommand = "coop_battle_item";
// The partner this player's next items fly to (a fighter's number; the same again picks none,
// so they fly to this player's own partner, or the fighting one).
inline constexpr std::string_view CoopBattleTargetCommand = "coop_battle_target";
inline constexpr std::string_view CoopBattleCloseCommand = "coop_battle_close";
// Its settings (packages/content/packs/ui/contract.yaml lists them all); each publish counts the
// revision up.
inline constexpr std::string_view CoopBattleRevisionSetting = "coop_battle.revision";

// What a guest shows of the battle it follows: the coop_battle document's end box and lists, and
// the battle HUD (the battle document) as the host's frames fill it; and what its commands and
// buttons ask of the battle (FollowedBattle::actions).
class GuestBattleDocument {
public:
  GuestBattleDocument(ui::Ui& ui, FollowedBattle& followed)
      : ui_{&ui}, followed_{&followed}, hud_{ui, followed} {}

  // This tick's game, how its players are named and the tick count (the foes' bars).
  void bind(PlaySession* play, CoopBattleLabelOf labelOf, std::uint64_t tick);
  void publish();
  void stepHud() { hud_.step(); }
  // Whether the battle HUD of the followed battle is up: the battle document's commands are its.
  [[nodiscard]] bool hudShown() const { return hud_.shown(); }
  void hide();
  // The guest's battle document's commands, and the battle HUD's while it shows; false for any
  // other.
  bool handle(const ui::UiCommand& command);
  // The guest's buttons outside the document: `extra` calls the finisher for the starter and
  // cheers for the helper, as the battle's square button does.
  void press(const input::InputState& input);

private:
  bool act(std::string_view command, const ui::UiValue& value);
  [[nodiscard]] bool mayThrow(const std::string& item) const;
  void pickTarget(const ui::UiValue& value);

  ui::Ui* ui_;
  FollowedBattle* followed_;
  GuestBattleHud hud_;
  PlaySession* play_ = nullptr;
  CoopBattleLabelOf labelOf_;
  bool documentShown_ = false;
};

} // namespace dwe::app
