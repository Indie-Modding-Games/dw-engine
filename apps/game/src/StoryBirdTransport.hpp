#pragma once

#include <BirdTransportPort.hpp>
#include <FieldQueries.hpp>
#include <dwe/session/story_scenes.hpp>

namespace dwe::app {

// Opens the bird transport on the story's BirdTransport screen (call_routine 10), with the carrier
// the operand (variable 254) names on the map; false for any other screen.
bool openBirdTransport(features::bird_transport::BirdTransportPort& transport,
                       const session::StoryScreenRequest& request,
                       const features::field::FieldQueries& field);

} // namespace dwe::app
