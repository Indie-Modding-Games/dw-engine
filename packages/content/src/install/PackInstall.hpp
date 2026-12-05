#pragma once

#include <CoreError.hpp>

#include <filesystem>

namespace dwe::content {

// Moves each pack of the partial folder into the content folder. It replaces the installed pack of
// the same name, which goes only once the new one is in place, and then the other form of it (the
// base folder of an older install, when base.pak comes): until then the game mounts the old one
// whole. Anything else in the content folder stays.
core::Result<void> installPacks(const std::filesystem::path& partial,
                                const std::filesystem::path& content);

} // namespace dwe::content
