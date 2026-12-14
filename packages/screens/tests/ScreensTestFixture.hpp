#pragma once

#include <DigimonTable.hpp>
#include <ItemTable.hpp>
#include <ScreenSettings.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace screens_test {

// The species of the battle fixture's fighters, at made-up indices.
inline dwe::assets::DigimonRow speciesRow(std::string id, std::int32_t index) {
  dwe::assets::DigimonRow row;
  row.id = std::move(id);
  row.index = index;
  return row;
}

inline dwe::assets::DigimonTable fixtureSpecies() {
  dwe::assets::DigimonTable table;
  table.digimon.push_back(speciesRow("hero", 3));
  table.digimon.push_back(speciesRow("foe", 12));
  return table;
}

inline dwe::assets::ItemTable fixtureItems() {
  dwe::assets::ItemEntry tonic;
  tonic.id = "tonic";
  tonic.index = 4;
  return dwe::assets::ItemTable{{tonic}};
}

inline const dwe::screens::ScreenSetting* settingNamed(const dwe::screens::ScreenSettings& settings,
                                                       std::string_view name) {
  const auto found = std::ranges::find(settings, name, &dwe::screens::ScreenSetting::name);
  return found == settings.end() ? nullptr : &*found;
}

// The value of the setting with this name, or null.
inline const dwe::ui::UiValue* valueNamed(const dwe::screens::ScreenSettings& settings,
                                          std::string_view name) {
  const dwe::screens::ScreenSetting* setting = settingNamed(settings, name);
  return setting == nullptr ? nullptr : &setting->value;
}

} // namespace screens_test
