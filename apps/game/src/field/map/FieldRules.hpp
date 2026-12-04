#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/game/field/rules.hpp>
#include <dwe/render/map_scene.hpp>

namespace dwe::app {

// The field rules' times of day as the renderer's schedule.
[[nodiscard]] render::TimeOfDaySchedule scheduleOf(const game::field::TimeOfDayRules& rules);
// The packs' collision fixes and extra toilets (an improvement the option turns on) put in the
// field; a pack without a list has none, said once in the log.
void loadFieldExtrasInto(game::field::Field& field, const assets::VirtualFileSystem& files);

} // namespace dwe::app
