#pragma once

#include <JsonSchema.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::core {

using TypeMask = std::uint8_t;
constexpr TypeMask ObjectType = 1U << 0U;
constexpr TypeMask ArrayType = 1U << 1U;
constexpr TypeMask StringType = 1U << 2U;
constexpr TypeMask IntegerType = 1U << 3U;
constexpr TypeMask NumberType = 1U << 4U;
constexpr TypeMask BooleanType = 1U << 5U;
constexpr TypeMask NullType = 1U << 6U;

constexpr std::array<std::pair<std::string_view, TypeMask>, 7> TypeNames = {{
    {"object", ObjectType},
    {"array", ArrayType},
    {"string", StringType},
    {"integer", IntegerType},
    {"number", NumberType},
    {"boolean", BooleanType},
    {"null", NullType},
}};

// The types a value has: an integer is a number too.
TypeMask typeOf(const YamlNode& node);

// The names of the types of a mask, joined with " or ".
std::string typeMaskText(TypeMask mask);

} // namespace dwe::core
