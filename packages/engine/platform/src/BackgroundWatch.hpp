#pragma once

#include <functional>

namespace dwe::platform {

// While it lives, runs its handler when the system sends the app to the background or ends it, as
// Android does: at once, inside Platform::pollEvents, because no frame may come after it.
class BackgroundWatch {
public:
  explicit BackgroundWatch(std::function<void()> handler);
  BackgroundWatch(const BackgroundWatch&) = delete;
  BackgroundWatch& operator=(const BackgroundWatch&) = delete;
  BackgroundWatch(BackgroundWatch&&) = delete;
  BackgroundWatch& operator=(BackgroundWatch&&) = delete;
  ~BackgroundWatch();

  // Tells the program it goes to the background, for tests: a desktop never says it.
  static void sendToBackground();

private:
  // SDL keeps its address.
  std::function<void()> handler_;
};

} // namespace dwe::platform
