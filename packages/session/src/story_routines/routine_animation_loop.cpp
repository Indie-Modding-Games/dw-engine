#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

namespace {

constexpr game::story::RoutineNumber AnimationLoopRoutineNumber = 55;

} // namespace

// Routine 55: the animation of the entity the operand names plays once more and stops, and the
// section waits a frame (script_interp.c:1865, overworld.c:1821 setLoopCountToOne). The entities
// are the field's: the app takes the request.
core::Result<void> registerAnimationLoopRoutine(StoryScenesContext& scenes) {
  return registerFrameRoutine(scenes, AnimationLoopRoutineNumber, StoryScreen::EndAnimationLoop,
                              [](const StoryScenesContext& context) {
                                return std::pair{context.operand(), std::int64_t{0}};
                              });
}

} // namespace dwe::session
