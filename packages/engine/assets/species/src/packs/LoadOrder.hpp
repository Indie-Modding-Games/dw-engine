#pragma once

#include <dwe/core/error.hpp>

#include <filesystem>
#include <string>
#include <vector>

namespace dwe::species {

// The species folders to load, in order: the `enabled` list of load_order.yaml, or every folder
// whose name has a '.' (author.name), by name, when the file is not there.
core::Result<std::vector<std::string>> readLoadOrder(const std::filesystem::path& folder);

} // namespace dwe::species
