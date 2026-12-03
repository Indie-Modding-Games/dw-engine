#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <doctest/doctest.h>

#include <memory>
#include <span>
#include <string>
#include <utility>

namespace dwe::test_support {

// The error of a result, or nothing: doctest -s prints the messages of passing assertions too.
template <typename T>
std::string errorMessage(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

// The packs mounted as one file system; the running case fails when they do not mount.
inline std::unique_ptr<assets::VirtualFileSystem>
mountTestPacks(std::span<const assets::PackLocation> packs) {
  auto vfs = assets::VirtualFileSystem::mount(packs);
  REQUIRE_MESSAGE(vfs.has_value(), errorMessage(vfs));
  return std::make_unique<assets::VirtualFileSystem>(std::move(*vfs));
}

} // namespace dwe::test_support
