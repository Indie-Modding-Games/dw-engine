#include <CoreLog.hpp>
#include <GameMode.hpp>
#include <SaveAutosave.hpp>
#include <SessionAutosave.hpp>
#include <SessionMessages.hpp>
#include <SessionParts.hpp>
#include <SessionRuleBook.hpp>

#include <utility>

namespace dwe::session {

namespace {

using messages::formatMessage;

core::Result<game::randomizer::RandomizerRules> readRandomizer(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(game::randomizer::RandomizerSection);
  if (section == nullptr) {
    return game::randomizer::RandomizerRules{};
  }
  return game::randomizer::readRandomizerRules(*section);
}

// The rules of the session's own parts, read before any is applied: a ruleset that fails one
// changes nothing.
struct OwnRules {
  ruleset::ClockRules clock;
  game::partner::PartnerRules partner;
  SessionRules session;
  game::save::AutosaveRules autosave;
  game::randomizer::RandomizerRules randomizer;
};

core::Result<OwnRules> readOwnRules(const ruleset::Ruleset& current) {
  auto stateRules = readStateRules(current);
  if (!stateRules) {
    return std::unexpected{stateRules.error()};
  }
  auto sessionRules = readSessionRules(current);
  if (!sessionRules) {
    return std::unexpected{sessionRules.error()};
  }
  auto autosaveRules = game::save::readAutosaveRules(current);
  if (!autosaveRules) {
    return std::unexpected{autosaveRules.error()};
  }
  auto randomizerRules = readRandomizer(current);
  if (!randomizerRules) {
    return std::unexpected{randomizerRules.error()};
  }
  return OwnRules{.clock = stateRules->clock,
                  .partner = std::move(stateRules->partner),
                  .session = std::move(*sessionRules),
                  .autosave = *autosaveRules,
                  .randomizer = std::move(*randomizerRules)};
}

} // namespace

core::Result<StateRules> readStateRules(const ruleset::Ruleset& current) {
  auto clockRules = ruleset::readClockRules(current);
  if (!clockRules) {
    return std::unexpected{clockRules.error()};
  }
  auto partnerRules = game::partner::loadPartnerRules(current);
  if (!partnerRules) {
    return std::unexpected{partnerRules.error()};
  }
  return StateRules{.clock = *clockRules, .partner = std::move(*partnerRules)};
}

SessionRuleBook::SessionRuleBook(SessionParts& parts, ruleset::RulesetStore store)
    : parts_(&parts), store_(std::move(store)), revision_(store_.revision()) {}

const SessionRules& SessionRuleBook::sessionRules() const {
  return parts_->state->rules;
}

const game::partner::PartnerRules& SessionRuleBook::partnerRules() const {
  return parts_->state->partnerRules;
}

const std::string& SessionRuleBook::mode() const {
  return parts_->state->mode.id;
}

const game::randomizer::Randomizer& SessionRuleBook::randomizer() const {
  return parts_->state->randomizer;
}

std::vector<std::string> SessionRuleBook::roster() const {
  std::vector<std::string> ids;
  for (const auto& [id, care] : parts_->species->species()) {
    ids.push_back(id);
  }
  return ids;
}

std::vector<std::string> SessionRuleBook::rookies() const {
  std::vector<std::string> ids;
  for (const auto& [id, care] : parts_->species->species()) {
    if (care.level == game::partner::Level::Rookie) {
      ids.push_back(id);
    }
  }
  return ids;
}

const std::string& SessionRuleBook::battleSystem() const {
  return parts_->state->mode.battle;
}

core::Result<void> SessionRuleBook::setBattleSystem(std::string_view battle) {
  if (battle != game::modes::ClassicBattle && battle != game::modes::FolderBattle) {
    return core::fail(formatMessage(messages::UnknownBattleSystem, battle));
  }
  parts_->state->mode.battle = std::string{battle};
  return {};
}

const std::vector<game::modes::OptionPin>& SessionRuleBook::ownOptions() const {
  return parts_->state->mode.ownOptions;
}

void SessionRuleBook::setOwnOptions(std::vector<game::modes::OptionPin> options) {
  parts_->state->mode.ownOptions = std::move(options);
}

std::uint64_t SessionRuleBook::seed() const {
  return parts_->desc.seed;
}

core::Result<void> SessionRuleBook::read() {
  const ruleset::Ruleset& current = store_.current();
  auto own = readOwnRules(current);
  if (!own) {
    return std::unexpected{own.error()};
  }
  SessionState& state = *parts_->state;
  state.clock.setRules(own->clock);
  state.partnerRules = std::move(own->partner);
  state.partner.setRules(state.partnerRules);
  state.rules = std::move(own->session);
  state.randomizer.setRules(std::move(own->randomizer));
  parts_->autosave->setRules(own->autosave);
  for (const std::unique_ptr<SessionSystem>& system : parts_->desc.systems) {
    if (auto read = system->readRules(current); !read) {
      return read;
    }
  }
  return {};
}

void SessionRuleBook::follow() {
  if (store_.revision() == revision_) {
    return;
  }
  revision_ = store_.revision();
  if (auto read = this->read(); !read) {
    core::logError("{}", formatMessage(messages::RulesRefused, read.error().message));
    return;
  }
  core::logInfo("{}", formatMessage(messages::RulesChanged, revision_));
}

core::Result<void> SessionRuleBook::select(std::string_view rulesetId) {
  if (rulesetId == store_.current().id()) {
    return {};
  }
  if (auto selected = store_.select(rulesetId); !selected) {
    return core::fail(formatMessage(messages::RulesetFailed, rulesetId, selected.error().message));
  }
  follow();
  return {};
}

} // namespace dwe::session
