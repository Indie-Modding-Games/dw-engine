#pragma once

#include <CoreError.hpp>
#include <SectionHost.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace dwe::game::story::runner {

// Whether `number` names a section or a script.
[[nodiscard]] constexpr bool isSectionNumber(std::int64_t number) {
  return number >= 0 && number <= std::numeric_limits<std::uint16_t>::max();
}

// The map's script set_script set up (ACTIVE_MAP_SCRIPT), the map entered last, and the cells'
// sections that script lacks.
class MapScript {
public:
  // set_script: the map's script is `script`, for `map`.
  core::Result<void> set(std::int64_t script, std::int64_t map);
  void entered(std::int32_t map) { enteredMap_ = map; }
  // Whether set_script set up `map`'s script: until then the map's cells and NPCs have no
  // sections to run.
  [[nodiscard]] bool scriptsMap(std::int32_t map) const {
    return script_.has_value() && scriptMap_ == map;
  }
  [[nodiscard]] std::optional<std::uint16_t> script() const { return script_; }
  // A step cell asks for its section every frame; after the first time a section the map's script
  // lacks ends at once without a word (until the script is set again).
  [[nodiscard]] bool missing(SectionRef cell) const;
  void noteMissing(SectionRef cell);

private:
  std::optional<std::uint16_t> script_;
  std::optional<std::int32_t> enteredMap_;
  // The map set_script named last.
  std::optional<std::int32_t> scriptMap_;
  std::vector<SectionRef> missingCells_;
};

} // namespace dwe::game::story::runner
