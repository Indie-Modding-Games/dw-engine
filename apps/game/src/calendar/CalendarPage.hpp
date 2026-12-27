#pragma once

#include <TournamentRegistration.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
class TournamentAdapter;
struct OutlookCup;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

inline constexpr std::string_view CalendarDocument = "calendar";

struct CalendarPageDesc {
  session::GameSession* session = nullptr;
  ui::Ui* ui = nullptr;
  // May be null: the page then has its days and no cups.
  session::TournamentAdapter* tournament = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The calendar's screen (ui/calendar): the cups of each day of the year with what the player
// knows of them, published as it opens and again when the day, the entry or the partner changes.
class CalendarPage {
public:
  explicit CalendarPage(CalendarPageDesc desc) : desc_(desc) {}

  // Once per frame.
  void update();

private:
  struct Moment {
    std::int32_t year = 0;
    std::int32_t day = 0;
    std::string species;
    std::optional<session::CupEntry> entry;

    friend bool operator==(const Moment&, const Moment&) = default;
  };

  [[nodiscard]] Moment moment() const;
  void publish(const Moment& now);
  void publishDays(const std::vector<session::OutlookCup>& cups) const;
  void publishEntry(const std::vector<session::OutlookCup>& cups, const Moment& now) const;

  CalendarPageDesc desc_;
  std::optional<Moment> shown_;
  std::int32_t revision_ = 0;
};

} // namespace dwe::app
