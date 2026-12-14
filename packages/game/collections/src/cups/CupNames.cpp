#include <CollectionsCup.hpp>

#include <algorithm>
#include <array>

namespace dwe::game::collections {

namespace {

struct NamedNumber {
  std::string_view name;
  std::int32_t number = 0;
};

constexpr std::array<NamedNumber, 5> Stages{{
    {.name = "in_training", .number = 2},
    {.name = "rookie", .number = 3},
    {.name = "champion", .number = 4},
    {.name = "ultimate", .number = 5},
    {.name = "mega", .number = 6},
}};

constexpr std::array<NamedNumber, 4> Attributes{{
    {.name = "free", .number = 0},
    {.name = "data", .number = 1},
    {.name = "vaccine", .number = 2},
    {.name = "virus", .number = 3},
}};

constexpr std::array<NamedNumber, 7> Specialties{{
    {.name = "fire", .number = 0},
    {.name = "battle", .number = 1},
    {.name = "air", .number = 2},
    {.name = "earth", .number = 3},
    {.name = "ice", .number = 4},
    {.name = "mech", .number = 5},
    {.name = "filth", .number = 6},
}};

std::optional<std::int32_t> numberOf(std::span<const NamedNumber> names, std::string_view name) {
  const auto found = std::ranges::find(names, name, &NamedNumber::name);
  return found == names.end() ? std::nullopt : std::optional{found->number};
}

std::string_view nameOf(std::span<const NamedNumber> names, std::int32_t number) {
  const auto found = std::ranges::find(names, number, &NamedNumber::number);
  return found == names.end() ? std::string_view{} : found->name;
}

} // namespace

std::optional<std::int32_t> stageNumber(std::string_view name) {
  return numberOf(Stages, name);
}

std::optional<std::int32_t> attributeNumber(std::string_view name) {
  return numberOf(Attributes, name);
}

std::optional<std::int32_t> specialtyNumber(std::string_view name) {
  return numberOf(Specialties, name);
}

std::string_view stageName(std::int32_t stage) {
  return nameOf(Stages, stage);
}

std::string_view attributeName(std::int32_t attribute) {
  return nameOf(Attributes, attribute);
}

std::string_view specialtyName(std::int32_t specialty) {
  return nameOf(Specialties, specialty);
}

} // namespace dwe::game::collections
