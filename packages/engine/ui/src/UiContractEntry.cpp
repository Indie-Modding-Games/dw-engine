#include <UiContractEntry.hpp>

#include <algorithm>
#include <format>
#include <ranges>

namespace dwe::ui {
std::string uiApiVersionText(UiApiVersion version) {
  return std::format("{}.{}.{}", version.major, version.minor, version.patch);
}

namespace {

constexpr std::string_view NumberPlaceholder = "<n>";
constexpr std::string_view IdentifierPlaceholder = "<id>";

bool isNumber(std::string_view part) {
  return !part.empty() && std::ranges::all_of(part, [](char c) { return c >= '0' && c <= '9'; });
}

bool isIdentifier(std::string_view part) {
  return !part.empty() && std::ranges::all_of(part, [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
}

bool matchesPart(std::string_view pattern, std::string_view part) {
  if (pattern == NumberPlaceholder) {
    return isNumber(part);
  }
  if (pattern == IdentifierPlaceholder) {
    return isIdentifier(part);
  }
  return pattern == part;
}

} // namespace

bool matchesContractName(std::string_view pattern, std::string_view name) {
  auto patternParts = std::views::split(pattern, '.');
  auto nameParts = std::views::split(name, '.');
  auto patternPart = patternParts.begin();
  auto namePart = nameParts.begin();
  for (; patternPart != patternParts.end() && namePart != nameParts.end();
       ++patternPart, ++namePart) {
    if (!matchesPart(std::string_view{*patternPart}, std::string_view{*namePart})) {
      return false;
    }
  }
  return patternPart == patternParts.end() && namePart == nameParts.end();
}

const UiContractEntry* findContractEntry(std::span<const UiContractEntry> contract,
                                         std::string_view screen, UiContractKind kind,
                                         std::string_view name) {
  const auto found = std::ranges::find_if(contract, [&](const UiContractEntry& entry) {
    return entry.screen == screen && entry.kind == kind && matchesContractName(entry.name, name);
  });
  return found == contract.end() ? nullptr : &*found;
}

} // namespace dwe::ui
