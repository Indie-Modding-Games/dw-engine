#pragma once

#include <spawn.h>

namespace dwe::platform {

// posix_spawn's file actions, destroyed when they go; error() keeps the first call that failed.
class SpawnActions {
public:
  SpawnActions();
  SpawnActions(const SpawnActions&) = delete;
  SpawnActions& operator=(const SpawnActions&) = delete;
  SpawnActions(SpawnActions&&) = delete;
  SpawnActions& operator=(SpawnActions&&) = delete;
  ~SpawnActions();

  void openForReading(int target, const char* path);
  void duplicate(int source, int target);

  // 0 while every call succeeded, otherwise the errno value of the first that failed.
  [[nodiscard]] int error() const { return error_; }
  [[nodiscard]] const posix_spawn_file_actions_t* get() const { return &actions_; }

private:
  void record(int result);

  posix_spawn_file_actions_t actions_{};
  bool initialised_ = false;
  int error_ = 0;
};

} // namespace dwe::platform
