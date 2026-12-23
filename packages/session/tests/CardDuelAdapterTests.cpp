#include <CardDuelAdapter.hpp>
#include <FileSystem.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <SaveFile.hpp>
#include <StoryAdapter.hpp>
#include <StoryScenes.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "CardPackRig.hpp"
#include "SessionRig.hpp"
#include "adapter_fixture.hpp"
#include "packages/game/card_duel/tests/support/CardPackFixture.hpp"
#include "packages/game/inventory/tests/fixture.hpp"
#include "packages/session/src/story_routines/routines.hpp"
#include "packages/session/src/story_scenes_context.hpp"
#include "session_fixture.hpp"

namespace {

namespace duel = dwe::game::card_duel;
namespace session = dwe::session;
using session::testing::errorOf;
using session::testing::TestPacks;

// The game pack's card_duel rules: the answer variable, the starter and practice decks.
constexpr std::int32_t Answer = 254;
constexpr std::uint16_t StarterDeck = 142;
constexpr std::uint16_t PracticeDeck = 143;

using session::testing::CardPack;

struct Duels {
  std::unique_ptr<session::GameSession> session;
  session::StoryAdapter* story = nullptr;
  session::InventoryAdapter* inventory = nullptr;
  session::CardDuelAdapter* duels = nullptr;
  session::testing::CardSystems systems;
};

Duels playDuels(const TestPacks& packs, const CardPack& cards) {
  std::vector<std::unique_ptr<session::SessionSystem>> systems;
  Duels made;
  made.systems = session::testing::addCardSystems(systems, packs, cards);
  made.inventory = made.systems.inventory;
  made.story = made.systems.story;
  made.duels = made.systems.duels;
  made.session = session::testing::newGameWith(packs, std::move(systems), nullptr, 3);
  return made;
}

std::int64_t answerOf(const Duels& duels) {
  return duels.story->state().variable(Answer).value_or(-1);
}

std::unique_ptr<session::StoryScenesContext> scenesFor(Duels& duels) {
  return session::testing::cardDuelScenes(*duels.session, duels.systems, Answer);
}

} // namespace

TEST_CASE("without the card pack the duels stay locked and routine 265 says so") {
  const TestPacks packs;
  const CardPack none{false};
  Duels duels = playDuels(packs, none);
  REQUIRE(duels.duels->rules() != nullptr);
  CHECK(duels.duels->data() == nullptr);
  CHECK_FALSE(duels.duels->setupFor(session::CardDuelMode::Practice, 1).has_value());
  auto scenes = scenesFor(duels);
  REQUIRE(duels.story->state().setVariable(Answer, 2));
  REQUIRE(scenes->routines.call(session::CardDuelRoutine));
  CHECK(scenes->requests.screenRequests.empty());
  CHECK(answerOf(duels) == static_cast<std::int64_t>(session::CardDuelAnswer::NoPack));
}

TEST_CASE("routine 265 opens the card duel screen with the mode and waits for it") {
  const TestPacks packs;
  const CardPack cards;
  Duels duels = playDuels(packs, cards);
  REQUIRE(duels.duels->data() != nullptr);
  auto scenes = scenesFor(duels);
  REQUIRE(duels.story->state().setVariable(Answer, 3));
  REQUIRE(scenes->routines.call(session::CardDuelRoutine));
  REQUIRE(scenes->requests.screenRequests.size() == 1);
  const auto& request = scenes->requests.screenRequests.front();
  CHECK(request.screen == session::StoryScreen::CardDuel);
  CHECK(request.first == 3);
  CHECK(request.waits);
}

TEST_CASE("the first duel lends the starter deck and adds its cards to the save") {
  const TestPacks packs;
  const CardPack cards;
  Duels duels = playDuels(packs, cards);
  CHECK(duels.duels->record().collection().empty());
  const auto deck = duels.duels->playerDeck();
  REQUIRE_MESSAGE(deck.has_value(), errorOf(deck));
  CHECK(*deck == duels.duels->data()->deck(StarterDeck)->cards);
  REQUIRE(duels.duels->record().deck().has_value());
  std::size_t held = 0;
  for (const auto& [card, count] : duels.duels->record().collection()) {
    CHECK(count <= session::CardDuelRecord::MaxCopies);
    held += count;
  }
  CHECK(held == duel::DeckSize);
  // A second ask lends nothing more.
  REQUIRE(duels.duels->playerDeck().has_value());
  std::size_t again = 0;
  for (const auto& [card, count] : duels.duels->record().collection()) {
    again += count;
  }
  CHECK(again == held);
}

