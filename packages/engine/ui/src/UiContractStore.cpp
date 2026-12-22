#include <UiContractStore.hpp>

#include <utility>

namespace dwe::ui {
namespace {

using ui_backend::keyBits;
using ui_backend::OwnedValue;

// As many as the documents' own queues hold (ui_rmlui CommandQueue), so a backend behind the table
// keeps what it kept in front of it.
constexpr std::size_t MostCommands = 256;
constexpr std::size_t MostReportNames = 64;
constexpr std::size_t MostCues = 256;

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

std::vector<UiCommand> ContractStore::takeCommands() {
  return std::exchange(outbox_.commands, {});
}

UiValue ContractStore::reported(std::string_view name) const {
  const auto found = outbox_.reports.find(name);
  return found == outbox_.reports.end() ? UiValue{} : found->second;
}

std::vector<UiCue> ContractStore::takeCues() {
  return std::exchange(outbox_.cues, {});
}

void ContractStore::setAddonFilter(std::function<bool(std::string_view)> filter) {
  addonFilter_ = std::move(filter);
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
  if (name.empty() || outbox_.commands.size() >= MostCommands ||
      (fromAddon && !(addonFilter_ && addonFilter_(name)))) {
    return false;
  }
  outbox_.commands.push_back({.name = std::move(name), .value = uiValueOf(value)});
  return true;
}

bool ContractStore::report(const dwe_ui_key& key, const dwe_ui_value& value) {
  std::string name = keys_.name(key);
  if (name.empty() ||
      (!outbox_.reports.contains(name) && outbox_.reports.size() >= MostReportNames)) {
    return false;
  }
  outbox_.reports.insert_or_assign(std::move(name), uiValueOf(value));
  return true;
}

void ContractStore::cue(std::uint32_t cue) {
  if (cue <= DWE_UI_CUE_BOX_CLOSE && outbox_.cues.size() < MostCues) {
    outbox_.cues.push_back(static_cast<UiCue>(cue));
  }
}

} // namespace dwe::ui
