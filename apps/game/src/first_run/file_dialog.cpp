#include "file_dialog.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <mutex>
#include <utility>

#include "first_run_constants.hpp"

namespace dwe::app::first_run {
namespace {

// The dialog may answer on another thread, and after the screen is gone, so what it picked lives
// as long as the program.
struct PickedFile {
  std::mutex mutex;
  std::optional<std::string> path;
  bool open = false;
};

PickedFile& pickedFile() {
  static PickedFile picked;
  return picked;
}

void SDLCALL onFilePicked(void* /*userdata*/, const char* const* files, int /*filter*/) {
  PickedFile& picked = pickedFile();
  const std::scoped_lock lock{picked.mutex};
  picked.open = false;
  if (files != nullptr && files[0] != nullptr) {
    picked.path = files[0];
  }
}

bool markOpen() {
  PickedFile& picked = pickedFile();
  const std::scoped_lock lock{picked.mutex};
  if (picked.open) {
    return false;
  }
  picked.open = true;
  return true;
}

} // namespace

void openFileDialog(platform::Window& window, const std::string& imageFilter) {
  // The dialog reads the filters until it calls back: they live as long as the program, and change
  // only while no dialog is open.
  static std::string filterName;
  static std::array<SDL_DialogFileFilter, 2> filters{
      SDL_DialogFileFilter{.name = "", .pattern = ImageFilterPattern},
      SDL_DialogFileFilter{.name = AnyFilePattern, .pattern = AnyFilePattern}};
  if (!markOpen()) {
    return;
  }
  filterName = imageFilter;
  filters.front().name = filterName.c_str();
  const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
  SDL_ShowOpenFileDialog(onFilePicked, nullptr, window.sdlWindow(), filters.data(),
                         static_cast<int>(filters.size()), home, false);
}

std::optional<std::string> takePickedFile() {
  PickedFile& picked = pickedFile();
  const std::scoped_lock lock{picked.mutex};
  return std::exchange(picked.path, std::nullopt);
}

} // namespace dwe::app::first_run
