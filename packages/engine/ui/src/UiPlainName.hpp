#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstddef>
#include <string>
#include <string_view>

namespace dwe::ui {

inline constexpr std::size_t MaxPlainNameLength = 64;

// An addon or skin id, a screen name: lowercase letters, digits and underscores, as the asset ids
// they become part of.
[[nodiscard]] bool isPlainName(std::string_view name);
// The text of node, failing reader with problem when it is not a plain name.
[[nodiscard]] std::string plainName(assets::YamlReader& reader, const core::YamlNode& node,
                                    std::string_view problem);

} // namespace dwe::ui
