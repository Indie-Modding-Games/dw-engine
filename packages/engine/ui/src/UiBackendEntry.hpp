#pragma once

#include <UiBackend.hpp>
#include <UiHost.hpp>
#include <UiHostTypes.hpp>

#include <functional>
#include <memory>
#include <optional>

namespace dwe::ui {

class Ui;
struct UiDesc;

// What a backend starts with: its host and the area it covers.
struct BackendDesc {
  const UiHost* host = nullptr;
  int width = 1280;
  int height = 720;
  // The player's UI scale option, 1 = the default size; see Ui::setScale.
  float scale = 1.0F;
  bool hotReload = false;
};

// Makes a backend over its host; fails when it cannot start.
using BackendCreate = std::function<Result<std::unique_ptr<Backend>>(const BackendDesc& desc)>;

// The Ui over the backend create makes, with the host built from desc.
Result<std::unique_ptr<Ui>> createUi(const UiDesc& desc, const BackendCreate& create);

} // namespace dwe::ui
