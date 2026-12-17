#include <SessionStoryProps.hpp>

#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

namespace {

constexpr game::story::RoutineNumber ScreenShakeRoutineNumber = 34;

} // namespace

// Routine 34: the screen shakes while the section goes on (script_interp.c:1814, map.c:5472
// createMeramonShake): Meramon's tremor in tunn08.
core::Result<void> registerScreenShakeRoutine(StoryScenesContext& scenes) {
  return scenes.routines.registerRoutine(
      ScreenShakeRoutineNumber,
      [&scenes](game::story::RoutineNumber /*routine*/) -> core::Result<game::story::RoutineStart> {
        scenes.requests.propRequests.emplace_back(ScreenShakeStarted{});
        return game::story::RoutineGoesOn{};
      });
}

} // namespace dwe::session
