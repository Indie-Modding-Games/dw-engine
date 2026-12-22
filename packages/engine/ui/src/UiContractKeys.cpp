#include <CoreNumberText.hpp>
#include <UiContractKeys.hpp>

#include <format>
#include <ranges>
#include <span>

namespace dwe::ui {
namespace {

constexpr std::string_view Number = "<n>";
constexpr std::string_view Identifier = "<id>";
constexpr int NumberPlace = -1;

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

// The id set of each placeholder of an entry, from the table's entry_sets.
std::span<const std::uint8_t> setsOf(const dwe_ui_contract& contract, std::uint16_t entry) {
  const std::span rows{contract.entry_sets, contract.entry_sets == nullptr
                                                ? std::size_t{0}
                                                : std::size_t{contract.entry_sets_count}};
  const auto found = std::ranges::lower_bound(rows, entry, {}, &dwe_ui_entry_sets::entry);
  if (found == rows.end() || found->entry != entry) {
    return {};
  }
  return found->sets;
}

} // namespace

ContractKeys::ContractKeys(const dwe_ui_contract* contract) {
  index(contract);
}

ContractKeys ContractKeys::interning(const dwe_ui_contract* generated) {
  ContractKeys keys;
  if (generated == nullptr) {
    return keys;
  }
  auto owned = std::make_unique<Owned>();
  owned->table = *generated;
  const std::span sets{generated->id_sets, generated->id_sets == nullptr
                                               ? std::size_t{0}
                                               : std::size_t{generated->id_set_count}};
  owned->sets.assign(sets.begin(), sets.end());
  owned->values.resize(owned->sets.size());
  for (std::size_t at = 0; at < owned->sets.size(); ++at) {
    dwe_ui_id_set& set = owned->sets[at];
    if (set.values == nullptr) {
      owned->values[at].reserve(set.max);
      set.values = owned->values[at].data();
      set.count = 0;
    }
  }
  owned->table.id_sets = owned->sets.data();
  keys.owned_ = std::move(owned);
  keys.index(&keys.owned_->table);
  return keys;
}

void ContractKeys::index(const dwe_ui_contract* contract) {
  contract_ = contract;
  if (contract == nullptr) {
    return;
  }
  setIndex_.resize(contract->id_sets == nullptr ? 0 : contract->id_set_count);
  for (const dwe_ui_entry_desc& desc : std::span{contract->entries, contract->entry_count}) {
    const std::string_view name = desc.name;
    const auto first = plain_.emplace(plainKey(desc.kind, name), desc.entry).first;
    Entry& entry = entries_[desc.entry];
    entry = {.desc = &desc, .first = first->second, .pattern = std::nullopt};
    if (name.find('<') == std::string_view::npos) {
      continue;
    }
    Pattern pattern{.parts = partsOf(name), .places = {}, .entry = desc.entry};
    const std::span<const std::uint8_t> sets = setsOf(*contract, desc.entry);
    std::size_t placeholder = 0;
    bool keyed = true;
    for (const std::string_view part : pattern.parts) {
      const bool isId = part == Identifier;
      if (part != Number && !isId) {
        pattern.places.push_back(0);
        continue;
      }
      const int set = isId && placeholder < sets.size() ? sets[placeholder] : 0;
      keyed = keyed && (!isId || set > 0);
      pattern.places.push_back(isId ? set : NumberPlace);
      ++placeholder;
    }
    if (keyed) {
      entry.pattern = pattern;
      patterns_[desc.kind].push_back(std::move(pattern));
    }
  }
}

std::optional<std::uint16_t> ContractKeys::idOf(std::size_t set, std::string_view id,
                                                bool intern) const {
  if (set >= setIndex_.size()) {
    return std::nullopt;
  }
  const dwe_ui_id_set& ids = contract_->id_sets[set];
  SetIndex& known = setIndex_[set];
  for (; known.known < ids.count; ++known.known) {
    known.ids.emplace(ids.values[known.known], static_cast<std::uint16_t>(known.known));
  }
  if (const auto found = known.ids.find(std::string{id}); found != known.ids.end()) {
    return found->second;
  }
  if (!intern || owned_ == nullptr || owned_->values[set].capacity() == 0 ||
      owned_->values[set].size() >= owned_->sets[set].max) {
    return std::nullopt;
  }
  const std::string& text = owned_->texts.emplace_back(id);
  owned_->values[set].push_back(text.c_str());
  owned_->sets[set].count = static_cast<std::uint32_t>(owned_->values[set].size());
  known.ids.emplace(text, static_cast<std::uint16_t>(known.known));
  ++known.known;
  return static_cast<std::uint16_t>(known.known - 1);
}

std::optional<dwe_ui_key> ContractKeys::find(std::uint8_t kind, std::string_view name,
                                             bool intern) const {
  std::optional<dwe_ui_key> found = findOfKind(kind, name, intern);
  if (!found && (kind == DWE_UI_K_SETTING || kind == DWE_UI_K_COMMAND)) {
    found = findOfKind(DWE_UI_K_OPTION, name, intern);
  }
  return found;
}

std::optional<dwe_ui_key> ContractKeys::findOfKind(std::uint8_t kind, std::string_view name,
                                                   bool intern) const {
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
      const int place = pattern.places[at];
      if (place == 0) {
        matches = pattern.parts[at] == parts[at];
        continue;
      }
      const std::optional<std::uint16_t> index =
          place == NumberPlace ? core::wholeNumber<std::uint16_t>(parts[at])
                               : idOf(static_cast<std::size_t>(place - 1), parts[at], intern);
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

std::optional<dwe_ui_key> ContractKeys::key(std::uint8_t kind, std::string_view name) const {
  return find(kind, name, false);
}

std::optional<dwe_ui_key> ContractKeys::internedKey(std::uint8_t kind, std::string_view name) {
  return find(kind, name, true);
}

dwe_ui_key ContractKeys::shared(dwe_ui_key key) const {
  if (const auto found = entries_.find(key.entry); found != entries_.end()) {
    key.entry = found->second.first;
  }
  return key;
}

std::string ContractKeys::name(const dwe_ui_key& key) const {
  const auto found = entries_.find(key.entry);
  if (found == entries_.end()) {
    return {};
  }
  const std::optional<Pattern>& pattern = found->second.pattern;
  if (!pattern) {
    return std::string{found->second.desc->name};
  }
  std::string written;
  std::size_t used = 0;
  for (std::size_t at = 0; at < pattern->parts.size(); ++at) {
    if (at > 0) {
      written += '.';
    }
    const int place = pattern->places[at];
    if (place == 0 || used >= 3) {
      written += pattern->parts[at];
      continue;
    }
    const std::uint16_t index = key.index[used++];
    if (place == NumberPlace) {
      written += std::to_string(index);
      continue;
    }
    const dwe_ui_id_set& set = contract_->id_sets[place - 1];
    if (index >= set.count) {
      return {};
    }
    written += set.values[index];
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
