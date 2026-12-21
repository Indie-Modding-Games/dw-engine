#pragma once

#include <DweUiBackend.hpp>
#include <UiCommand.hpp>
#include <UiContractKeys.hpp>
#include <UiValue.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// What a backend sent the host since the facets last took it.
struct ContractOutbox {
  std::vector<UiCommand> commands;
  std::map<std::string, UiValue, std::less<>> reports;
  std::vector<UiCue> cues;
};

// The game's side of the contract a backend reaches through dwe_ui_host::game
// (apps/docs/architecture/modules.md#c-header): dwe keeps the settings' values, the keys that
// changed since the backend last heard, and the commands, reports and cues the backend sent, by
// their contract names for the Ui's facets.
class ContractStore {
public:
  explicit ContractStore(ContractKeys keys) : keys_{std::move(keys)} {}

  [[nodiscard]] const ContractKeys& keys() const { return keys_; }

  // Records a setting's value; a changed one waits in takeChanged for the backend. False for a
  // name the contract lacks.
  bool setSetting(std::string_view name, const UiValue& value);
  [[nodiscard]] UiValue setting(std::string_view name) const;
  [[nodiscard]] std::vector<dwe_ui_key> takeChanged();

  [[nodiscard]] std::vector<UiCommand> takeCommands();
  [[nodiscard]] UiValue reported(std::string_view name) const;
  [[nodiscard]] std::vector<UiCue> takeCues();
  // Which commands a community document may send; all when unset.
  void setAddonFilter(std::function<bool(std::string_view)> filter);

  // The calls of the host's contract table.
  [[nodiscard]] bool answer(const dwe_ui_key& key, dwe_ui_value& out) const;
  bool command(const dwe_ui_key& key, const dwe_ui_value& value, bool fromAddon);
  bool report(const dwe_ui_key& key, const dwe_ui_value& value);
  void cue(std::uint32_t cue);

private:
  ContractKeys keys_;
  std::map<std::uint64_t, ui_backend::OwnedValue> settings_;
  std::vector<dwe_ui_key> changed_;
  ContractOutbox outbox_;
  std::function<bool(std::string_view)> addonFilter_;
};

// A UiValue as a C value that borrows its text, and back.
[[nodiscard]] dwe_ui_value cValueOf(const UiValue& value);
[[nodiscard]] UiValue uiValueOf(const dwe_ui_value& value);

} // namespace dwe::ui
