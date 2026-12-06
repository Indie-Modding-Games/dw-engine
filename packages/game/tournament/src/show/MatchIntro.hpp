#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "show/IntroCaption.hpp"
#include "show/IntroCast.hpp"
#include "show/IntroChase.hpp"
#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// STD_runIntro: first the partner, then the rival. Each waits in its stance while its name comes
// in (a letter every 4 frames) and the camera looks at it from its side; then it runs in (its run
// clip's root motion) while the camera chases it, swinging round to its front, its stats bars
// count up, and it strikes its first technique's pose where it stops. The confirm button cuts a
// fighter's turn short and puts it where its run ends.
class MatchIntro {
public:
  using Figure = IntroFigure;

  MatchIntro(IntroFighter partner, IntroFighter rival);

  // One frame; `confirm` was pressed on it; `bones` of the partner and the rival, when known.
  void tick(bool confirm, const std::array<std::optional<ShowBones>, 2>& bones);
  [[nodiscard]] bool done() const { return turn_ >= IntroCast::Count; }

  // The fighter whose turn it is (0 the partner, 1 the rival).
  [[nodiscard]] std::size_t turn() const { return turn_; }
  [[nodiscard]] const Figure& figure(std::size_t fighter) const { return cast_.figure(fighter); }
  [[nodiscard]] ShowView view() const { return chase_.view(); }
  // The name of the fighter whose turn it is: how many letters show and the row's y (it slides up
  // once whole). The US version draws no letters (STD_renderIntroNameChar adds no primitive).
  [[nodiscard]] std::int32_t nameShown() const { return caption_.nameShown(); }
  [[nodiscard]] std::int32_t nameY() const { return caption_.nameY(); }
  // The stats box (STD_addIntroStats): the values as they count up, nothing before it opens.
  [[nodiscard]] const std::optional<IntroCaption::Stats>& stats() const { return caption_.stats(); }
  // Whether the counted values are all in (then the numbers show, STD_renderIntroStats).
  [[nodiscard]] bool statsCounted() const {
    return caption_.counted(cast_.fighter(std::min<std::size_t>(turn_, 1)).stats);
  }
  // The music track the arena plays from this frame on (STD_MUSIC 0 for the partner, 1 for the
  // rival), once, and whether the stats ticked this frame (playSound(0, 0x16)).
  [[nodiscard]] std::optional<std::int32_t> takeMusic() { return std::exchange(music_, {}); }
  [[nodiscard]] bool counting() const { return caption_.counting(); }

private:
  void startTurn();
  void endTurn();

  IntroCast cast_;
  IntroChase chase_;
  IntroCaption caption_;
  std::size_t turn_ = 0;
  std::optional<std::int32_t> music_;
};

} // namespace dwe::game::tournament
