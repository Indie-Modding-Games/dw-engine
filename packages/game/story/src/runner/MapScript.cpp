#include "runner/MapScript.hpp"

#include <CoreLog.hpp>

#include <algorithm>

#include "messages.hpp"

namespace dwe::game::story::runner {

core::Result<void> MapScript::set(std::int64_t script, std::int64_t map) {
  if (!isSectionNumber(script)) {
    return core::fail(messages::formatMessage(messages::NoSuchScript, script));
  }
  script_ = static_cast<std::uint16_t>(script);
  scriptMap_ = static_cast<std::int32_t>(map);
  missingCells_.clear();
  core::logDebug("{}", messages::formatMessage(messages::PortSetScript, script, map));
  if (enteredMap_ != map) {
    // The original loads the map here (script_interp.c: scriptInstructionFBtoFF); the engine
    // entered it before the chain ran, and on the disc set_script always names that map.
    core::logError("{}",
                   messages::formatMessage(messages::MapNotEntered, map, enteredMap_.value_or(-1)));
  }
  return {};
}

bool MapScript::missing(SectionRef cell) const {
  return std::ranges::contains(missingCells_, cell);
}

void MapScript::noteMissing(SectionRef cell) {
  if (!missing(cell)) {
    missingCells_.push_back(cell);
  }
}

} // namespace dwe::game::story::runner
