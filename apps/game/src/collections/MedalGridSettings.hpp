#pragma once

#include <string>
#include <string_view>

namespace dwe::app::collection_settings {

inline constexpr std::string_view MedalCount = "collections.medals.count";
inline constexpr std::string_view MedalsHeld = "collections.medals.held";
inline constexpr std::string_view CupCount = "collections.cups.count";
inline constexpr std::string_view CupFilter = "collections.cups.filter";
inline constexpr std::string_view CupFilterReport = "collections.cup_filter";
inline constexpr std::string_view Notice = "collections.notice";
inline constexpr std::string_view NoticeCount = "collections.notice_count";
// The picture of a base medal: the medals page's ribbon (texture/etcdat/sboy).
inline constexpr std::string_view BaseMedalPicture = "/texture/etcdat/sboy?palette=15";

[[nodiscard]] inline std::string medalKey(std::size_t at, std::string_view field) {
  return std::string{"collections.medal."} + std::to_string(at) + "." + std::string{field};
}

[[nodiscard]] inline std::string cupKey(std::size_t at, std::string_view field) {
  return std::string{"collections.cup."} + std::to_string(at) + "." + std::string{field};
}

} // namespace dwe::app::collection_settings
