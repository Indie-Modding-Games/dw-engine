#pragma once

#include <FieldHudView.hpp>
#include <ScreenSettings.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The settings of the battle's floating numbers on the battle document (ui/battle/document), which
// redraws them on DamageRevisionSetting. DamageNumbersSetting packs the numbers drawn on the last
// battle frame, seven values each: the anchor's x and y in percent of the window, the offset of the
// first digit's top-left corner from it in the original's pixels (x, y), the value, the colour
// (NumberColour) and the icon (NumberIcon).
inline constexpr std::string_view DamageRevisionSetting = "battle.damage.revision";
inline constexpr std::string_view DamageNumbersSetting = "battle.damage.numbers";
// One value per number of DamageNumbersSetting, in its order: how its hit's specialty fared against
// the defender's (the damage arrows, an engine addition; game::battle::advantageOf, 0 for none).
inline constexpr std::string_view DamageAdvantagesSetting = "battle.damage.advantages";
// The same for the numbers over the partner on the field (ui/field_numbers/document).
inline constexpr std::string_view FieldNumbersRevisionSetting = "field.numbers.revision";
inline constexpr std::string_view FieldNumbersSetting = "field.numbers";

// The tints a battle's numbers take (utils.c: TEXT_COLORS): 0, the digits as they are, for the
// damage of a hit or a block (battle_main.c: BTL_tickAttackHits), and 0xc, red and blue only, for
// the poison's (BTL_tickStatusEffects), and 0xb, green only, for what an item heals (item.c:
// handleHPHealingItem and the others) and a support move raises (battle_main.c: BTL_buffStats).
enum class NumberColour : std::uint8_t { Plain = 0, Gain = 0xb, Poison = 0xc };

// The icon drawn 8 pixels left of a number (entity_text.c: renderEntityText, ENTITY_TEXT_ICON_U;
// utils2.c: drawEntityTextIcon), by the original's index: none for damage, then HP, MP, offense,
// defense and speed.
enum class NumberIcon : std::uint8_t {
  None = 0,
  Hp = 1,
  Mp = 2,
  Offense = 3,
  Defense = 4,
  Speed = 5
};

// A number as one battle frame draws it: where its fighter's feet show, the first digit's top-left
// corner from there in the original's pixels, the value, its tint, its icon and whose it is.
struct ShownNumber {
  WindowFraction anchor;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t value = 0;
  NumberColour colour = NumberColour::Plain;
  NumberIcon icon = NumberIcon::None;
  std::int32_t advantage = 0;
  std::size_t fighter = 0;

  friend bool operator==(const ShownNumber&, const ShownNumber&) = default;
};

// The numbers that pop out of the fighters in battle (entity_text.c: addEntityText,
// setCombatTextPosition, renderEntityText, removeEntityText). Each fighter has its own queue of up
// to 8: a number shows at its fighter's feet, 8 pixels up, and goes with them (`follow`; the
// original does so only in its versus mode), and each one added while the queue is busy sits 4
// pixels further right and down. A number bounces up 20 pixels
// and back over 11 frames, then up 10 and down to 4 over its start, stays until its 31st frame and
// goes; the next one waits until the one before has shown 11 frames. Frame by frame at the battle's
// rate.
class DamageNumbers {
public:
  static constexpr std::size_t Fighters = 4;
  static constexpr std::size_t PerFighter = 8;

  // Queues `value` over `fighter` (0 the partner, then the enemies), anchored at its feet as the
  // screen shows them now. A fighter with 8 numbers still to go takes no more until one goes (the
  // original waits for all 8 to go, which loses hits in a long exchange).
  void add(std::size_t fighter, std::int32_t value, NumberColour colour,
           std::optional<WindowFraction> feet, NumberIcon icon = NumberIcon::None,
           std::int32_t advantage = 0);
  // Where `fighter`'s feet show now: its numbers, shown or waiting, go there. Off the camera
  // (nothing) they stay where they last were.
  void follow(std::size_t fighter, std::optional<WindowFraction> feet);
  // One battle frame: each queue moves and draws its numbers (renderEntityText).
  void step();
  // Takes every number away (removeEntityText for each fighter); a new DamageNumbers starts with
  // every queue empty (entity_text.c: initializeEntityText).
  void clear();

  [[nodiscard]] bool empty() const;
  // The numbers the last step drew, the partner's first.
  [[nodiscard]] const std::vector<ShownNumber>& shown() const { return shown_; }
  // How far down each of them moved on the last step (0 for one it drew first).
  [[nodiscard]] const std::vector<std::int32_t>& moved() const { return moved_; }
  [[nodiscard]] bool moving() const;

private:
  struct Entry {
    std::optional<WindowFraction> anchor;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t value = 0;
    NumberColour colour = NumberColour::Plain;
    NumberIcon icon = NumberIcon::None;
    std::int32_t advantage = 0;
    std::int32_t frame = 0;
  };
  struct Queue {
    // The numbers taken since the queue was last empty: each one's place, 8 before it starts over.
    std::size_t added = 0;
    // The numbers still on, in the order they show (activeList).
    std::vector<Entry> entries;
  };

  std::array<Queue, Fighters> queues_{};
  std::vector<ShownNumber> shown_;
  std::vector<std::int32_t> moved_;
};

// The numbers as the settings a document reads, under `setting` (the battle's by default).
[[nodiscard]] ScreenSettings settingsOf(const std::vector<ShownNumber>& shown,
                                        std::string_view setting = DamageNumbersSetting);
// Smooth motion: the numbers `progress` (0 to 1) of the way from where the step before drew them
// to where the last one did, one frame behind; at 1, settingsOf(numbers.shown()).
[[nodiscard]] ScreenSettings settingsOf(const DamageNumbers& numbers, float progress,
                                        std::string_view setting = DamageNumbersSetting);
// DamageAdvantagesSetting for the numbers shown.
[[nodiscard]] ScreenSetting advantagesOf(const std::vector<ShownNumber>& shown);

} // namespace dwe::screens
