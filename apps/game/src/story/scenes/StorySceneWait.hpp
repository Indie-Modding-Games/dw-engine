#pragma once

#include <StoryScenes.hpp>

#include <utility>

namespace dwe::app {

// A screen a story scene waits on closed: the scene goes on, once, and `waiting` is false again.
inline void releaseWaitingScene(bool& waiting, session::StoryScenes& scenes) {
  if (std::exchange(waiting, false)) {
    scenes.screenClosed();
  }
}

} // namespace dwe::app
