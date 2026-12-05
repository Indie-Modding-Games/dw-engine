#pragma once

#include <SessionStoryProps.hpp>
#include <StoryScenes.hpp>

#include <vector>

#include "packages/session/src/story_scenes_context.hpp"

namespace dwe::session::testing {

// The prop requests the scenes hold, taken.
inline std::vector<StoryPropRequest> takeAll(StoryScenesContext& scenes) {
  std::vector<StoryPropRequest> taken(scenes.requests.propRequests.begin(),
                                      scenes.requests.propRequests.end());
  scenes.requests.propRequests.clear();
  return taken;
}

} // namespace dwe::session::testing
