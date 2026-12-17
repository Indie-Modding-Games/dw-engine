#pragma once

#include <CoreYaml.hpp>
#include <PartnerState.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace dwe::session {

// The YAML keys several sections and saves of the session share.
inline constexpr std::string_view BitsKey = "bits";
inline constexpr std::string_view ChancePercentKey = "chance_percent";
inline constexpr std::string_view ChoiceLockKey = "choice_lock_trigger";
inline constexpr std::string_view ChoicesKey = "choices";
inline constexpr std::string_view ChosenVariableKey = "chosen_variable";
inline constexpr std::string_view ConfirmKey = "confirm";
inline constexpr std::string_view ConfirmLineKey = "confirm_line";
inline constexpr std::string_view ConfirmSectionKey = "confirm_section";
inline constexpr std::string_view CountKey = "count";
inline constexpr std::string_view CursorKey = "cursor";
inline constexpr std::string_view DefenseKey = "defense";
inline constexpr std::string_view FailSoundKey = "fail_sound";
inline constexpr std::string_view FirstKey = "first";
inline constexpr std::string_view FirstTriggerKey = "first_trigger";
inline constexpr std::string_view HpKey = "hp";
inline constexpr std::string_view IdKey = "id";
inline constexpr std::string_view ItemKey = "item";
inline constexpr std::string_view MapKey = "map";
inline constexpr std::string_view MapsKey = "maps";
inline constexpr std::string_view MpKey = "mp";
inline constexpr std::string_view NoItemKey = "no_item";
inline constexpr std::string_view OffenseKey = "offense";
inline constexpr std::string_view OpenKey = "open";
inline constexpr std::string_view PartnerKey = "partner";
inline constexpr std::string_view PilesKey = "piles";
inline constexpr std::string_view PraiseKey = "praise";
inline constexpr std::string_view RefuseSoundKey = "refuse_sound";
inline constexpr std::string_view SectionKey = "section";
inline constexpr std::string_view SellPromptKey = "sell_prompt";
inline constexpr std::string_view SizeKey = "size";
inline constexpr std::string_view SlotKey = "slot";
inline constexpr std::string_view SoldOutKey = "sold_out";
inline constexpr std::string_view SoundKey = "sound";
inline constexpr std::string_view SpeciesKey = "species";
inline constexpr std::string_view SpeedKey = "speed";
inline constexpr std::string_view StallsKey = "stalls";
inline constexpr std::string_view ThanksKey = "thanks";
inline constexpr std::string_view TradeSoundKey = "trade_sound";
inline constexpr std::string_view VariableKey = "variable";
inline constexpr std::string_view XKey = "x";
inline constexpr std::string_view YKey = "y";
// The keys of the stats, in the order of game::partner::AllStats.
inline constexpr std::array<std::string_view, game::partner::StatCount> StatKeys{
    "hp", "mp", "offense", "defense", "speed", "brain"};
inline constexpr std::string_view NullText = "null";

inline constexpr std::int32_t ByteMost = 0xFF;
inline constexpr std::int32_t Percent = 100;
inline constexpr std::int32_t PercentScale = 100;
inline constexpr std::int64_t MinutesPerHour = 60;

// The music table and the fonts on the disc (sound.c: playMusic).
inline constexpr std::string_view MusicTableId = "data/music";
inline constexpr std::int64_t FirstFont = 1;
inline constexpr std::int64_t LastFont = 0x21;

inline core::YamlNode flagNode(bool value) {
  return core::YamlNode::scalar(value ? "true" : "false");
}

inline core::YamlNode integerNode(std::int64_t value) {
  return core::YamlNode::scalar(std::to_string(value));
}

} // namespace dwe::session
