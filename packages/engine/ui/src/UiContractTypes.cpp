#include <DweUiBackend.hpp>
#include <UiContractTypes.hpp>
#include <UiContractValue.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <span>

namespace dwe::ui {
namespace {

// More than the packs' texts and images; past it a text crosses as itself.
constexpr std::size_t MostNames = 1U << 16U;
constexpr double FixedOne = 65536.0;

dwe_ui_value idValue(std::uint8_t kind, std::uint32_t id) {
  return {.kind = kind, .flags = 0, .aux = 0, .v = {.u = id}};
}

std::optional<std::int32_t> wholeOf(double number) {
  if (number < std::numeric_limits<std::int32_t>::min() ||
      number > std::numeric_limits<std::int32_t>::max() || std::trunc(number) != number) {
    return std::nullopt;
  }
  return static_cast<std::int32_t>(number);
}

dwe_ui_value typedNumber(std::uint8_t kind, const dwe_ui_value& value) {
  const bool fixed = kind == DWE_UI_V_FIXED;
  if (!fixed && kind != DWE_UI_V_INT) {
    return value;
  }
  const std::optional<std::int32_t> held =
      wholeOf(fixed ? std::nearbyint(value.v.d * FixedOne) : value.v.d);
  if (!held) {
    return value;
  }
  return {.kind = kind, .flags = 0, .aux = 0, .v = {.i = *held}};
}

std::optional<std::uint32_t> placeIn(const dwe_ui_id_set* set, std::string_view text) {
  if (set == nullptr) {
    return std::nullopt;
  }
  const std::span values{set->values, set->count};
  const auto found =
      std::ranges::find(values, text, [](const char* name) { return std::string_view{name}; });
  if (found == values.end()) {
    return std::nullopt;
  }
  return static_cast<std::uint32_t>(std::distance(values.begin(), found));
}

} // namespace

std::optional<std::uint32_t> ContractNames::id(std::string_view text) {
  if (text.empty()) {
    return 0;
  }
  if (const auto found = ids_.find(text); found != ids_.end()) {
    return found->second;
  }
  if (texts_.size() >= MostNames) {
    return std::nullopt;
  }
  const std::string& kept = texts_.emplace_back(text);
  const auto made = static_cast<std::uint32_t>(texts_.size());
  ids_.emplace(kept, made);
  return made;
}

std::optional<std::string_view> ContractNames::text(std::uint32_t id) const {
  if (id == 0) {
    return std::string_view{};
  }
  return id <= texts_.size() ? std::optional<std::string_view>{texts_[id - 1]} : std::nullopt;
}

dwe_ui_value ContractTypes::typed(const ContractKind& kind, const dwe_ui_value& value) {
  if (value.kind == DWE_UI_V_F64) {
    return typedNumber(kind.value, value);
  }
  if (value.kind != DWE_UI_V_STR) {
    return value;
  }
  const std::string_view text = ui_backend::textOf(value);
  std::optional<std::uint32_t> id;
  if (kind.value == DWE_UI_V_ENUM) {
    id = placeIn(kind.set, text);
  } else if (kind.value != DWE_UI_V_TEXTKEY || text.empty() ||
             (texts_ != nullptr && texts_->find(text).has_value())) {
    id = this->id(kind.value, text);
  }
  return id ? idValue(kind.value, *id) : value;
}

UiValue ContractTypes::plain(const ContractKind& kind, const dwe_ui_value& value) const {
  if (value.kind == DWE_UI_V_ENUM) {
    return kind.set != nullptr && value.v.u < kind.set->count
               ? UiValue{std::string{kind.set->values[value.v.u]}}
               : UiValue{};
  }
  if (value.kind == DWE_UI_V_TEXTKEY || value.kind == DWE_UI_V_ASSET) {
    const std::optional<std::string_view> named = text(value.kind, value.v.u);
    return named ? UiValue{std::string{*named}} : UiValue{};
  }
  return uiValueOf(value);
}

std::optional<std::uint32_t> ContractTypes::id(std::uint32_t kind, std::string_view text) {
  switch (kind) {
  case DWE_UI_V_TEXTKEY:
    return keys_.id(text);
  case DWE_UI_V_ASSET:
    return assets_.id(text);
  default:
    return std::nullopt;
  }
}

std::optional<std::string_view> ContractTypes::text(std::uint32_t kind, std::uint32_t id) const {
  switch (kind) {
  case DWE_UI_V_TEXTKEY:
    return keys_.text(id);
  case DWE_UI_V_ASSET:
    return assets_.text(id);
  default:
    return std::nullopt;
  }
}

} // namespace dwe::ui
