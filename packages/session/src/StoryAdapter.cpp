#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <SessionMessages.hpp>
#include <SessionStoryMusicApi.hpp>
#include <StoryAdapter.hpp>
#include <StoryLock.hpp>
#include <StoryStateYaml.hpp>

#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

using messages::formatMessage;

namespace {

core::Result<void> checkedRead(const ruleset::Section& section, auto read) {
  if (auto rules = read(section); !rules) {
    return std::unexpected{rules.error()};
  }
  return {};
}

} // namespace

ruleset::SectionChecks StoryAdapter::sectionChecks() const {
  ruleset::SectionChecks checks{
      {std::string{StorySection},
       [](const ruleset::Section& section) { return checkedRead(section, readStoryRules); }},
      {std::string{DialogueSection},
       [](const ruleset::Section& section) { return checkedRead(section, readDialogueRules); }}};
  checks.merge(storyLockSectionChecks());
  return checks;
}

core::Result<void> StoryAdapter::readRules(const ruleset::Ruleset& rules) {
  if (parts_.files == nullptr) {
    return core::fail(std::string{messages::NoFiles});
  }
  auto section = rules.requireSection(StorySection);
  if (!section) {
    return std::unexpected{section.error()};
  }
  const auto storyRules = readStoryRules(**section);
  if (!storyRules) {
    return std::unexpected{storyRules.error()};
  }
  auto dialogueSection = rules.requireSection(DialogueSection);
  if (!dialogueSection) {
    return std::unexpected{dialogueSection.error()};
  }
  const auto dialogueRules = readDialogueRules(**dialogueSection);
  if (!dialogueRules) {
    return std::unexpected{dialogueRules.error()};
  }
  auto lock = storyLockOf(rules, parts_.storyStage);
  if (!lock) {
    return std::unexpected{lock.error()};
  }
  parts_.lock = std::move(*lock);
  followCapacity(*storyRules);
  if (parts_.scripts.vm() == nullptr) {
    if (auto wired = wire(*storyRules, *dialogueRules); !wired) {
      return wired;
    }
  } else {
    followRules(*storyRules, *dialogueRules);
  }
  return parts_.newGame.read(*parts_.files, rules);
}

core::Result<void> StoryAdapter::addSaveSections(game::save::SaveSections& sections) {
  game::save::MigrationChain chain;
  chain.add(game::story::storyStateFromVersion1);
  return sections.add(std::string{StorySaveName}, parts_.saves, chain);
}

core::Result<void> StoryAdapter::wire(const StorySectionRules& story,
                                      const game::story::DialogueRules& dialogue) {
  StoryScripts& scripts = parts_.scripts;
  if (auto built = scripts.build(*parts_.files, parts_.state, story, dialogue); !built) {
    return built;
  }
  parts_.coop.follow(story);
  if (auto npcs = parts_.npcs.wire(); !npcs) {
    return npcs;
  }
  scripts.dialogue()->setSpeakerHold([npcs = &parts_.npcs](std::int64_t speaker) {
    if (game::story::NpcOrders* orders = npcs->npcOrders()) {
      orders->holdOwner(speaker);
    }
  });
  if (auto flow = parts_.field.wire(); !flow) {
    return flow;
  }
  if (auto music = publishStoryMusic(*scripts.vm(), scripts.ports().music); !music) {
    return music;
  }
  if (auto checked = scripts.host()->modules().checkModules(); !checked) {
    return checked;
  }
  if (auto started = scripts.startRunner(story, parts_.field.ports()); !started) {
    return started;
  }
  return parts_.field.publishMotion();
}

void StoryAdapter::followCapacity(const StorySectionRules& story) {
  if (story.capacity != parts_.capacity) {
    core::logInfo("{}", formatMessage(messages::StoryCapacity, story.capacity.triggers(),
                                      story.capacity.variables(), story.extraRaised.species));
  }
  parts_.capacity = story.capacity;
  parts_.record.setExtraRange(story.extraRaised);
  parts_.state.setCapacity(parts_.capacity);
}

void StoryAdapter::followRules(const StorySectionRules& story,
                               const game::story::DialogueRules& dialogue) {
  parts_.coop.follow(story);
  parts_.scripts.follow(story, dialogue, parts_.field.ports());
}

void StoryAdapter::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  if (parts_.scripts.runner() == nullptr) {
    return;
  }
  parts_.scripts.bind(session);
  parts_.field.playUnplayedChange();
  if (game::story::StoryRunner* runner = parts_.scripts.runner()) {
    runner->tick();
  }
  parts_.npcs.followHolds();
  session.field().setScriptRunning(parts_.scripts.busy());
}

game::story::RequestOutcome StoryAdapter::request(game::story::SectionRef section,
                                                  game::story::StartTiming timing) {
  DWE_ASSERT(parts_.scripts.runner() != nullptr);
  return parts_.scripts.runner()->request(section, timing);
}

core::Result<void> StoryAdapter::reloadScripts() {
  // Only a running section holds the loaded modules: a section that is about to start (a step
  // cell requests its section every frame) starts from the reloaded ones.
  StoryLuaHost* host = parts_.scripts.host();
  return host != nullptr ? host->reloadScripts() : core::Result<void>{};
}

core::Result<void> StoryAdapter::startNewGame(GameSession& session) {
  parts_.scripts.ports().random.bind(session.random());
  const std::string& partner = session.partner().state().species;
  parts_.state = newGameState(partner);
  // A randomized starter numbered past the raised triggers is raised all the same.
  parts_.record.startNewGame(parts_.newGame.numberOf(partner));
  parts_.shopTally = 0;
  core::logInfo("{}", formatMessage(messages::StoryNewGame, parts_.state.triggersSet()));
  return {};
}

} // namespace dwe::session
