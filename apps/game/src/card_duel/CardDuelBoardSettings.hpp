#pragma once

#include <ScreenSettings.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "CardDuelLook.hpp"
#include "CardDuelTable.hpp"

namespace dwe::app {

void addSetting(screens::ScreenSettings& out, std::string name, double value);
void addTextSetting(screens::ScreenSettings& out, std::string name, std::string_view value);

// The name the UI knows an enum's value by.
template <std::size_t Size, class Value>
std::string_view nameOf(const std::array<std::string_view, Size>& names, Value value) {
  return names.at(static_cast<std::size_t>(value));
}

// A card's face under `prefix`: its id (.card, -1 for none) and, for a card, .kind, .picture,
// .level, .specialty, .hp, .points, .cost, .attack.<k>, .cross and .effect.
void addCardSettings(screens::ScreenSettings& out, const std::string& prefix,
                     const game::card_duel::CardDuelData& data, const CardDuelLook& look,
                     std::int32_t id);

// The board seen from the player's side: card_duel.side.<0 the player|1 the computer>.*
void addBoardSettings(screens::ScreenSettings& out, const CardDuelTable& table,
                      const CardDuelLook& look);

} // namespace dwe::app
