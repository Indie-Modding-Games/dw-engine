#include <UiContractStore.hpp>

#include <utility>

namespace dwe::ui {
namespace {

using ui_backend::keyBits;
using ui_backend::OwnedValue;

} // namespace

dwe_ui_value cValueOf(const UiValue& value) {
  if (const auto* flag = std::get_if<bool>(&value)) {
    return ui_backend::boolValue(*flag);
  }
  if (const auto* number = std::get_if<double>(&value)) {
    return ui_backend::numberValue(*number);
  }
  if (const auto* text = std::get_if<std::string>(&value)) {
    return ui_backend::textValue(*text);
  }
  return ui_backend::noValue();
}

UiValue uiValueOf(const dwe_ui_value& value) {
  switch (value.kind) {
  case DWE_UI_V_BOOL:
    return value.v.u != 0;
  case DWE_UI_V_INT:
    return static_cast<double>(value.v.i);
  case DWE_UI_V_FIXED:
    return static_cast<double>(value.v.i) / 65536.0;
  case DWE_UI_V_TEXTKEY:
  case DWE_UI_V_ENUM:
  case DWE_UI_V_ASSET:
    return static_cast<double>(value.v.u);
  case DWE_UI_V_F64:
    return value.v.d;
  case DWE_UI_V_STR:
    return std::string{ui_backend::textOf(value)};
  default:
    return std::monostate{};
  }
}

ContractStore::Named& ContractStore::named(std::string_view name) {
  if (const auto found = named_.find(name); found != named_.end()) {
    return found->second;
  }
  return named_.emplace(std::string{name}, Named{.key = keys_.internedKey(DWE_UI_K_SETTING, name)})
      .first->second;
}

SettingChange ContractStore::setSetting(std::string_view name, const UiValue& value) {
  Named& known = named(name);
  if (!known.key) {
    if (known.value == value) {
      return SettingChange::None;
    }
    known.value = value;
    return SettingChange::Named;
  }
  OwnedValue next{cValueOf(value)};
  auto [at, added] = settings_.try_emplace(keyBits(*known.key), next);
  if (!added && at->second == next) {
    return SettingChange::None;
  }
  at->second = std::move(next);
  changed_.push_back(*known.key);
  return SettingChange::Keyed;
}

UiValue ContractStore::setting(std::string_view name) const {
  const auto known = named_.find(name);
  if (known == named_.end()) {
    return {};
  }
  const std::optional<dwe_ui_key>& key = known->second.key;
  if (!key) {
    return known->second.value;
  }
  const auto found = settings_.find(keyBits(*key));
  return found == settings_.end() ? UiValue{} : uiValueOf(found->second.get());
}

std::vector<dwe_ui_key> ContractStore::takeChanged() {
  return std::exchange(changed_, {});
}

bool ContractStore::answer(const dwe_ui_key& key, dwe_ui_value& out) const {
  const auto found = settings_.find(keyBits(keys_.shared(key)));
  if (found == settings_.end()) {
    return false;
  }
  out = found->second.get();
  return true;
}

bool ContractStore::command(const dwe_ui_key& key, const dwe_ui_value& value, bool fromAddon) {
  std::string name = keys_.name(key);
  return !name.empty() && outbox_.command(std::move(name), uiValueOf(value), fromAddon);
}

bool ContractStore::report(const dwe_ui_key& key, const dwe_ui_value& value) {
  std::string name = keys_.name(key);
  return !name.empty() && outbox_.report(std::move(name), uiValueOf(value));
}

} // namespace dwe::ui
