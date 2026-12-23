#pragma once

#include <chrono>
#include <future>
#include <optional>
#include <utility>

namespace dwe::app {

// Something made on a thread of its own, so no frame waits for it. Destroying it waits for the
// thread: what `make` uses must outlive it.
template <typename Made>
class WorldMapErrand {
public:
  template <typename Make>
  void start(Make make) {
    coming_ = std::async(std::launch::async, std::move(make));
  }
  [[nodiscard]] bool started() const { return coming_.valid(); }

  // What it made, once; nothing until it is ready.
  std::optional<Made> poll() {
    using namespace std::chrono_literals;
    if (!started() || coming_.wait_for(0s) != std::future_status::ready) {
      return std::nullopt;
    }
    return coming_.get();
  }
  // The same, waiting for it.
  Made wait() { return coming_.get(); }

private:
  std::future<Made> coming_;
};

} // namespace dwe::app
