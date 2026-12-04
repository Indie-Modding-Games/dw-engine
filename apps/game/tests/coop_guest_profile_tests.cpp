#include <dwe/game/partner/state_yaml.hpp>
#include <dwe/game/save/save_file.hpp>
#include <dwe/game/story/story_state_yaml.hpp>
#include <dwe/session/story_adapter.hpp>

#include <doctest/doctest.h>

#include "coop/lobby/CoopGuestProfile.hpp"

using namespace dwe;

namespace {
std::string guestSave(std::int32_t partnerVersion = game::partner::PartnerStateVersion) {
  game::partner::PartnerState partner;
  partner.species = "guest_species";
  partner.stats.currentHp = 987;
  core::YamlNode partnerState = game::partner::toYaml(partner);
  if (partnerVersion == 1) {
    const core::YamlNode* backup = partnerState.find("virus_backup");
    if (backup == nullptr)
      return {};
    const core::YamlNode* stats = backup->find("stats");
    if (stats == nullptr)
      return {};
    partnerState.set("virus_backup", *stats);
    partnerState.set("version", core::YamlNode::scalar("1"));
  }
  game::save::SaveFile file;
  file.header.summary.tamer = "Guest";
  file.header.summary.nickname = "Guest pal";
  file.header.summary.map = "guest_map_must_not_be_applied";
  file.sections.emplace("partner", game::save::SavedSection{.version = partnerVersion,
                                                            .state = std::move(partnerState)});
  file.sections.emplace(
      "field", game::save::SavedSection{.version = 999, .state = core::YamlNode::mapping()});
  const auto text = game::save::writeSaveFile(file);
  REQUIRE(text);
  return *text;
}
} // namespace

TEST_CASE("cooperative guest profile extracts only partner identity and current state") {
  const auto profile = app::extractCoopGuestPartnerProfile(guestSave());
  REQUIRE(profile);
  CHECK(profile->species == "guest_species");
  CHECK(profile->nickname == "Guest pal");
  CHECK(profile->state.stats.currentHp == 987);
}

TEST_CASE("cooperative guest profile migrates partner but ignores guest world progress") {
  const auto profile = app::extractCoopGuestPartnerProfile(guestSave(1));
  REQUIRE(profile);
  CHECK(profile->species == "guest_species");
  CHECK(profile->state.stats.currentHp == 987);
}

TEST_CASE("cooperative guest session keeps the host world and imports only the guest partner") {
  game::save::SaveFile host;
  host.header.summary.tamer = "Host";
  host.header.summary.species = "host_species";
  host.header.summary.nickname = "Host pal";
  host.header.summary.map = "host_map";
  host.sections.emplace("partner", game::save::SavedSection{.state = game::partner::toYaml(
                                                                game::partner::PartnerState{})});
  host.sections.emplace("story", game::save::SavedSection{
                                     .version = 4, .state = core::YamlNode::scalar("host_story")});
  const auto hostText = game::save::writeSaveFile(host);
  REQUIRE(hostText);

  const auto merged = app::hostWorldWithGuestPartner(*hostText, guestSave());
  REQUIRE(merged);
  const auto loaded = game::save::parseSaveFile(*merged);
  REQUIRE(loaded);
  CHECK(loaded->header.summary.map == "host_map");
  CHECK(loaded->header.summary.tamer == "Guest");
  CHECK(loaded->header.summary.species == "guest_species");
  CHECK(loaded->header.summary.nickname == "Guest pal");
  REQUIRE(loaded->sections.contains("story"));
  CHECK(loaded->sections.at("story").state == core::YamlNode::scalar("host_story"));
  REQUIRE(loaded->sections.contains("partner"));
  const auto partner = game::partner::fromYaml(loaded->sections.at("partner").state);
  REQUIRE(partner);
  CHECK(partner->species == "guest_species");
  CHECK(partner->stats.currentHp == 987);
}

