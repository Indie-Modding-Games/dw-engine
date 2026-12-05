#pragma once

#include <AssetId.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <span>

#include "validate.hpp"
#include "validation/ContractChecker.hpp"
#include "validation/DocumentChecker.hpp"
#include "validation/LuaChecker.hpp"
#include "validation/ReferenceChecker.hpp"
#include "validation/SchemaCatalog.hpp"
#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// Checks a mounted stack of packs with every check of dwx validate (validatePacks).
class Validator {
public:
  Validator(const assets::FileSystem& fileSystem, const assets::VirtualFileSystem& stack,
            std::filesystem::path schemaFolder)
      : stack_(&stack), schemas_(fileSystem, std::move(schemaFolder), log_),
        references_(stack, log_), contracts_(stack, log_), lua_(stack, log_) {}

  ValidationReport run();

private:
  // The packs read from disk and their assets; the species pack is made from them.
  void countInventory(std::span<const assets::AssetId> ids);
  void checkAsset(DocumentChecker& documents, const assets::AssetId& id);
  // What the engine's own readers refuse.
  void checkLoading();
  void checkReach();

  const assets::VirtualFileSystem* stack_;
  ValidationLog log_;
  SchemaCatalog schemas_;
  ReferenceChecker references_;
  ContractChecker contracts_;
  LuaChecker lua_;
};

} // namespace dwe::dwx::validation
