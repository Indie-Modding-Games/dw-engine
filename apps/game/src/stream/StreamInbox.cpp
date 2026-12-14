#include "stream/StreamInbox.hpp"

#include <algorithm>
#include <fstream>
#include <string_view>
#include <system_error>
#include <utility>

namespace dwe::app::stream {
namespace {

constexpr std::uintmax_t MaxReadPerPoll = 64 * 1024;
constexpr std::size_t MaxLine = 512;

std::uintmax_t sizeOf(const std::filesystem::path& file) {
  std::error_code error;
  const std::uintmax_t size = std::filesystem::file_size(file, error);
  return error ? 0 : size;
}

} // namespace

StreamInbox::StreamInbox(std::filesystem::path file)
    : file_{std::move(file)}, read_{sizeOf(file_)} {}

std::vector<StreamEvent> StreamInbox::poll() {
  std::vector<StreamEvent> events;
  const std::uintmax_t size = sizeOf(file_);
  if (size < read_) {
    read_ = 0;
    partial_.clear();
  }
  if (size == read_) {
    return events;
  }
  std::ifstream in{file_, std::ios::binary};
  if (!in) {
    return events;
  }
  const std::uintmax_t count = std::min(size - read_, MaxReadPerPoll);
  std::string chunk(static_cast<std::size_t>(count), '\0');
  in.seekg(static_cast<std::streamoff>(read_));
  in.read(chunk.data(), static_cast<std::streamsize>(count));
  read_ += static_cast<std::uintmax_t>(in.gcount());
  chunk.resize(static_cast<std::size_t>(in.gcount()));
  partial_ += chunk;
  std::size_t start = 0;
  for (std::size_t end = partial_.find('\n'); end != std::string::npos;
       end = partial_.find('\n', start)) {
    if (end - start <= MaxLine) {
      if (auto event = parseStreamLine(std::string_view{partial_}.substr(start, end - start))) {
        events.push_back(std::move(*event));
      }
    }
    start = end + 1;
  }
  partial_.erase(0, start);
  if (partial_.size() > MaxLine) {
    partial_.clear();
  }
  return events;
}

} // namespace dwe::app::stream
