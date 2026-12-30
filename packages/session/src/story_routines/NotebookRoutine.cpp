#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

core::Result<void> registerNotebookRoutine(StoryScenesContext& scenes) {
  return scenes.routines.registerRoutine(
      NotebookRoutine,
      [&scenes](game::story::RoutineNumber routine) -> core::Result<game::story::RoutineStart> {
        return scenes.requests.openScreen(
            {.screen = StoryScreen::Notebook, .routine = routine, .waits = true});
      });
}

} // namespace dwe::session
