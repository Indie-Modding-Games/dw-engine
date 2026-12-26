#include <DamageNumbers.hpp>
#include <ScreensHudMath.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::screens {
namespace {

// How far a number moves down on each of its first 21 frames (entity_text.c:
// ENTITY_TEXT_Y_OFFSETS): up 20 and back, then up 10 and down to 4 over where it started.
constexpr std::array<std::int32_t, 21> Bounce{
    0, -7, -5, -5, -2, -1, 1, 2, 5, 5, 7, -4, -3, -2, 0, -1, 1, 0, 2, 3, 0,
};
// A number shows for 31 frames; the next one in its queue waits until it has shown 11.
constexpr std::int32_t LastFrame = 31;
constexpr std::int32_t NextAfter = 11;
// setCombatTextPosition: 8 pixels over the feet; addEntityText: 4 pixels right and down for each
// number the queue took before.
constexpr std::int32_t Lift = 8;
constexpr std::int32_t Stagger = 4;

} // namespace

void DamageNumbers::add(std::size_t fighter, std::int32_t value, NumberColour colour,
                        std::optional<WindowFraction> feet, NumberIcon icon,
                        std::int32_t advantage) {
  if (fighter >= Fighters) {
    return;
  }
  Queue& queue = queues_.at(fighter);
  if (queue.entries.size() == PerFighter) {
    return;
  }
  const auto stagger = static_cast<std::int32_t>(queue.added % PerFighter) * Stagger;
  queue.entries.push_back({.anchor = feet,
                           .x = stagger,
                           .y = stagger - Lift,
                           .value = value,
                           .colour = colour,
                           .icon = icon,
                           .advantage = advantage,
                           .frame = 0});
  ++queue.added;
}

void DamageNumbers::follow(std::size_t fighter, std::optional<WindowFraction> feet) {
  if (fighter >= Fighters || !feet) {
    return;
  }
  for (Entry& entry : queues_.at(fighter).entries) {
    entry.anchor = feet;
  }
  for (ShownNumber& number : shown_) {
    if (number.fighter == fighter) {
      number.anchor = *feet;
    }
  }
}

void DamageNumbers::step() {
  shown_.clear();
  moved_.clear();
  for (std::size_t fighter = 0; fighter < queues_.size(); ++fighter) {
    Queue& queue = queues_.at(fighter);
    for (std::size_t index = 0; index < queue.entries.size(); ++index) {
      Entry& entry = queue.entries[index];
      // The one before it is still rising (one that just went counts as gone).
      if (index > 0 && queue.entries[index - 1].frame < NextAfter) {
        break;
      }
      std::int32_t moved = 0;
      if (entry.frame < static_cast<std::int32_t>(Bounce.size())) {
        moved = Bounce.at(static_cast<std::size_t>(entry.frame));
        entry.y += moved;
      }
      if (entry.anchor) {
        shown_.push_back({.anchor = *entry.anchor,
                          .x = entry.x,
                          .y = entry.y,
                          .value = entry.value,
                          .colour = entry.colour,
                          .icon = entry.icon,
                          .advantage = entry.advantage,
                          .fighter = fighter});
        moved_.push_back(moved);
      }
      ++entry.frame;
    }
    std::erase_if(queue.entries, [](const Entry& entry) { return entry.frame >= LastFrame; });
    if (queue.entries.empty()) {
      queue.added = 0;
    }
  }
}

void DamageNumbers::clear() {
  for (Queue& queue : queues_) {
    queue = Queue{};
  }
  shown_.clear();
  moved_.clear();
}

bool DamageNumbers::moving() const {
  return std::ranges::any_of(moved_, [](std::int32_t moved) { return moved != 0; });
}

bool DamageNumbers::empty() const {
  return std::ranges::all_of(queues_, [](const Queue& queue) { return queue.entries.empty(); });
}

namespace {

// One number in a setting's text: its anchor, x, y as `y` spells it, value, colour and icon.
void appendNumber(std::string& text, const ShownNumber& number, std::string_view y) {
  std::format_to(std::back_inserter(text), "{:.1f} {:.1f} {} {} {} {} {} ",
                 rounded(number.anchor.x * Percent), rounded(number.anchor.y * Percent), number.x,
                 y, number.value, static_cast<int>(number.colour), static_cast<int>(number.icon));
}

} // namespace

ScreenSettings settingsOf(const std::vector<ShownNumber>& shown, std::string_view setting) {
  std::string text;
  for (const ShownNumber& number : shown) {
    appendNumber(text, number, std::format("{}", number.y));
  }
  return {{.name = std::string{setting}, .value = std::move(text)}};
}

ScreenSetting advantagesOf(const std::vector<ShownNumber>& shown) {
  std::string text;
  for (const ShownNumber& number : shown) {
    std::format_to(std::back_inserter(text), "{} ", number.advantage);
  }
  return {.name = std::string{DamageAdvantagesSetting}, .value = std::move(text)};
}

ScreenSettings settingsOf(const DamageNumbers& numbers, float progress, std::string_view setting) {
  const std::vector<ShownNumber>& shown = numbers.shown();
  if (progress >= 1.0F || !numbers.moving()) {
    return settingsOf(shown, setting);
  }
  const double behind = 1.0 - std::max(static_cast<double>(progress), 0.0);
  std::string text;
  for (std::size_t i = 0; i < shown.size(); ++i) {
    const ShownNumber& number = shown[i];
    const double y = number.y - (numbers.moved().at(i) * behind);
    appendNumber(text, number, std::format("{:.2f}", y));
  }
  return {{.name = std::string{setting}, .value = std::move(text)}};
}

} // namespace dwe::screens
