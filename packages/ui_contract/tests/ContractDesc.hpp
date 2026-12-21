#pragma once

#include <ScriptEngineCode.hpp>
#include <UiDesc.hpp>
#include <VirtualFileSystem.hpp>

#include <dwe_ui_contract.h>

namespace dwe::contract {

// A UI over the files with the contract's table, for a test of any backend.
inline ui::UiDesc descOver(const assets::VirtualFileSystem& files) {
  return {.files = &files,
          .clock = {},
          .cursor = {},
          .engineCode = {.scripts = &script::checkEngineScript,
                         .documents = &script::checkEngineDocument},
          .contract = &dwe_ui_contract_table};
}

} // namespace dwe::contract
