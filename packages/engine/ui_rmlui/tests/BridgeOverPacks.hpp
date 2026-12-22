#pragma once

// A render bridge over a pack's files with no renderer behind it, for the image tests.

#include <UiHost.hpp>
#include <UiHostServices.hpp>
#include <VirtualFileSystem.hpp>

#include "rendering/RenderBridge.hpp"

namespace dwe::ui {

struct BridgeOverPacks {
  explicit BridgeOverPacks(const assets::VirtualFileSystem& packs)
      : state{.files = PackFiles{packs, {}},
              .time = AppClock{{}},
              .texts = nullptr,
              .input = InputFeed{nullptr},
              .gfx = RendererGfx{nullptr, {}},
              .contract = {.store = ContractStore{ContractKeys{}}}},
        tables{hostTables(state, nullptr)}, host{tables} {}

  HostState state;
  HostTables tables;
  UiHost host;
  TextureSources sources{host.files};
  RenderBridge bridge{sources, host.gfx, host.log};
};

} // namespace dwe::ui
