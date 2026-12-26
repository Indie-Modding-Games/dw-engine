#pragma once

#include <CoopProtocol.hpp>

#include <vector>

namespace dwe::session {
class StoryGameOrders;
} // namespace dwe::session

namespace dwe::app {

class FieldFeature;

// Applies to the map the scene shows the edits the story's orders made this tick
// (session/story_map_edits.hpp) and the push of a figure the player asked for. Returns them as
// co-op shares them with the other players on the map (#357). A co-op guest's figures wait for the
// host's word (`asks`): its own are only returned.
std::vector<game::coop::WorldEdit> applyStoryMapEdits(FieldFeature& scene,
                                                      session::StoryGameOrders* orders, bool asks);

} // namespace dwe::app
