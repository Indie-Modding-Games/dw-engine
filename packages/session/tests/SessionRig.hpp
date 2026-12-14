#pragma once

#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <PartnerState.hpp>
#include <SaveFile.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "session_fixture.hpp"

// What the game session's tests share: playing, saving and the autosaves of a session.
namespace dwe::session::testing::session_rig {

inline constexpr double SecondsPerGameDay = 24.0;

// The save file of a session, written and read back as the disk would keep it.
inline game::save::SaveFile throughText(const game::save::SaveFile& file) {
  const auto text = game::save::writeSaveFile(file);
  REQUIRE_MESSAGE(text.has_value(), errorOf(text));
  auto parsed = game::save::parseSaveFile(*text);
  REQUIRE_MESSAGE(parsed.has_value(), errorOf(parsed));
  return *parsed;
}

// The save file with its field section moved to a place on the map.
inline game::save::SaveFile placedOn(const game::save::SaveFile& file, std::string_view map,
                                     std::string_view yaw = "0") {
  game::save::SaveFile placed = file;
  core::YamlNode field = core::YamlNode::mapping();
  field.set("map", core::YamlNode::scalar(std::string{map}));
  core::YamlNode position = core::YamlNode::sequence();
  for (const char* axis : {"1", "2", "3"}) {
    position.append(core::YamlNode::scalar(axis));
  }
  field.set("position", position);
  field.set("yaw", core::YamlNode::scalar(std::string{yaw}));
  placed.sections.at("field").state = field;
  return placed;
}

// Plays game time without tending the partner, and returns the autosaves written meanwhile.
inline std::vector<Autosave> play(GameSession& session, double realSeconds) {
  std::vector<Autosave> autosaves;
  const auto ticks = static_cast<std::int64_t>(realSeconds / Tick);
  for (std::int64_t step = 0; step < ticks; ++step) {
    session.tick(Tick);
    if (const std::optional<Autosave> autosave = session.autosave().takeAutosaved()) {
      autosaves.push_back(*autosave);
    }
  }
  return autosaves;
}

inline bool savedFor(const std::vector<Autosave>& autosaves, game::save::AutosaveReason reason) {
  return std::ranges::any_of(autosaves, [&](const Autosave& autosave) {
    return std::ranges::contains(autosave.reasons, reason);
  });
}

inline bool has(const std::vector<game::partner::PartnerEvent>& events,
                game::partner::EventKind kind) {
  return std::ranges::any_of(
      events, [&](const game::partner::PartnerEvent& event) { return event.kind == kind; });
}

// Leaves the partner almost no life left, starving and unrelieved, and runs the clock at sixty game
// hours a second, so that it dies soon.
inline void makePartnerDie(GameSession& session) {
  game::partner::PartnerState dying = session.partner().state();
  dying.life.remainingLifetime = 1;
  dying.hunger.foodLevel = 1'000'000;
  dying.toilet.poopLevel = 1'000'000;
  REQUIRE(session.partner().lineage().restore(dying).has_value());
  session.clock().setSpeed(SixtyGameHoursPerSecond);
}

// makePartnerDie, with the story playing the death and the rebirth.
inline void makePartnerDieInStory(GameSession& session) {
  session.care().setRebirthByStory(true);
  makePartnerDie(session);
}

// Lets the partner die with the story playing it, then the story's rebirth from `egg`.
inline void rebirthInStory(GameSession& session, std::size_t egg) {
  makePartnerDieInStory(session);
  for (std::int32_t step = 0; step < 120 && session.partner().alive(); ++step) {
    session.tick(Tick);
    (void)session.care().takePartnerEvents();
  }
  REQUIRE_FALSE(session.partner().alive());
  session.care().rebirthPartner(egg);
  REQUIRE(session.partner().alive());
}

} // namespace dwe::session::testing::session_rig
