#include <BackgroundWatch.hpp>
#include <CoreLog.hpp>

#include <SDL3/SDL.h>

#include <utility>

namespace dwe::platform {

namespace {

// SDL never queues these two: only a watch hears them, while the system still waits for the app.
bool SDLCALL hear(void* handler, SDL_Event* event) {
  if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND || event->type == SDL_EVENT_TERMINATING) {
    (*static_cast<std::function<void()>*>(handler))();
  }
  return true;
}

} // namespace

BackgroundWatch::BackgroundWatch(std::function<void()> handler) : handler_{std::move(handler)} {
  if (!SDL_AddEventWatch(hear, &handler_)) {
    core::logWarning("nothing will be kept when the app goes to the background: {}",
                     SDL_GetError());
  }
}

BackgroundWatch::~BackgroundWatch() {
  SDL_RemoveEventWatch(hear, &handler_);
}

void BackgroundWatch::sendToBackground() {
  SDL_Event event{};
  event.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
  SDL_PushEvent(&event);
}

} // namespace dwe::platform
