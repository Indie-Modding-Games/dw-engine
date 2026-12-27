#pragma once

#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <LoadReport.hpp>
#include <RaiseTable.hpp>

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::session {
class EvolutionAdapter;
class GameSession;
class WorldWeather;
} // namespace dwe::session

namespace dwe::app {

class FieldFeature;

// The species of the session's ruleset: its species table, its raise table with the stand-ins'
// rows, and the patches (the hidden content) the field draws a species with.
class RulesetSpecies {
public:
  RulesetSpecies(const assets::VirtualFileSystem& files, session::GameSession& session);

  // Nothing, with a warning, when the packs have no species table.
  [[nodiscard]] const assets::DigimonTable* table() const { return table_ ? &*table_ : nullptr; }
  [[nodiscard]] core::Result<assets::RaiseTable>
  raiseTable(const assets::VirtualFileSystem& files) const;
  // The field scale a species' patch gives it, read again from the ruleset each time.
  [[nodiscard]] float scale(std::string_view species) const;
  // The field asks the species for their radius, drawn form, clips, scale, map enemies (the
  // randomizer's, then the weather's) and sound box. Each map entered, the one shown now
  // included, notes in `report` its spawns whose species is not installed. The randomizer never
  // picks one of `notWild`.
  void attachTo(FieldFeature& scene, const session::EvolutionAdapter* evolution,
                const session::WorldWeather* weather, std::span<const std::string> notWild,
                modules::LoadReport& report) const;

private:
  void attachShapes(FieldFeature& scene) const;

  session::GameSession& session_;
  std::optional<assets::DigimonTable> table_;
};

} // namespace dwe::app
