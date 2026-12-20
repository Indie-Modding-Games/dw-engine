#pragma once

#include <UiHostFiles.hpp>
#include <UiHostGfx.hpp>
#include <UiHostInput.hpp>
#include <UiHostLog.hpp>
#include <UiHostText.hpp>
#include <UiHostTime.hpp>

namespace dwe::ui {

// What the backend asks dwe for, each through its host interface
// (apps/docs/architecture/modules.md#backend-isolation). The host outlives the backend.
struct UiHost {
  const HostFiles& files;
  const HostLog& log;
  const HostTime& time;
  const HostText& text;
  const HostInput& input;
  HostGfx& gfx;
};

} // namespace dwe::ui
