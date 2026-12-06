#include "story_set_command.hpp"

#include <CardsAdapter.hpp>
#include <CoreNumberText.hpp>
#include <CoreWords.hpp>
#include <StoryState.hpp>

#include <format>
#include <optional>
#include <vector>

namespace dwe::app {

namespace {

constexpr std::int32_t ByteLimit = 255;
// battle_ui.c and script_interp.c (ADD_MONEY): the bits never pass 999999.
constexpr std::int32_t MoneyLimit = 999999;
// script_interp.c (call_routine 31): the shops' tally is a 16-bit signed number.
constexpr std::int32_t TallyLimit = 32767;

} // namespace

core::Result<StoryWrite> storyWriteFromText(std::string_view text) {
  const std::vector<std::string_view> words = core::wordsOf(text);
  const auto usage = [&] {
    return core::fail(std::format("'{}': expected 'trigger <n> on|off', 'var <n> <0-255>', "
                                  "'money <0-{}>', 'tally <0-{}>' or 'card <n> <1-255>'",
                                  text, MoneyLimit, TallyLimit));
  };
  if (words.size() == 2 && words[0] == "money") {
    const auto bits = core::wholeNumber<std::int32_t>(words[1]);
    if (!bits || *bits < 0 || *bits > MoneyLimit) {
      return usage();
    }
    return StoryWrite{.kind = StoryWrite::Kind::Money, .number = 0, .value = *bits};
  }
  if (words.size() == 2 && words[0] == "tally") {
    const auto amount = core::wholeNumber<std::int32_t>(words[1]);
    if (!amount || *amount < 0 || *amount > TallyLimit) {
      return usage();
    }
    return StoryWrite{.kind = StoryWrite::Kind::Tally, .number = 0, .value = *amount};
  }
  if (words.size() != 3) {
    return usage();
  }
  const auto number = core::wholeNumber<std::int32_t>(words[1]);
  if (!number) {
    return usage();
  }
  if (words[0] == "trigger" && (words[2] == "on" || words[2] == "off")) {
    return StoryWrite{
        .kind = StoryWrite::Kind::Trigger, .number = *number, .value = words[2] == "on" ? 1 : 0};
  }
  if (words[0] == "var") {
    const auto value = core::wholeNumber<std::int32_t>(words[2]);
    if (!value || *value < 0 || *value > ByteLimit) {
      return usage();
    }
    return StoryWrite{.kind = StoryWrite::Kind::Variable, .number = *number, .value = *value};
  }
  if (words[0] == "card") {
    const auto copies = core::wholeNumber<std::int32_t>(words[2]);
    if (!copies || *copies < 1 || *copies > ByteLimit) {
      return usage();
    }
    return StoryWrite{.kind = StoryWrite::Kind::Card, .number = *number, .value = *copies};
  }
  return usage();
}

core::Result<void> applyStoryWrite(game::story::StoryState& state, const StoryWrite& write) {
  if (write.kind == StoryWrite::Kind::Card) {
    return core::fail(std::format("card {} is no story state", write.number));
  }
  if (write.kind == StoryWrite::Kind::Trigger) {
    return state.setTrigger(write.number, write.value != 0);
  }
  if (write.kind == StoryWrite::Kind::Money) {
    return core::fail(std::string{"money goes to the bag, not to the story's state"});
  }
  if (write.kind == StoryWrite::Kind::Tally) {
    return core::fail(
        std::string{"the tally lives in the story adapter, not in the story's state"});
  }
  return state.setVariable(write.number, static_cast<std::uint8_t>(write.value));
}

core::Result<void> applyCardWrite(session::CardsAdapter& cards, const StoryWrite& write) {
  if (write.kind != StoryWrite::Kind::Card) {
    return core::fail("not a card write");
  }
  for (std::int32_t copy = 0; copy < write.value; ++copy) {
    if (auto given = cards.giveCopy(write.number); !given) {
      return given;
    }
  }
  return {};
}

} // namespace dwe::app
