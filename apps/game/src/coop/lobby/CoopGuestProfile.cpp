#include "coop/lobby/CoopGuestProfile.hpp"

#include <BattleAdapter.hpp>
#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CardMarketRecord.hpp>
#include <CoopProtocol.hpp>
#include <EvolutionAdapter.hpp>
#include <GameMode.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerStateYaml.hpp>
#include <SaveFile.hpp>
#include <SessionRules.hpp>
#include <StoryAdapter.hpp>
#include <StoryStateYaml.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <optional>

#include "coop/lobby/CoopGuestReturn.hpp"

namespace dwe::app {
namespace {
constexpr std::string_view ProfilePartnerSection = "partner";
constexpr std::string_view ModeSection = "mode";
constexpr std::string_view ModeIdKey = "id";
static_assert(CoopGuestOwnSections[0] == ProfilePartnerSection);
static_assert(CoopGuestOwnSections[1] == session::MovesSaveName);
static_assert(CoopGuestOwnSections[2] == session::EvolutionSaveName);
static_assert(CoopGuestOwnSections[3] == session::InventorySaveName);
static_assert(CoopGuestOwnSections[4] == session::CardDuelAdapter::SaveName);
static_assert(CoopGuestOwnSections[5] == session::CardMarketRecord::SaveName);
static_assert(CoopGuestOwnSections[6] == session::CardDecks::SaveName);

bool isCardSection(std::string_view name) {
  return name == session::CardDuelAdapter::SaveName ||
         name == session::CardMarketRecord::SaveName || name == session::CardDecks::SaveName;
}

struct TriggerRange {
  std::int32_t first;
  std::int32_t count;
};

constexpr std::array PlayerPageTriggers{
    TriggerRange{session::FirstMedalTrigger, session::MedalCount},
    TriggerRange{session::FirstPlayerItemTrigger, session::PlayerItemCount},
    TriggerRange{session::FirstRaisedTrigger, session::RaisedSpeciesLimit}};

std::optional<game::story::StoryState> storyOf(const game::save::SaveFile& file) {
  const auto section = file.sections.find(session::StorySaveName);
  if (section == file.sections.end()) {
    return std::nullopt;
  }
  core::YamlNode state = section->second.state;
  if (section->second.version == 1) {
    auto migrated = game::story::storyStateFromVersion1(std::move(state));
    if (!migrated) {
      return std::nullopt;
    }
    state = std::move(*migrated);
  } else if (section->second.version != game::story::StoryStateVersion) {
    return std::nullopt;
  }
  const core::YamlNode* triggers = state.isMapping() ? state.find("triggers") : nullptr;
  const core::YamlNode* extra = state.isMapping() ? state.find("extra_variables") : nullptr;
  if (triggers == nullptr || !triggers->isScalar()) {
    return std::nullopt;
  }
  const auto bits = static_cast<std::int32_t>(triggers->text().size() / 2 * 8);
  const std::size_t extras = extra != nullptr && extra->isSequence() ? extra->items().size() : 0;
  const game::story::StoryCapacity capacity{.extraTriggers =
                                                std::max(0, bits - game::story::BaseTriggerCount),
                                            .extraVariables = static_cast<std::int32_t>(extras)};
  auto story = game::story::fromYaml(state, capacity);
  if (!story) {
    return std::nullopt;
  }
  return std::move(*story);
}

void takeGuestPlayerPage(game::save::SaveFile& world, const game::save::SaveFile& guest) {
  world.header.summary.tamer = guest.header.summary.tamer;
  world.header.playSeconds = guest.header.playSeconds;
  if (const auto own = guest.sections.find(session::TamerSection); own != guest.sections.end()) {
    world.sections.insert_or_assign(std::string{session::TamerSection}, own->second);
  }
  auto story = storyOf(world);
  const auto guestStory = storyOf(guest);
  if (!story || !guestStory) {
    return;
  }
  for (const auto [first, count] : PlayerPageTriggers) {
    for (std::int32_t trigger = first; trigger < first + count; ++trigger) {
      (void)story->setTrigger(trigger, guestStory->trigger(trigger).value_or(false));
    }
  }
  world.sections.insert_or_assign(
      std::string{session::StorySaveName},
      game::save::SavedSection{.version = game::story::StoryStateVersion,
                               .state = game::story::toYaml(*story)});
}
} // namespace

core::Result<CoopGuestPartnerProfile> extractCoopGuestPartnerProfile(std::string_view saveText) {
  if (saveText.empty() || saveText.size() > game::coop::MaxProfileBytes) {
    return core::fail("cooperative guest save is empty or larger than a profile transfer");
  }
  auto parsed = game::save::parseSaveFile(saveText);
  if (!parsed)
    return std::unexpected{parsed.error()};

  const auto section = parsed->sections.find(ProfilePartnerSection);
  if (section == parsed->sections.end()) {
    return core::fail("cooperative guest save has no partner section");
  }
  game::save::MigrationChain migrations;
  migrations.add(game::partner::addVirusBackupSpecies);
  auto migrated =
      migrations.migrate(section->second.state, section->second.version, "section 'partner'");
  if (!migrated)
    return std::unexpected{migrated.error()};

  auto state = game::partner::fromYaml(*migrated);
  if (!state)
    return std::unexpected{state.error()};
  if (state->species.empty()) {
    return core::fail("cooperative guest partner has no species");
  }
  return CoopGuestPartnerProfile{.species = state->species,
                                 .nickname = parsed->header.summary.nickname,
                                 .state = std::move(*state)};
}

core::Result<std::string> hostWorldWithGuestPartner(std::string_view hostSaveText,
                                                    std::string_view guestSaveText) {
  auto host = game::save::parseSaveFile(hostSaveText);
  if (!host)
    return std::unexpected{host.error()};
  auto guest = extractCoopGuestPartnerProfile(guestSaveText);
  if (!guest)
    return std::unexpected{guest.error()};

  host->sections.insert_or_assign(
      std::string{ProfilePartnerSection},
      game::save::SavedSection{.version = game::partner::PartnerStateVersion,
                               .state = game::partner::toYaml(guest->state)});
  if (auto parsedGuest = game::save::parseSaveFile(guestSaveText)) {
    takeGuestPlayerPage(*host, *parsedGuest);
    for (const std::string_view name : CoopGuestOwnSections) {
      if (name == ProfilePartnerSection) {
        continue;
      }
      if (const auto own = parsedGuest->sections.find(name); own != parsedGuest->sections.end()) {
        host->sections.insert_or_assign(std::string{name}, own->second);
      } else if (isCardSection(name)) {
        // A save from before the cards starts with none, never with the host's.
        host->sections.erase(std::string{name});
      }
    }
  }
  host->sections.erase(std::string{CoopReturnSection});
  host->header.summary.species = guest->species;
  host->header.summary.nickname = guest->nickname;
  // The copy is the guest's to play, never to save: it names none of the host's slots, so nothing
  // in the guest's game takes a slot of the guest's disk as its own (multiplayer.md, "Saves in
  // co-op").
  host->header.summary.slot.clear();
  host->header.autosaveReasons.clear();
  return game::save::writeSaveFile(*host);
}

std::string coopSaveMode(std::string_view saveText) {
  const auto parsed = game::save::parseSaveFile(saveText);
  if (!parsed) {
    return {};
  }
  std::string_view saved = parsed->header.summary.mode;
  if (const auto section = parsed->sections.find(ModeSection); section != parsed->sections.end()) {
    if (const core::YamlNode* id = section->second.state.find(ModeIdKey);
        id != nullptr && id->isScalar()) {
      saved = id->text();
    }
  }
  return std::string{game::modes::currentModeId(saved)};
}

} // namespace dwe::app
