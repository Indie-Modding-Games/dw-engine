#include "typed_path.hpp"

#include <SDL3/SDL.h>

#include <string>

#include "first_run_constants.hpp"

namespace dwe::app::first_run {
namespace {

std::filesystem::path pathOf(std::string_view text) {
  return std::filesystem::path{std::u8string{text.begin(), text.end()}};
}

std::string_view withoutNoise(std::string_view text) {
  const std::size_t first = text.find_first_not_of(LeadingPathNoise);
  if (first == std::string_view::npos) {
    return {};
  }
  text.remove_prefix(first);
  return text.substr(0, text.find_last_not_of(TrailingPathNoise) + 1);
}

} // namespace

std::filesystem::path typedPath(std::string_view text) {
  text = withoutNoise(text);
  if (text.starts_with(FileUrlScheme)) {
    text.remove_prefix(FileUrlScheme.size());
  }
  if (text.starts_with(HomePrefix)) {
    if (const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME); home != nullptr) {
      return pathOf(home) / pathOf(text.substr(HomePrefix.size()));
    }
  }
  return pathOf(text);
}

} // namespace dwe::app::first_run
