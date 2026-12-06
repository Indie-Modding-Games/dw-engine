#include "file_dialog.hpp"

#include <SDL3/SDL.h>

#include <array>
#include <memory>
#include <mutex>
#include <utility>

#include "first_run_constants.hpp"

namespace dwe::app::first_run {

struct PickedFile {
  std::mutex mutex;
  std::optional<std::string> path;
  bool open = false;
};

namespace {

// The dialog reads the filters until it calls back, so they live in the request it hands back.
struct OpenRequest {
  std::shared_ptr<PickedFile> picked;
  std::string filterName;
  std::array<SDL_DialogFileFilter, 2> filters{
      SDL_DialogFileFilter{.name = "", .pattern = ImageFilterPattern},
      SDL_DialogFileFilter{.name = AnyFilePattern, .pattern = AnyFilePattern}};
};

void SDLCALL onFilePicked(void* userdata, const char* const* files, int /*filter*/) {
  const std::unique_ptr<OpenRequest> request{static_cast<OpenRequest*>(userdata)};
  PickedFile& picked = *request->picked;
  const std::scoped_lock lock{picked.mutex};
  picked.open = false;
  if (files != nullptr && files[0] != nullptr) {
    picked.path = files[0];
  }
}

bool markOpen(PickedFile& picked) {
  const std::scoped_lock lock{picked.mutex};
  if (picked.open) {
    return false;
  }
  picked.open = true;
  return true;
}

} // namespace

FileDialog::FileDialog() : picked_{std::make_shared<PickedFile>()} {}

void FileDialog::open(platform::Window& window, const std::string& imageFilter) {
  if (!markOpen(*picked_)) {
    return;
  }
  auto request = std::make_unique<OpenRequest>();
  request->picked = picked_;
  request->filterName = imageFilter;
  request->filters.front().name = request->filterName.c_str();
  const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
  OpenRequest& sent = *request.release();
  SDL_ShowOpenFileDialog(onFilePicked, &sent, window.sdlWindow(), sent.filters.data(),
                         static_cast<int>(sent.filters.size()), home, false);
}

std::optional<std::string> FileDialog::takePicked() {
  const std::scoped_lock lock{picked_->mutex};
  return std::exchange(picked_->path, std::nullopt);
}

} // namespace dwe::app::first_run
