#pragma once

#include <AssetId.hpp>
#include <VirtualFileSystem.hpp>

#include <string>

#include "validation/AssetReference.hpp"
#include "validation/ValidationLog.hpp"

namespace dwe::dwx::validation {

// The references to assets a pack makes: they must name assets of the stack.
class ReferenceChecker {
public:
  ReferenceChecker(const assets::VirtualFileSystem& stack, ValidationLog& log)
      : stack_(&stack), log_(&log) {}

  // Follows a reference; returns what is wrong with it, or nothing.
  std::string follow(const AssetReference& reference);

  // The files a glTF model reads besides its own: images and buffers next to it.
  void checkModelFiles(const assets::AssetId& id, const assets::AssetSource& source);

  // <name>_meta describes <name>, which must be there too.
  void checkMetadata(const assets::AssetId& id, const assets::AssetSource& source);

private:
  const assets::VirtualFileSystem* stack_;
  ValidationLog* log_;
};

} // namespace dwe::dwx::validation
