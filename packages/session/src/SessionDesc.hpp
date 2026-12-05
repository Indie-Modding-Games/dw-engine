#pragma once

#include <GameMode.hpp>
#include <PartnerSpecies.hpp>
#include <Ruleset.hpp>
#include <RunSettings.hpp>
#include <SaveStorage.hpp>
#include <SessionSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dwe::audio {
class Audio;
}

namespace dwe::session {

// What a session is made from.
struct SessionDesc {
  // The mounted packs; they must outlive the session.
  const assets::VirtualFileSystem* files = nullptr;
  // The ruleset to load from the packs, unless `rules` gives one already loaded (dwe-sim, with its
  // --set values).
  std::string rulesetId{ruleset::OriginalRuleset};
  std::optional<ruleset::Ruleset> rules;
  // The game mode a new game plays (packages/game/modes); a loaded game plays its save's.
  std::string modeId{game::modes::DefaultMode};
  // The randomizer a new game plays with (apps/docs/modules/game/randomizer.md); a loaded game
  // plays its save's.
  game::randomizer::RunSettings randomizer{};
  // The battle system a new game plays (its mode's `battle`); a loaded game plays its save's.
  std::string battle{game::modes::DefaultBattle};
  // The partner species, when already read (dwe-sim shares one table between its runs, tests make
  // their own); otherwise read from the ruleset's digimon and raise tables.
  std::shared_ptr<const game::partner::SpeciesTable> species;
  // The seed of every random roll of the playthrough.
  std::uint64_t seed = 1;
  // Where the save slots are, or nullptr for a session that never saves (autosave requests are
  // dropped).
  game::save::SaveStorage* storage = nullptr;
  // The game version written in saves.
  std::string gameVersion;
  // The real date for the saves' created and updated times; the epoch when not given, so tests are
  // repeatable.
  std::function<std::chrono::sys_seconds()> wallClock;
  // Where the story's sounds and music play, or nullptr for a silent session (dwe-sim, tests); it
  // must outlive the session.
  audio::Audio* sound = nullptr;
  // The adapters of the systems besides the partner, in the order they tick.
  std::vector<std::unique_ptr<SessionSystem>> systems;
};

} // namespace dwe::session
