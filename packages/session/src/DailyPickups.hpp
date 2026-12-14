#pragma once

#include <CoreError.hpp>
#include <MapDocument.hpp>
#include <Ruleset.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

// The ruleset section of the daily ground pickups (an engine improvement a ruleset turns on;
// apps/docs/modules/apps/game.md, «Daily ground pickups»).
inline constexpr std::string_view DailyPickupsSection = "daily_pickups";
// Its save section.
inline constexpr std::string_view DailyPickupsSave = "daily_pickups";

// A spot a pack adds: the item lies on the cell as the map loads.
struct DailySpot {
  assets::CollisionCell cell;
  std::string item;
};

struct DailyPickupRules {
  // The map scripts' ground items: a spot taken stays empty until the next in-game day.
  bool oncePerDay = false;
  std::map<std::string, std::vector<DailySpot>, std::less<>> maps;
};

// Reads the daily_pickups section; errors name the file and line.
core::Result<DailyPickupRules> readDailyPickupRules(const ruleset::Section& section);

// Each ground spot gives its item once per in-game day: a spot taken today stays empty until the
// day changes, saved in the `daily_pickups` section. Without the section nothing changes.
class DailyPickups final : public SessionSystem {
public:
  DailyPickups();
  ~DailyPickups() override;

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void afterLoad(GameSession& session) override;

  // The rules readRules read (tests set them); none: nothing changes.
  void setRules(std::optional<DailyPickupRules> rules) { rules_ = std::move(rules); }
  // The day the spots count in (tests; the session sets it from its clock).
  void setDay(std::int64_t day) { day_ = day; }
  // A new load of a map: the spots of the last one are forgotten; the pack's spots of this map.
  [[nodiscard]] std::span<const DailySpot> newLoad(std::string_view map);
  // Whether a spot of the map gives nothing today (taken already); `always`: a script's daily item,
  // counted without the section too.
  [[nodiscard]] bool takenToday(std::string_view map, assets::CollisionCell cell,
                                bool always = false) const;
  // A daily item lay on the cell this load: a script's (with oncePerDay) or a pack's; `always`, a
  // script's daily item (story.spawn_daily_item), counted with or without the section.
  void laid(assets::CollisionCell cell, bool scripted, bool always = false);
  // The player took the item on the cell: a daily spot stays empty for the rest of the day.
  void taken(std::string_view map, assets::CollisionCell cell);

private:
  class Serializer;

  std::optional<DailyPickupRules> rules_;
  // The spot ("map@column,row") and the day it was taken.
  std::map<std::string, std::int64_t, std::less<>> taken_;
  std::vector<assets::CollisionCell> cells_;
  std::int64_t day_ = 0;
  std::unique_ptr<Serializer> serializer_;
};

} // namespace dwe::session
