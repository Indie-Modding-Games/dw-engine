#include <CoreNumberText.hpp>
#include <UiContractKeys.hpp>

#include <format>
#include <ranges>

namespace dwe::ui {
namespace {

constexpr std::string_view Number = "<n>";
constexpr std::string_view Identifier = "<id>";

std::string plainKey(std::uint8_t kind, std::string_view name) {
  return std::format("{}:{}", kind, name);
}

std::vector<std::string_view> partsOf(std::string_view name) {
  std::vector<std::string_view> parts;
  for (const auto part : std::views::split(name, '.')) {
    parts.emplace_back(part.begin(), part.end());
  }
  return parts;
}

} // namespace

ContractKeys::ContractKeys(const dwe_ui_contract* contract) : contract_{contract} {
  if (contract == nullptr) {
    return;
  }
  for (const dwe_ui_entry_desc& desc : std::span{contract->entries, contract->entry_count}) {
    entries_.emplace(desc.entry, &desc);
    const std::string_view name = desc.name;
    if (name.find('<') == std::string_view::npos) {
      plain_.emplace(plainKey(desc.kind, name), desc.entry);
    } else if (name.find(Identifier) == std::string_view::npos) {
      patterns_[desc.kind].push_back({.parts = partsOf(name), .entry = desc.entry});
    }
  }
}

std::optional<dwe_ui_key> ContractKeys::key(std::uint8_t kind, std::string_view name) const {
  if (const auto found = plain_.find(plainKey(kind, name)); found != plain_.end()) {
    return dwe_ui_key{.entry = found->second, .index = {0, 0, 0}};
  }
  const auto patterns = patterns_.find(kind);
  if (patterns == patterns_.end()) {
    return std::nullopt;
  }
  const std::vector<std::string_view> parts = partsOf(name);
  for (const Pattern& pattern : patterns->second) {
    if (pattern.parts.size() != parts.size()) {
      continue;
    }
    dwe_ui_key made{.entry = pattern.entry, .index = {0, 0, 0}};
    std::size_t used = 0;
    bool matches = true;
    for (std::size_t at = 0; at < parts.size() && matches; ++at) {
      if (pattern.parts[at] != Number) {
        matches = pattern.parts[at] == parts[at];
        continue;
      }
      const std::optional<std::uint16_t> index = core::wholeNumber<std::uint16_t>(parts[at]);
      matches = index.has_value() && used < 3;
      if (matches) {
        made.index[used++] = *index;
      }
    }
    if (matches) {
      return made;
    }
  }
  return std::nullopt;
}

std::string ContractKeys::name(const dwe_ui_key& key) const {
  const auto found = entries_.find(key.entry);
  if (found == entries_.end()) {
    return {};
  }
  std::string written;
  std::size_t used = 0;
  for (const std::string_view part : partsOf(found->second->name)) {
    if (!written.empty()) {
      written += '.';
    }
    if (part == Number && used < 3) {
      written += std::to_string(key.index[used++]);
    } else {
      written += part;
    }
  }
  return written;
}

std::optional<std::uint32_t> ContractKeys::screen(std::string_view name) const {
  if (contract_ == nullptr) {
    return std::nullopt;
  }
  for (std::uint32_t at = 0; at < contract_->screen_count; ++at) {
    if (name == contract_->screens[at]) {
      return at;
    }
  }
  return std::nullopt;
}

std::string_view ContractKeys::screenName(std::uint32_t screen) const {
  return contract_ != nullptr && screen < contract_->screen_count ? contract_->screens[screen]
                                                                  : std::string_view{};
}

} // namespace dwe::ui
