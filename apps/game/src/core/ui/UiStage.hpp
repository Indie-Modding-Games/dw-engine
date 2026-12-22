#pragma once

#include <PlatformWindow.hpp>

#include <span>

#include "platform/DisplayState.hpp"

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::content {
struct LeftOutUiAddonArchive;
} // namespace dwe::content

namespace dwe::localization {
class Catalog;
} // namespace dwe::localization

namespace dwe::modules {
class LoadReport;
} // namespace dwe::modules

namespace dwe::ui {
class UiRenderer;
} // namespace dwe::ui

namespace dwe::app {

// What the UI runs over: the window's size, what draws it (nothing without a window) and the
// content it shows.
struct UiStage {
  platform::PixelSize size;
  ui::UiRenderer* renderer = nullptr;
  const assets::VirtualFileSystem& files;
  localization::Catalog& texts;
  DisplayState& display;
  std::span<const content::LeftOutUiAddonArchive> leftOutUiAddons;
  modules::LoadReport& loadReport;
};

} // namespace dwe::app
