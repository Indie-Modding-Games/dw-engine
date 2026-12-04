#pragma once

#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "coop/battles/FollowedBattle.hpp"
#include "coop/battles/GuestBattleActions.hpp"

namespace dwe::app {

class PlaySession;

// The battle HUD (the battle document) a guest shows of the battle it follows, filled from the
// host's frames, with its bag of throws and the foes' HP bars. Its commands become the guest's
// actions (GuestBattleCommands).
class GuestBattleHud {
public:
  GuestBattleHud(ui::Ui& ui, FollowedBattle& followed) : ui_{&ui}, followed_{&followed} {}

  void bind(PlaySession* play, std::uint64_t tick) {
    play_ = play;
    tick_ = tick;
  }
  void publish();
  void step();
  void hide();
  // The bag of throws over the HUD, when the frame lets this player throw.
  void openBag();
  void hideBag();
  // The bag's Use or throw (the slot is the command's number): its item is thrown through
  // `actions`, and the bag closes.
  void throwFromBag(const ui::UiValue& value, GuestBattleActions& actions);
  [[nodiscard]] bool bagOpen() const { return showing_.bag; }
  [[nodiscard]] bool shown() const { return showing_.hud; }

private:
  struct Showing {
    bool hud = false;
    bool bag = false;
  };
  struct FoeHp {
    std::int32_t hp = 0;
    std::optional<std::uint64_t> hitAt;
  };

  [[nodiscard]] screens::BattleView viewOf() const;
  void publishBars();

  ui::Ui* ui_;
  FollowedBattle* followed_;
  PlaySession* play_ = nullptr;
  std::uint64_t tick_ = 0;
  Showing showing_;
  screens::CommandMenuMotion menu_;
  screens::PartnerBarsMotion bars_;
  std::vector<FoeHp> foes_;
};

} // namespace dwe::app
