#pragma once

#include <Ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

namespace dwe::app {

// The evolution notices (engine improvements after Horizon's evolution QoL, MIT): the prompt to
// hold cancel while an evolution can still be stopped (the hold_to_cancel_evolution option) and,
// once a game day, that the partner's life runs out soon (the evolution_timer_info option).
inline constexpr std::string_view EvolutionNoticeDocument = "evolution_notice";
// Whether the cancel prompt shows and how full its hold is (0 to 1).
inline constexpr std::string_view EvolutionNoticeCancelSetting = "evolution_notice.cancel";
inline constexpr std::string_view EvolutionNoticeFillSetting = "evolution_notice.fill";
// Whether the short-life warning shows.
inline constexpr std::string_view EvolutionNoticeLifeSetting = "evolution_notice.life";
// The stage of the new form once the evolution scene draws it (1 Fresh to 6 Mega), 0 otherwise.
inline constexpr std::string_view EvolutionNoticeStageSetting = "evolution_notice.stage";
// The option: a UI setting the partner page reads, true or false, on by default, kept in the user
// settings.
inline constexpr std::string_view EvolutionTimerInfoSetting = "evolution_timer_info";

// The hold that stops an evolution: each scene frame with cancel down fills it by one, each one
// without drains it by Drain, and Frames in a row (about two seconds of the scene) fill it. A press
// from before the prompt does not count: cancel must be seen up first.
class CancelHold {
public:
  static constexpr std::int32_t Frames = 40;
  static constexpr std::int32_t Drain = 2;

  // One scene frame; returns whether the hold is full.
  bool step(bool down);
  [[nodiscard]] float fill() const {
    return static_cast<float>(frames_) / static_cast<float>(Frames);
  }
  void reset() {
    frames_ = 0;
    released_ = false;
  }

private:
  std::int32_t frames_ = 0;
  bool released_ = false;
};

// The short-life warning: it starts at most once a game day, on the field, while the option is on
// and the life is short (screens::lifeIsShort), and stays for ShowSeconds.
class LifeWarning {
public:
  static constexpr double ShowSeconds = 4.0;

  // One frame: `day` names the game day, `field` whether the field is free to show it. Returns
  // whether the warning started this frame.
  bool update(bool enabled, bool shortLife, std::int64_t day, bool field, double seconds);
  [[nodiscard]] bool shown() const { return left_ > 0.0; }
  void reset();

private:
  std::optional<std::int64_t> warnedDay_;
  double left_ = 0.0;
};

// Keeps the notices' document shown for the whole game, empty while nothing shows, and publishes
// what it shows when that changes.
class EvolutionNotice {
public:
  explicit EvolutionNotice(ui::Ui& ui);
  ~EvolutionNotice();
  EvolutionNotice(const EvolutionNotice&) = delete;
  EvolutionNotice& operator=(const EvolutionNotice&) = delete;

  void update(std::optional<float> cancelFill, bool life, std::int32_t stage);

private:
  ui::Ui* ui_;
  bool cancel_ = false;
  float fill_ = 0.0F;
  bool life_ = false;
  std::int32_t stage_ = 0;
};

} // namespace dwe::app
