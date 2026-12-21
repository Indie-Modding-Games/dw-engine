#pragma once

#include <UiHostFiles.hpp>
#include <UiHostGfx.hpp>
#include <UiHostInput.hpp>
#include <UiHostLog.hpp>
#include <UiHostTables.hpp>
#include <UiHostText.hpp>
#include <UiHostTime.hpp>

namespace dwe::ui {

// What the backend asks dwe for: one C++ view per host table
// (apps/docs/architecture/modules.md#host-tables), all over the same HostTables, which outlive the
// backend.
struct UiHost {
  explicit UiHost(const HostTables& tables)
      : files{tables}, log{tables}, time{tables}, text{tables}, input{tables}, gfx{tables} {}

  HostFiles files;
  HostLog log;
  HostTime time;
  HostText text;
  HostInput input;
  HostGfx gfx;
};

} // namespace dwe::ui
