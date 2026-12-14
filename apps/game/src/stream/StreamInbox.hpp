#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "stream/StreamEffects.hpp"

namespace dwe::app::stream {

// The file the streamer's bot appends lines to (StreamEffects.hpp says the lines). The game reads
// only what was added after it opened it, so old lines never fire twice; a file that got shorter
// was emptied and is read again from its start.
class StreamInbox {
public:
  explicit StreamInbox(std::filesystem::path file);

  std::vector<StreamEvent> poll();

  [[nodiscard]] const std::filesystem::path& file() const { return file_; }

private:
  std::filesystem::path file_;
  std::uintmax_t read_ = 0;
  std::string partial_;
};

} // namespace dwe::app::stream
