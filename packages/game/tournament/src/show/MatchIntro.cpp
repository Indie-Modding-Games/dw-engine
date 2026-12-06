#include "show/MatchIntro.hpp"

namespace dwe::game::tournament {

MatchIntro::MatchIntro(IntroFighter partner, IntroFighter rival)
    : cast_(std::move(partner), std::move(rival)) {
  startTurn();
}

void MatchIntro::startTurn() {
  chase_.start(cast_, turn_);
  // STD_addIntroText: the name from 4 frames on, its row at y 68.
  caption_.start();
  music_ = static_cast<std::int32_t>(turn_);
}

void MatchIntro::endTurn() {
  caption_.close();
  ++turn_;
  if (turn_ < IntroCast::Count) {
    startTurn();
  }
}

void MatchIntro::tick(bool confirm, const std::array<std::optional<ShowBones>, 2>& bones) {
  if (done()) {
    return;
  }
  const std::size_t f = turn_;
  // STD_runIntro loops while the fighter's clip plays (animFlag bit 0): its pose is over.
  if (chase_.over() && (cast_.clipEnded(f) || !cast_.fighter(f).poseClip)) {
    endTurn();
    return;
  }
  chase_.tick(cast_, f, bones.at(f));
  const IntroCaption::Name name = caption_.tickName(cast_.fighter(f).nameLength);
  if (name != IntroCaption::Name::Coming) {
    chase_.startRun(cast_, f);
  }
  if (name == IntroCaption::Name::Up) {
    caption_.openStats();
  }
  caption_.tickStats(cast_.fighter(f).stats);
  cast_.stepClip(0);
  cast_.stepClip(1);
  chase_.lookAtFeet(cast_, f, bones.at(f));
  if (confirm) {
    chase_.cut(cast_, f);
    endTurn();
  }
}

} // namespace dwe::game::tournament
