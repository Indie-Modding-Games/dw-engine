#include "spawn_actions.hpp"

#include <fcntl.h>

namespace dwe::platform {

SpawnActions::SpawnActions() {
  const int result = posix_spawn_file_actions_init(&actions_);
  initialised_ = result == 0;
  record(result);
}

SpawnActions::~SpawnActions() {
  if (initialised_) {
    posix_spawn_file_actions_destroy(&actions_);
  }
}

void SpawnActions::openForReading(int target, const char* path) {
  if (error_ == 0) {
    record(posix_spawn_file_actions_addopen(&actions_, target, path, O_RDONLY, 0));
  }
}

void SpawnActions::duplicate(int source, int target) {
  if (error_ == 0) {
    record(posix_spawn_file_actions_adddup2(&actions_, source, target));
  }
}

void SpawnActions::record(int result) {
  if (error_ == 0) {
    error_ = result;
  }
}

} // namespace dwe::platform
