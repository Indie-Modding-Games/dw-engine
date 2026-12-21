#pragma once

#include <DweUiBackend.hpp>
#include <UiCommand.hpp>
#include <UiContractKeys.hpp>
#include <UiContractValue.hpp>
#include <UiValue.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dwe::ui {

// What a backend sent the host since the facets last took it.
struct ContractOutbox {
  std::vector<UiCommand> commands;
  std::map<std::string, UiValue, std::less<>> reports;
  std::vector<UiCue> cues;
};

// How a setting's change reaches a backend: by its key, or by its name when the contract lacks it.
enum class SettingChange : std::uint8_t { None, Keyed, Named };

// The game's side of the contract a backend reaches through dwe_ui_host::game
// (apps/docs/architecture/modules.md#c-header): dwe keeps the settings' values, the keys that
// changed since the backend last heard, and the commands, reports and cues the backend sent, by
// their contract names for the Ui's facets.
class ContractStore {
public:
  explicit ContractStore(ContractKeys keys) : keys_{std::move(keys)} {}

  [[nodiscard]] const ContractKeys& keys() const { return keys_; }

  // Records a setting's value. A changed one with a key waits in takeChanged for the backend.
  SettingChange setSetting(std::string_view name, const UiValue& value);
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
  struct NameHash {
    using is_transparent = void;
    std::size_t operator()(std::string_view name) const noexcept {
      return std::hash<std::string_view>{}(name);
    }
  };

  // A setting's key, or its value when the contract does not name it.
  struct Named {
    std::optional<dwe_ui_key> key;
    UiValue value{};
  };

  // A setting by its name, remembered: the game sets the same names every frame.
  [[nodiscard]] Named& named(std::string_view name);

  ContractKeys keys_;
  std::unordered_map<std::string, Named, NameHash, std::equal_to<>> named_;
  std::map<std::uint64_t, ui_backend::OwnedValue> settings_;
  std::vector<dwe_ui_key> changed_;
  ContractOutbox outbox_;
  std::function<bool(std::string_view)> addonFilter_;
};

} // namespace dwe::ui
