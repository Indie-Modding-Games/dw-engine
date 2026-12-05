#include "TuningEditBuffers.hpp"

#include <algorithm>
#include <cstddef>

namespace dwe::debug {

namespace {

constexpr std::string_view PathSeparator = "/";

} // namespace

TuningEditBuffers::Buffer& TuningEditBuffers::of(const TuningSection& section,
                                                 const TuningNode& node, std::uint64_t revision) {
  if (revision_ != revision) {
    buffers_.clear();
    revision_ = revision;
  }
  const std::string key = section.name + std::string{PathSeparator} + node.path;
  auto [found, added] = buffers_.try_emplace(key);
  if (added) {
    fill(found->second, node.text);
  }
  return found->second;
}

void TuningEditBuffers::fill(Buffer& buffer, std::string_view text) {
  std::ranges::fill(buffer, '\0');
  std::ranges::copy_n(text.begin(),
                      static_cast<std::ptrdiff_t>(std::min(text.size(), buffer.size() - 1)),
                      buffer.begin());
}

} // namespace dwe::debug
