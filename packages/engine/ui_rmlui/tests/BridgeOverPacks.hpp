#pragma once

// A render bridge over a pack's files with no renderer behind it, for the image tests.

#include <UiHostServices.hpp>
#include <UiRendererGfx.hpp>
#include <VirtualFileSystem.hpp>

#include "rendering/RenderBridge.hpp"

namespace dwe::ui {

struct BridgeOverPacks {
  explicit BridgeOverPacks(const assets::VirtualFileSystem& packs) : files{packs, {}} {}

  PackFiles files;
  ProcessLog log;
  TextureSources sources{files};
  RendererGfx gfx{nullptr, {}};
  RenderBridge bridge{sources, gfx, log};
};

} // namespace dwe::ui
