#pragma once

#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "coop/battles/FollowedBattle.hpp"

namespace dwe::app {

class PlaySession;

// The battle HUD (the battle document) a guest shows of the battle it follows, filled from the
// host's frames, with its bag of throws and the foes' HP bars. Its commands become the guest
// document's actions.
class GuestBattleHud {
public:
  // A guest document's command and value (GuestBattleDocument::act).
  using Act = std::function<bool(std::string_view, const ui::UiValue&)>;

  GuestBattleHud(ui::Ui& ui, FollowedBattle& followed) : ui_{&ui}, followed_{&followed} {}

  void bind(PlaySession* play, std::uint64_t tick) {
    play_ = play;
    tick_ = tick;
  }
  void publish();
  void step();
  void hide();
  // The battle commands while the HUD shows; false when it is hidden.
  bool handle(const ui::UiCommand& command, const Act& act);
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
  void throwFromBag(const ui::UiCommand& command, const Act& act);
  void openBag();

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
