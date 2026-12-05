#pragma once

#include <CoreYaml.hpp>
#include <GymRules.hpp>
#include <YamlReader.hpp>

#include <cstdint>
#include <string_view>
#include <vector>

// The gym section's YAML readers that the rules' parts share.
namespace dwe::game::gym::yaml {

using assets::YamlReader;
using core::YamlNode;

Point readPoint(YamlReader& reader, const YamlNode& node);
ObjectMove readMove(YamlReader& reader, const YamlNode& node);
std::int32_t readPositive(YamlReader& reader, const YamlNode& node);
CloudLine readCloud(YamlReader& reader, const YamlNode& node);
ObjectGroup readGroup(YamlReader& reader, const YamlNode& node);
Point3 readPoint3(YamlReader& reader, const YamlNode& node);
bool readOptionalFlag(YamlReader& reader, const YamlNode& node, std::string_view key,
                      bool otherwise);
std::vector<Point3> readPoints3(YamlReader& reader, const YamlNode& node);
std::int32_t integerOf(YamlReader& reader, const YamlNode& node, std::string_view key);
ObjectGroup readOptionalGroup(YamlReader& reader, const YamlNode& node, std::string_view key);
std::vector<std::int32_t> readIntegers(YamlReader& reader, const YamlNode& node,
                                       std::string_view what);
SpeciesAnimation readSpeciesAnimation(YamlReader& reader, const YamlNode& node);
BrainLearning readLearning(YamlReader& reader, const YamlNode& node);
CourseDetail readDetail(YamlReader& reader, const YamlNode& node, std::string_view kind,
                        const BrainLearning& learning);

} // namespace dwe::game::gym::yaml
