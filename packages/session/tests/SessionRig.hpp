#pragma once

#include <GameSession.hpp>
#include <PartnerEvents.hpp>
#include <SaveFile.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ostream>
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

} // namespace dwe::session::testing::session_rig
