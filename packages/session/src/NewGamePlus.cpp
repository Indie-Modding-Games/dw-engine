#include <BattleAdapter.hpp>
#include <CardsAdapter.hpp>
#include <CoreYaml.hpp>
#include <NewGamePlus.hpp>
#include <PartnerRewind.hpp>
#include <SessionRuleBook.hpp>
#include <SessionSaveSections.hpp>
#include <StoryAdapter.hpp>
#include <StoryPlayerRecord.hpp>

#include <algorithm>
#include <utility>

namespace dwe::session {

bool savedCleared(const game::save::SaveFile& file) {
  const auto field = file.sections.find(sections::FieldName);
  if (field == file.sections.end() || !field->second.state.isMapping()) {
    return false;
  }
  const core::YamlNode* cleared = field->second.state.find("cleared");
  return cleared != nullptr && cleared->isScalar() && cleared->text() == "true";
}

std::vector<std::string> mergedLearned(std::vector<std::string> kept,
                                       const std::vector<std::string>& carried) {
  kept.insert(kept.end(), carried.begin(), carried.end());
  std::ranges::sort(kept);
  const auto repeats = std::ranges::unique(kept);
  kept.erase(repeats.begin(), repeats.end());
  return kept;
}

NewGamePlusCarry captureCarry(const GameSession& session, const GameSystems& systems) {
  NewGamePlusCarry carry;
  carry.tamerLevel = session.progress().tamer().level;
  carry.look = session.progress().tamer().look;
  if (const StoryAdapter* story = systems.world.story; story != nullptr) {
    carry.raised = story->record().raisedSpecies();
    for (std::int32_t medal = 0; medal < MedalCount; ++medal) {
      if (story->record().hasMedal(medal)) {
        carry.medals.push_back(medal);
      }
    }
  }
  if (const CardsAdapter* cards = systems.raising.cards; cards != nullptr) {
    if (const auto* collection = cards->collection(); collection != nullptr) {
      carry.cards = *collection;
    }
  }
  if (const BattleAdapter* battle = systems.raising.battle; battle != nullptr) {
    carry.learned = battle->moveBook().moves().learned;
  }
  return carry;
}

NewGamePlusCarry keptCarry(NewGamePlusCarry carry, const NewGamePlusKeeps& keeps) {
  if (!keeps.chart) {
    carry.raised.clear();
  }
  if (!keeps.medals) {
    carry.medals.clear();
  }
  if (!keeps.cards) {
    carry.cards.reset();
  }
  if (!keeps.techniques) {
    carry.learned.clear();
  }
  if (!keeps.tamerLevel) {
    carry.tamerLevel = 0;
  }
  if (!keeps.look) {
    carry.look.clear();
  }
  return carry;
}

core::Result<void> applyCarry(GameSession& session, const GameSystems& systems,
                              const NewGamePlusCarry& carry) {
  session.progress().setTamerLevel(std::max(session.progress().tamer().level, carry.tamerLevel));
  if (session.progress().tamer().look.empty()) {
    session.progress().setTamerLook(carry.look);
  }
  if (StoryAdapter* story = systems.world.story; story != nullptr) {
    for (const std::int32_t species : carry.raised) {
      story->record().markRaised(species);
    }
    for (const std::int32_t medal : carry.medals) {
      if (auto set = story->state().setTrigger(FirstMedalTrigger + medal, true); !set) {
        return set;
      }
    }
  }
  if (CardsAdapter* cards = systems.raising.cards; cards != nullptr && carry.cards) {
    if (auto* collection = cards->collection(); collection != nullptr) {
      *collection = *carry.cards;
    }
  }
  if (BattleAdapter* battle = systems.raising.battle; battle != nullptr) {
    auto& learned = battle->moveBook().moves().learned;
    learned = mergedLearned(std::move(learned), carry.learned);
  }
  if (systems.raising.partnerRewind != nullptr) {
    systems.raising.partnerRewind->markNewGamePlus();
  }
  return {};
}

core::Result<void> startNewGamePlus(GameSession& session, const GameSystems& systems,
                                    game::save::SlotId from, const NewGameChoice& choice) {
  if (auto loaded = session.saves().load(from); !loaded) {
    return loaded;
  }
  const NewGamePlusCarry carry = captureCarry(session, systems);
  if (auto started = session.startNewGame(choice); !started) {
    return started;
  }
  return applyCarry(session, systems,
                    keptCarry(carry, session.rules().sessionRules().newGame.plusKeeps));
}

} // namespace dwe::session
