#pragma once

#include <UiBackend.hpp>
#include <UiHostTables.hpp>
#include <UiHostTypes.hpp>

#include <functional>
#include <memory>

namespace dwe::ui {

// What a backend starts with: the host's tables and the area it covers.
struct BackendDesc {
  const HostTables* host = nullptr;
  int width = 1280;
  int height = 720;
  // The player's UI scale option, 1 = the default size; see Ui::setScale.
  float scale = 1.0F;
  bool hotReload = false;
};

// Makes a backend over its host; fails when it cannot start.
using BackendCreate = std::function<Result<std::unique_ptr<Backend>>(const BackendDesc& desc)>;

} // namespace dwe::ui