TEST_CASE("a co-op guest's player page shows its own tamer, play time, record, medals and items") {
  const auto storySection = [](std::initializer_list<std::int32_t> set) {
    game::story::StoryState story;
    for (const std::int32_t trigger : set) {
      REQUIRE(story.setTrigger(trigger, true));
    }
    return game::save::SavedSection{.version = game::story::StoryStateVersion,
                                    .state = game::story::toYaml(story)};
  };
  const auto tamerSection = [](std::string_view level) {
    core::YamlNode tamer = core::YamlNode::mapping();
    tamer.set("level", core::YamlNode::scalar(std::string{level}));
    return game::save::SavedSection{.version = 1, .state = std::move(tamer)};
  };
  constexpr std::int32_t SharedTrigger = 10;
  game::save::SaveFile host;
  host.header.summary.tamer = "Host";
  host.header.playSeconds = 5000;
  host.sections.emplace("partner", game::save::SavedSection{.state = game::partner::toYaml(
                                                                game::partner::PartnerState{})});
  host.sections.emplace("tamer", tamerSection("7"));
  host.sections.emplace("story", storySection({SharedTrigger, session::FirstMedalTrigger,
                                               session::FirstPlayerItemTrigger + 1,
                                               session::FirstRaisedTrigger + 2}));
  const auto hostText = game::save::writeSaveFile(host);
  REQUIRE(hostText);
  auto guest = game::save::parseSaveFile(guestSave());
  REQUIRE(guest);
  guest->header.playSeconds = 75;
  guest->sections.insert_or_assign("tamer", tamerSection("1"));
  guest->sections.insert_or_assign(
      "story", storySection({session::FirstMedalTrigger + 3, session::FirstRaisedTrigger + 5}));
  const auto guestText = game::save::writeSaveFile(*guest);
  REQUIRE(guestText);

  const auto merged = app::hostWorldWithGuestPartner(*hostText, *guestText);
  REQUIRE(merged);
  const auto loaded = game::save::parseSaveFile(*merged);
  REQUIRE(loaded);
  CHECK(loaded->header.summary.tamer == "Guest");
  CHECK(loaded->header.playSeconds == 75);
  REQUIRE(loaded->sections.contains("tamer"));
  CHECK(loaded->sections.at("tamer").state == tamerSection("1").state);
  REQUIRE(loaded->sections.contains("story"));
  const auto story = game::story::fromYaml(loaded->sections.at("story").state);
  REQUIRE(story);
  CHECK(story->trigger(SharedTrigger).value_or(false));
  CHECK_FALSE(story->trigger(session::FirstMedalTrigger).value_or(true));
  CHECK(story->trigger(session::FirstMedalTrigger + 3).value_or(false));
  CHECK_FALSE(story->trigger(session::FirstPlayerItemTrigger + 1).value_or(true));
  CHECK_FALSE(story->trigger(session::FirstRaisedTrigger + 2).value_or(true));
  CHECK(story->trigger(session::FirstRaisedTrigger + 5).value_or(false));
}

TEST_CASE("a co-op guest's copy of the host world names no save slot to write to") {
  // The host's save names the host's own slot; the guest's copy must not carry it over, or the
  // guest's game would take the slot of the same number on the guest's disk as its own
  // (GameSession::homeSlot: the quick save and the autosave write there).
  game::save::SaveFile host;
  host.header.summary.slot = "slot_02";
  host.header.summary.map = "host_map";
  host.header.autosaveReasons = {"map_change"};
  host.sections.emplace("partner", game::save::SavedSection{.state = game::partner::toYaml(
                                                                game::partner::PartnerState{})});
  const auto hostText = game::save::writeSaveFile(host);
  REQUIRE(hostText);

  const auto merged = app::hostWorldWithGuestPartner(*hostText, guestSave());
  REQUIRE(merged);
  const auto loaded = game::save::parseSaveFile(*merged);
  REQUIRE(loaded);
  CHECK(loaded->header.summary.slot.empty());
  CHECK(loaded->header.autosaveReasons.empty());
  CHECK(loaded->header.summary.map == "host_map");
}

TEST_CASE("cooperative guest profile rejects missing partner and oversized transfer") {
  CHECK_FALSE(app::extractCoopGuestPartnerProfile(""));
  CHECK_FALSE(app::extractCoopGuestPartnerProfile(std::string(128U * 1024U + 1U, 'x')));
}

TEST_CASE("cooperative guest session fights with the guest partner's own moves") {
  game::save::SaveFile host;
  host.sections.emplace("partner", game::save::SavedSection{.state = game::partner::toYaml(
                                                                game::partner::PartnerState{})});
  host.sections.emplace("moves", game::save::SavedSection{
                                     .version = 1, .state = core::YamlNode::scalar("host_moves")});
  const auto hostText = game::save::writeSaveFile(host);
  REQUIRE(hostText);
  auto guest = game::save::parseSaveFile(guestSave());
  REQUIRE(guest);
  guest->sections.insert_or_assign(
      "moves",
      game::save::SavedSection{.version = 1, .state = core::YamlNode::scalar("guest_moves")});
  const auto guestText = game::save::writeSaveFile(*guest);
  REQUIRE(guestText);

  const auto merged = app::hostWorldWithGuestPartner(*hostText, *guestText);
  REQUIRE(merged);
  const auto loaded = game::save::parseSaveFile(*merged);
  REQUIRE(loaded);
  REQUIRE(loaded->sections.contains("moves"));
  CHECK(loaded->sections.at("moves").state == core::YamlNode::scalar("guest_moves"));
}

TEST_CASE("co-op reads the game variant a save plays, a save from before the variants as Folder "
          "Mode") {
  game::save::SaveFile file;
  auto text = game::save::writeSaveFile(file);
  REQUIRE(text);
  CHECK(app::coopSaveMode(*text) == "folder");
  file.header.summary.mode = "classic";
  text = game::save::writeSaveFile(file);
  REQUIRE(text);
  CHECK(app::coopSaveMode(*text) == "classic");
  core::YamlNode mode = core::YamlNode::mapping();
  mode.set("id", core::YamlNode::scalar("original"));
  file.sections.emplace("mode", game::save::SavedSection{.version = 1, .state = std::move(mode)});
  text = game::save::writeSaveFile(file);
  REQUIRE(text);
  CHECK(app::coopSaveMode(*text) == "folder");
  CHECK(app::coopSaveMode("not a save").empty());
  CHECK(app::coopSaveMode(guestSave()) == "folder");
}