TEST_CASE("each mode plays the save's deck against its own opponent") {
  const TestPacks packs;
  const CardPack cards;
  Duels duels = playDuels(packs, cards);
  const auto practice = duels.duels->setupFor(session::CardDuelMode::Practice, 9);
  REQUIRE_MESSAGE(practice.has_value(), errorOf(practice));
  CHECK(practice->human == 0);
  CHECK(practice->duel.sides[1].deck == duels.duels->data()->deck(PracticeDeck)->cards);
  const duel::CardDuelRules& rules = *duels.duels->rules();
  for (std::uint64_t seed = 0; seed < 20; ++seed) {
    const auto hard = duels.duels->setupFor(session::CardDuelMode::TrainingHard, seed);
    REQUIRE(hard.has_value());
    bool inRange = false;
    for (std::uint16_t id = rules.training[2].firstDeck; id <= rules.training[2].lastDeck; ++id) {
      inRange = inRange || hard->duel.sides[1].deck == duels.duels->data()->deck(id)->cards;
    }
    CHECK(inRange);
    CHECK(hard->skill.mistakePercent == duel::skillTier(rules.training[2].skill).mistakePercent);
  }
  CHECK_FALSE(duels.duels->setupFor(session::CardDuelMode::ShowDeck, 1).has_value());
  const auto match = duel::Match::start(*duels.duels->data(), *practice);
  CHECK(match.has_value());
}

TEST_CASE("a finished duel counts in the save, pays a training win and answers the story") {
  const TestPacks packs;
  const CardPack cards;
  Duels duels = playDuels(packs, cards);
  const std::int32_t before = duels.inventory->inventory().money();
  const auto won =
      duels.duels->finish(session::CardDuelMode::TrainingNormal, duel::MatchResult::Won);
  REQUIRE(won.has_value());
  CHECK(won->answer == session::CardDuelAnswer::Won);
  CHECK(won->bits == duels.duels->rules()->training[1].bits);
  CHECK(duels.inventory->inventory().money() == before + won->bits);
  CHECK(answerOf(duels) == static_cast<std::int64_t>(session::CardDuelAnswer::Won));
  CHECK(duels.duels->record().stats().trainingWins[1] == 1);

  const auto lost = duels.duels->finish(session::CardDuelMode::Practice, duel::MatchResult::Lost);
  REQUIRE(lost.has_value());
  CHECK(lost->bits == 0);
  CHECK_FALSE(duels.duels->record().stats().practiceDone);
  REQUIRE(duels.duels->finish(session::CardDuelMode::Practice, duel::MatchResult::Won).has_value());
  CHECK(duels.duels->record().stats().practiceDone);

  const auto left =
      duels.duels->finish(session::CardDuelMode::Practice, duel::MatchResult::Playing);
  REQUIRE(left.has_value());
  CHECK(left->answer == session::CardDuelAnswer::Left);
  CHECK(duels.duels->record().stats().duels == 3);
  CHECK(duels.duels->record().stats().wins == 2);
}

TEST_CASE("the save keeps each game's cards and duel record") {
  const TestPacks packs;
  const CardPack cards;
  Duels saving = playDuels(packs, cards);
  REQUIRE(saving.duels->playerDeck().has_value());
  REQUIRE(saving.duels->finish(session::CardDuelMode::TrainingEasy, duel::MatchResult::Won)
              .has_value());
  const auto file = saving.session->saves().saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  REQUIRE(file->sections.contains(session::CardDuelAdapter::SaveName));

  Duels loading = playDuels(packs, cards);
  const auto read =
      loading.session->saves().loadFile(session::testing::session_rig::throughText(*file));
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  CHECK(loading.duels->record().collection() == saving.duels->record().collection());
  CHECK(loading.duels->record().deck() == saving.duels->record().deck());
  CHECK(loading.duels->record().stats().trainingWins[0] == 1);
  CHECK(loading.duels->record().stats().wins == 1);

  // A new game starts with no cards.
  Duels fresh = playDuels(packs, cards);
  CHECK(fresh.duels->record().collection().empty());
  CHECK_FALSE(fresh.duels->record().deck().has_value());
}

TEST_CASE("a save from before the card duels reads as no cards") {
  session::CardDuelRecord record;
  record.addCard(3);
  REQUIRE(record.readMissing());
  CHECK(record.collection().empty());
  for (int copy = 0; copy <= session::CardDuelRecord::MaxCopies; ++copy) {
    record.addCard(5);
  }
  CHECK(record.collection().at(5) == session::CardDuelRecord::MaxCopies);
}
