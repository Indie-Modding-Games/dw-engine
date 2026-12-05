#pragma once

#include <GameSession.hpp>
#include <SessionSystem.hpp>
#include <StoryAdapter.hpp>

#include <cstdint>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "adapter_fixture.hpp"
#include "session_fixture.hpp"

// The made-up tables and the story session the story adapter's tests share.
namespace dwe::session::testing::story {

// Made-up numbers, not the original's: the first partner is number 3, the other starting one 17.
constexpr std::int32_t FirstPartnerNumber = 3;
constexpr std::int32_t OtherPartnerNumber = 17;
constexpr std::int32_t NewGameTrigger = 9;

inline std::string digimonRow(std::string_view id, std::int32_t index) {
  return std::format(R"(- id: "{}"
  index: {}
  name: "{}"
  file_name: null
  bone_count: 1
  radius: 100
  height: 200
  type: 1
  level: 3
  special: [0, null, null]
  drop_item: null
  drop_chance: 0
  moves: [null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null]
)",
                     id, index, id);
}

inline const std::string digimonTable =
    "digimon:\n" + digimonRow("agum", FirstPartnerNumber) + digimonRow("other", OtherPartnerNumber);

// The new game sets trigger 9; its opening, which field/warps' start (twna01 exit 1) skips, sets
// 54, 55 and 75; game code may raise either starting partner.
inline const std::string newGameStory = std::format(
    "map: twna01\nscript: 1\ntriggers_set: [{}]\ntriggers_unknown: [{}, {}]\n"
    "opening: {{exit: 9, section: 54, to: {{map: topn01, exit: 9}}, sets: [54, 55, 75]}}\n",
    NewGameTrigger, dwe::session::FirstRaisedTrigger + FirstPartnerNumber,
    dwe::session::FirstRaisedTrigger + OtherPartnerNumber);

struct StorySession {
  std::unique_ptr<dwe::session::GameSession> session;
  dwe::session::StoryAdapter* story = nullptr;
};

inline StorySession storySession(const TestPacks& packs, std::string_view rulesetId = "original") {
  auto adapter = std::make_unique<dwe::session::StoryAdapter>(
      dwe::session::StoryAdapterDesc{.files = &packs.files()});
  dwe::session::StoryAdapter* story = adapter.get();
  std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
  systems.push_back(std::move(adapter));
  return {.session = newGameWith(packs, std::move(systems), nullptr, 7, rulesetId), .story = story};
}

inline bool isSet(const dwe::session::StoryAdapter& story, std::int32_t trigger) {
  return story.state().trigger(trigger).value_or(false);
}

} // namespace dwe::session::testing::story
