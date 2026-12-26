// An engine addition: the original has no online play (docs/architecture/multiplayer.md, §6
// decision 3).
#include "coop/battles/CoopBattlesGateway.hpp"

#include "coop/battles/CoopBattleEvents.hpp"
#include "coop/hud/CoopHud.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

void CoopBattlesGateway::enter(PlaySession& play) {
  if (play_ != &play) {
    reset();
    play_ = &play;
  }
  ++ticks_;
}

void CoopBattlesGateway::serve(PlaySession& play, std::span<const CoopBattlePeer> peers,
                               std::span<const game::coop::PlayerId> here) {
  enter(play);
  runHere(play, peers, here, true);
}

void CoopBattlesGateway::playAlone(PlaySession& play, std::span<const game::coop::PlayerId> here) {
  enter(play);
  runHere(play, {}, here, false);
}

void CoopBattlesGateway::follow(PlaySession& play, std::span<const CoopBattlePeer> peers,
                                game::coop::PlayerId self,
                                std::span<const game::coop::PlayerId> here,
                                const CoopBattleLabelOf& labelOf) {
  enter(play);
  if (peers.empty() || peers.front().bridge == nullptr) {
    runHere(play, {}, here, false);
    return;
  }
  guest_.tick({.play = play, .peers = peers, .here = here, .tick = ticks_}, peers.front(), self,
              labelOf);
}

// This game runs its battles: none goes to another game, and what it still followed of one goes.
void CoopBattlesGateway::runHere(PlaySession& play, std::span<const CoopBattlePeer> peers,
                                 std::span<const game::coop::PlayerId> here, bool holds) {
  play.handBattlesToHost(false);
  play.holdCoopBattles(holds && host_.partnersDying(play, here));
  if (play.takeHeldCoopBattle()) {
    events_->publish(CoopBattleNoticed{.text = CoopBattleWaitsRebirthText});
  }
  guest_.dropWhenAlone(play);
  host_.tick({.play = play, .peers = peers, .here = here, .tick = ticks_});
  play.leaveFightersBe(host_.enemiesApart(play.scene().field().terrain().mapId()));
}

void CoopBattlesGateway::reset() {
  host_.reset();
  guest_.reset();
  play_ = nullptr;
}

} // namespace dwe::app
