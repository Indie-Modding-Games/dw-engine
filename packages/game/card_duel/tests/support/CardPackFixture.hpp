#pragma once

#include <FileSystem.hpp>

#include <cstddef>
#include <format>
#include <string>
#include <string_view>

// A small card pack written as the extractor writes one (duel/cards, duel/decks, duel/ai), with
// authored numbers only: no disc data and no names. Creatures 0 to 11 (three specialties, each
// with a first, second and third level and a spare first level), options 12 to 15 with no effect,
// evolve cards 16 to 23 (one per evolve effect); `decks` decks of those cards.
namespace dwe::game::card_duel::test {

inline constexpr int FixtureCreatures = 12;
inline constexpr int FixtureFirstOption = 12;
inline constexpr int FixtureFirstEvolve = 16;
inline constexpr int FixtureCards = 24;

inline std::string fixtureCardsYaml() {
  std::string out = "cards:\n";
  constexpr std::string_view NoSupport = "{priority: 0, conditions: [], actions: []}";
  for (int id = 0; id < FixtureCreatures; ++id) {
    const int specialty = id / 4;
    const int step = id % 4;
    const int level = step == 3 ? 0 : (step == 0 ? 0 : step + 1);
    const int hp = 400 + (100 * step) + (level * 200);
    out += std::format("  - {{id: {}, kind: creature, reward_rank: {}, specialty: {}, level: {}, "
                       "evolve_cost: {}, point_value: {}, hp: {}, attacks: [{}, {}, {}], "
                       "cross_effect: 0, support: {}}}\n",
                       id, step, specialty, level, level * 10, 10 + (level * 10), hp,
                       200 + (level * 150), 150 + (level * 100), 100 + (level * 50), NoSupport);
  }
  for (int id = FixtureFirstOption; id < FixtureFirstEvolve; ++id) {
    out +=
        std::format("  - {{id: {}, kind: option, reward_rank: 1, support: {}}}\n", id, NoSupport);
  }
  for (int id = FixtureFirstEvolve; id < FixtureCards; ++id) {
    out += std::format("  - {{id: {}, kind: evolve, reward_rank: 2, evolve_effect: {}}}\n", id,
                       id - FixtureFirstEvolve);
  }
  return out;
}

inline std::string fixtureDecksYaml(int decks) {
  std::string out = "decks:\n";
  for (int deck = 0; deck < decks; ++deck) {
    std::string cards;
    for (int slot = 0; slot < 30; ++slot) {
      int card = (slot + deck) % FixtureCreatures;
      if (slot % 10 == 9) {
        card = FixtureFirstOption + ((slot + deck) % 4);
      } else if (slot % 6 == 5) {
        card = FixtureFirstEvolve + ((slot + deck) % 8);
      }
      cards += std::format("{}{}", slot == 0 ? "" : ", ", card);
    }
    const int style = deck % 4;
    out +=
        std::format("  - {{id: {}, cards: [{}], cpu_style: {{place: {}, attack: {}, redraw: {}, "
                    "support: {}}}, stage: {}, stage_arg: 0, prize_pack: 0, partner_armor: 0}}\n",
                    deck, cards, style, style, style, style, deck / 12);
  }
  return out;
}

inline std::string fixtureAiYaml() {
  return "voiding_cards: []\npile_effect_cards: []\nrevive_cards: []\nrecovery_cards: []\n";
}

// Writes the pack under `root` (pack.yaml and duel/).
inline void addFixtureCardPack(assets::MemoryFileSystem& memory, std::string_view root,
                               int decks = 144) {
  memory.addFile(std::format("{}/pack.yaml", root),
                 std::format("id: {}\nversion: 0.1.0\nlayer: base\n", root));
  memory.addFile(std::format("{}/duel/cards.yaml", root), fixtureCardsYaml());
  memory.addFile(std::format("{}/duel/decks.yaml", root), fixtureDecksYaml(decks));
  memory.addFile(std::format("{}/duel/ai.yaml", root), fixtureAiYaml());
}

} // namespace dwe::game::card_duel::test
