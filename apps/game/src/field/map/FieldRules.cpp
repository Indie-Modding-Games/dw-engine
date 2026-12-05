#include "field/map/FieldRules.hpp"

#include <CoreLog.hpp>
#include <FieldCollisionFixes.hpp>
#include <FieldExtraToilets.hpp>

#include <utility>

namespace dwe::app {

render::TimeOfDaySchedule scheduleOf(const game::field::TimeOfDayRules& rules) {
  return {.dayStart = rules.dayStart,
          .duskStart = rules.duskStart,
          .nightStart = rules.nightStart,
          .duskLight = rules.duskLight,
          .nightLight = rules.nightLight};
}

void loadFieldExtrasInto(game::field::Field& field, const assets::VirtualFileSystem& files) {
  auto fixes = game::field::loadCollisionFixes(files);
  if (!fixes) {
    core::logWarning("field: no collision fixes: {}", fixes.error().message);
    fixes.emplace();
  }
  field.terrain().setCollisionFixes(std::move(*fixes));
  auto toilets = game::field::loadExtraToilets(files);
  if (!toilets) {
    core::logWarning("field: no extra toilets: {}", toilets.error().message);
    toilets.emplace();
  }
  field.terrain().toilets().set(std::move(*toilets));
}

} // namespace dwe::app
