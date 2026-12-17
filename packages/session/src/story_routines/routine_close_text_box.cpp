#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

namespace {

constexpr game::story::RoutineNumber CloseTextBoxRoutineNumber = 16;

} // namespace

// Routine 16: the second text box closes and the section waits a frame (script_interp.c:1748,
// script_textbox.c:589 triggerBoxCloseFlag(2)). The text boxes are the dialogue's: the app takes
// the request.
core::Result<void> registerCloseTextBoxRoutine(StoryScenesContext& scenes) {
  return registerFrameRoutine(scenes, CloseTextBoxRoutineNumber, StoryScreen::CloseTextBox,
                              [](const StoryScenesContext& /*context*/) {
                                return std::pair<std::int64_t, std::int64_t>{0, 0};
                              });
}

} // namespace dwe::session
