#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace dwe::game::tournament {

// The intro's text over the fighter whose turn it is (STD_addIntroText, STD_tickIntroName,
// STD_addIntroStats, STD_tickIntroStats): its name a letter every 4 frames, each growing in over 3,
// the row sliding up once whole; then the stats box counting up to the fighter's values.
class IntroCaption {
public:
  using Stats = std::array<std::int32_t, 6>;
  // Where the name is on a frame: still coming in, whole and sliding up, or up.
  enum class Name : std::uint8_t { Coming, Rising, Up };

  // A fighter's turn starts: its name from 4 frames on, its row at y 68, no stats box.
  void start();
  // STD_removeIntroText, STD_removeIntroStats.
  void close();
  [[nodiscard]] Name tickName(std::int32_t length);
  // STD_addIntroStats: HP and MP from -100, the others from -10.
  void openStats();
  void tickStats(const Stats& real);
  [[nodiscard]] bool counted(const Stats& real) const { return stats_ && *stats_ == real; }

  // How many letters show, the last one's step of its grow-in (0 to 3; STD_INTRO_NAME_CHAR_SIZES
  // and _OFFSETS) and the row's y.
  [[nodiscard]] std::int32_t nameShown() const { return shown_; }
  [[nodiscard]] std::int32_t nameStep() const { return step_; }
  [[nodiscard]] std::int32_t nameY() const { return y_; }
  [[nodiscard]] const std::optional<Stats>& stats() const { return stats_; }
  // The stats ticked this frame (playSound(0, 0x16)).
  [[nodiscard]] bool counting() const { return counting_; }

private:
  std::int32_t frames_ = 0;
  std::int32_t shown_ = 0;
  std::int32_t step_ = 3;
  std::int32_t y_ = 0;
  std::optional<Stats> stats_;
  bool counting_ = false;
};

} // namespace dwe::game::tournament
