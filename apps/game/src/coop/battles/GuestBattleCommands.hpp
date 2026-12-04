#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

#include "coop/battles/FollowedBattle.hpp"
#include "coop/battles/GuestBattleActions.hpp"
#include "coop/battles/GuestBattleDocument.hpp"

namespace dwe::app {

class PlaySession;

// The commands of the battle a guest follows: the coop_battle document's, and the battle HUD's
// while it shows (the battle document's commands then belong to the followed battle, not to the
// play's own: BattleFightCommands). The HUD's order and finisher become the guest's actions, its
// bag throws the item; its end box and its counts are the host's, so they do nothing here.
class GuestBattleCommands {
public:
  static constexpr std::string_view Name = "coop_guest_battle";

  GuestBattleCommands(GuestBattleDocument& document, FollowedBattle& followed)
      : document_{&document}, actions_{followed} {}

  static constexpr auto routes() {
    using contract::CommandId;
    using Kind = game::coop::BattleActionKind;
    using routing::hold;
    using routing::on;
    using Self = GuestBattleCommands;
    constexpr auto HudShown = routing::when<&Self::hudShown>;
    return routing::commands(
        on<CommandId::CoopBattleOrder>(&Self::act<Kind::Command>),
        on<CommandId::CoopBattleCheer>(&Self::act<Kind::Cheer>),
        on<CommandId::CoopBattleItem>(&Self::act<Kind::ThrowItem>),
        on<CommandId::CoopBattleClose>(&Self::act<Kind::CloseEnd>),
        on<CommandId::CoopBattleTarget>(&Self::pickTarget),
        on<CommandId::BattleCommand>(&Self::act<Kind::Command>, HudShown),
        on<CommandId::BattleCharge>(&Self::cheer, HudShown),
        on<CommandId::BattleBagOpen>(&Self::openBag, HudShown),
        on<CommandId::BattleBagClose>(&Self::closeBag, HudShown),
        // The bag is closed by the time its Use comes: here the Use throws, never feeds.
        on<CommandId::BattleThrow>(&Self::throwFromBag, HudShown),
        on<CommandId::BagUse>(&Self::throwFromBag, HudShown),
        hold<CommandId::BattleClose>(HudShown), hold<CommandId::BattleEndCount>(HudShown),
        hold<CommandId::BattleEndCounted>(HudShown));
  }

  // This tick's game, whose bag pays for the throws.
  void bind(PlaySession* play) { actions_.bind(play); }

  template <game::coop::BattleActionKind Kind>
  void act(const ui::UiValue& value) {
    actions_.act(Kind, value);
  }
  void cheer() { actions_.act(game::coop::BattleActionKind::Cheer, {}); }
  void pickTarget(const ui::UiValue& value) { document_->pickTarget(value); }
  void openBag() { document_->hud().openBag(); }
  void closeBag() { document_->hud().hideBag(); }
  void throwFromBag(const ui::UiValue& value) { document_->hud().throwFromBag(value, actions_); }
  [[nodiscard]] bool hudShown() const { return document_->hudShown(); }

private:
  GuestBattleDocument* document_;
  GuestBattleActions actions_;
};

} // namespace dwe::app
