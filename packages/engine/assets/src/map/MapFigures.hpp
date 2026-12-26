#pragma once

#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <string_view>
#include <vector>

namespace dwe::assets {

struct MapFigure;

// The figures of a map's data, and the whole ones a map patch puts after them.
inline constexpr std::string_view FiguresKey = "figures";
inline constexpr std::string_view FiguresAddKey = "figures_add";

// The figures under that key of a map's data, or none. Two with one id, or whose ids give one
// number (figureKeyOf), are an error.
[[nodiscard]] std::vector<MapFigure> readMapFigures(YamlReader& reader, const core::YamlNode& map);

} // namespace dwe::assets
