#pragma once

#include <dwe_ui_backend.h>

#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace dwe::ui {

// The contract's names and the keys of dwe_ui_backend.h both ways, from the generated table with
// its names (desktop): `player.chart.3.level` is the entry `player.chart.<n>.level` with index 3,
// and `bag.slot.2.count` the entry `bag.slot.<n>.<id>` with indices 2 and count's place in its id
// set. A backend reads the host's table, whose open id sets (species, interfaces) the host fills:
// the host's keys (interning) add an open set's id the first time a name uses it. An option is a
// setting its documents send back as a command, so both kinds find it.
class ContractKeys {
public:
  ContractKeys() = default;
  explicit ContractKeys(const dwe_ui_contract* contract);
  // The host's keys: a copy of the generated table whose open id sets they fill.
  [[nodiscard]] static ContractKeys interning(const dwe_ui_contract* generated);

  // The table to hand a backend: the generated one, or the host's copy.
  [[nodiscard]] const dwe_ui_contract* table() const { return contract_; }

  [[nodiscard]] std::optional<dwe_ui_key> key(std::uint8_t kind, std::string_view name) const;
  // The same, adding an open set's id the name brings (host keys only).
  [[nodiscard]] std::optional<dwe_ui_key> internedKey(std::uint8_t kind, std::string_view name);
  [[nodiscard]] std::string name(const dwe_ui_key& key) const;
  // The key every screen's entry of this name shares: the first screen's, the one key() gives.
  [[nodiscard]] dwe_ui_key shared(dwe_ui_key key) const;
  // A screen's index in the contract's screen list.
  [[nodiscard]] std::optional<std::uint32_t> screen(std::string_view name) const;
  [[nodiscard]] std::string_view screenName(std::uint32_t screen) const;

private:
  struct Pattern {
    std::vector<std::string_view> parts;
    // Per part: 0 a literal, -1 a <n>, else the id set's index + 1.
    std::vector<int> places;
    std::uint16_t entry;
  };
  // An entry, the first one with its name and kind, and its pattern when its placeholders have
  // keys.
  struct Entry {
    const dwe_ui_entry_desc* desc = nullptr;
    std::uint16_t first = 0;
    std::optional<Pattern> pattern;
  };
  // The ids of an id set by name, rebuilt when the set grew.
  struct SetIndex {
    std::uint32_t known = 0;
    std::unordered_map<std::string, std::uint16_t> ids;
  };
  // The host's copy of the table and the open sets' ids it adds.
  struct Owned {
    dwe_ui_contract table{};
    std::vector<dwe_ui_id_set> sets;
    std::vector<std::vector<const char*>> values;
    std::deque<std::string> texts;
  };

  void index(const dwe_ui_contract* contract);
  [[nodiscard]] std::optional<dwe_ui_key> find(std::uint8_t kind, std::string_view name,
                                               bool intern) const;
  [[nodiscard]] std::optional<dwe_ui_key> findOfKind(std::uint8_t kind, std::string_view name,
                                                     bool intern) const;
  [[nodiscard]] std::optional<std::uint16_t> idOf(std::size_t set, std::string_view id,
                                                  bool intern) const;

  const dwe_ui_contract* contract_ = nullptr;
  std::unique_ptr<Owned> owned_;
  std::unordered_map<std::string, std::uint16_t> plain_;
  std::map<std::uint8_t, std::vector<Pattern>> patterns_;
  std::unordered_map<std::uint16_t, Entry> entries_;
  mutable std::vector<SetIndex> setIndex_;
};

} // namespace dwe::ui
