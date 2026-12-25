// The stream effects (apps/docs/modules/apps/game.md, «Stream effects»).

#include <ScriptVm.hpp>
#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "GamePackUi.hpp"
#include "stream/StreamDirector.hpp"
#include "stream/StreamEffects.hpp"
#include "stream/StreamInbox.hpp"

namespace dwe::app::stream {
namespace {

constexpr std::string_view Catalog = R"(vote_seconds: 10
choices: 2
effects:
  - id: cheer
    name: "Cheer up"
    lines: ['partner_set("happiness 100")']
    cooldown: 30
    donation: 5
  - id: nap
    lines: ['sleep("")']
  - id: clock
    lines: ['clock_speed("4")']
    undo: ['clock_speed("1")']
    seconds: 20
)";

StreamCatalog catalog() {
  auto parsed = parseStreamCatalog(Catalog);
  REQUIRE(parsed);
  return *parsed;
}

} // namespace

TEST_CASE("the effects list reads, and an effect may only run care and partner commands") {
  const StreamCatalog read = catalog();
  CHECK(read.voteSeconds == 10);
  CHECK(read.choices == 2);
  REQUIRE(read.effects.size() == 3);
  CHECK(read.find("cheer")->name == "Cheer up");
  CHECK(read.find("nap")->name == "nap");
  CHECK(read.find("clock")->undo == std::vector<std::string>{"clock_speed(\"1\")"});
  CHECK(streamLineAllowed("partner_set(\"happiness 100\")"));
  CHECK_FALSE(streamLineAllowed("warp(\"1 2\")"));
  CHECK_FALSE(streamLineAllowed("sleep(\"\") os.exit()"));
  CHECK_FALSE(streamLineAllowed("sleep(\"\\\") os.exit(\")"));
  CHECK_FALSE(parseStreamCatalog("effects:\n  - id: bad\n    lines: ['warp(\"1\")']\n"));
  CHECK_FALSE(parseStreamCatalog("effects:\n  - id: a\n    lines: []\n  - id: a\n    lines: []\n"));
}

TEST_CASE("the shipped effects list reads") {
  std::ifstream in{std::filesystem::path{DWE_SCHEMA_DIR} / ".." / "packs" / "game" / "stream" /
                   "effects.yaml"};
  REQUIRE(in);
  std::stringstream text;
  text << in.rdbuf();
  const auto read = parseStreamCatalog(text.str());
  REQUIRE(read);
  CHECK(read->effects.size() >= 3);
}

TEST_CASE("the inbox lines say a vote, a donation or a trigger, and anything else is skipped") {
  const auto vote = parseStreamLine("vote ana 2\r");
  REQUIRE(vote);
  CHECK(std::get<StreamVote>(*vote).choice == "2");
  const auto donation = parseStreamLine("donate bo 7.5 cheer");
  REQUIRE(donation);
  CHECK(std::get<StreamDonation>(*donation).amount == doctest::Approx(7.5));
  CHECK(std::get<StreamDonation>(*donation).effect == "cheer");
  CHECK(std::get<StreamTrigger>(*parseStreamLine("trigger cy nap")).effect == "nap");
  CHECK_FALSE(parseStreamLine("donate bo lots"));
  CHECK_FALSE(parseStreamLine("donate bo -3"));
  CHECK_FALSE(parseStreamLine("hello there"));
  CHECK_FALSE(parseStreamLine("vote"));
  const auto name = parseStreamLine("vote a|very_long_name_that_goes_past_the_limit 1");
  REQUIRE(name);
  CHECK(std::get<StreamVote>(*name).viewer.size() <= 24);
  CHECK(std::get<StreamVote>(*name).viewer.find('|') == std::string::npos);
}

TEST_CASE("a vote counts one voice per viewer and fires the most voted effect when it ends") {
  StreamRound round{catalog()};
  REQUIRE(round.choices() == std::vector<std::string>{"cheer", "nap"});
  const std::vector<StreamEvent> votes{
      StreamVote{.viewer = "a", .choice = "2"}, StreamVote{.viewer = "a", .choice = "1"},
      StreamVote{.viewer = "b", .choice = "nap"}, StreamVote{.viewer = "c", .choice = "9"}};
  CHECK(round.update(1.0, votes).empty());
  CHECK(round.tallies() == std::vector<int>{0, 2});
  const auto fired = round.update(9.5, {});
  REQUIRE(fired.size() == 1);
  CHECK(fired.front().effect == "nap");
  CHECK(fired.front().reason == "vote");
  CHECK(round.secondsLeft() == doctest::Approx(10.0));
  CHECK(round.tallies() == std::vector<int>{0, 0});
}

TEST_CASE("a donation fires its effect when it is enough, then the effect cools down") {
  StreamRound round{catalog()};
  const std::vector<StreamEvent> small{
      StreamDonation{.viewer = "a", .amount = 2.0, .effect = "cheer"}};
  CHECK(round.update(0.1, small).empty());
  const std::vector<StreamEvent> enough{
      StreamDonation{.viewer = "b", .amount = 5.0, .effect = "cheer"}};
  const auto fired = round.update(0.1, enough);
  REQUIRE(fired.size() == 1);
  CHECK(fired.front().viewer == "b");
  CHECK(round.update(0.1, enough).empty());
  CHECK(round.donations().size() == 3);
  const std::vector<StreamEvent> noDonation{
      StreamDonation{.viewer = "c", .amount = 99.0, .effect = "nap"}};
  CHECK(round.update(0.1, noDonation).empty());
  round.update(31.0, {});
  CHECK(round.update(0.1, enough).size() == 1);
  CHECK(round.update(0.1, std::vector<StreamEvent>{StreamTrigger{.viewer = "d", .effect = "nap"}})
            .size() == 1);
}

TEST_CASE("the inbox reads only lines added after it opened, and again after it was emptied") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "inbox.txt";
  std::ofstream{file} << "vote old 1\n";
  StreamInbox inbox{file};
  CHECK(inbox.poll().empty());
  std::ofstream{file, std::ios::app} << "vote ana 1\nvote bo";
  CHECK(inbox.poll().size() == 1);
  std::ofstream{file, std::ios::app} << " 2\n";
  CHECK(inbox.poll().size() == 1);
  std::ofstream{file, std::ios::trunc} << "trigger cy nap\n";
  const auto events = inbox.poll();
  REQUIRE(events.size() == 1);
  CHECK(std::holds_alternative<StreamTrigger>(events.front()));
}

TEST_CASE("a vote and a running effect wait while a menu holds them, and its votes count once") {
  const test_support::TempFolder folder;
  const test::GamePackUi game{
      "en",
      [](assets::MemoryFileSystem& memory) {
        memory.addFile("packs/tests/pack.yaml",
                       "id: tests\nversion: 0.1.0\nlayer: base\npriority: 2\n");
        memory.addFile("packs/tests/stream/effects.yaml", std::string{Catalog});
      },
      "packs/tests"};
  game.load(StreamNoticeDocument, "ui/stream_notice/document");
  auto scripts = script::ScriptVm::create();
  REQUIRE(scripts);
  std::vector<std::string> speeds;
  (*scripts)->bindCommand("clock_speed",
                          [&speeds](std::string_view speed) { speeds.emplace_back(speed); });
  StreamDirector director{folder.path()};
  const auto pass = [&](double seconds, bool held) {
    director.update({.ui = *game.ui,
                     .scripts = **scripts,
                     .files = *game.files,
                     .enabled = true,
                     .playing = true,
                     .held = held,
                     .seconds = seconds});
  };
  const auto add = [&folder](std::string_view lines) {
    std::ofstream{folder.path() / StreamInboxFile, std::ios::app} << lines;
  };
  const auto secondsLeft = [&game] { return game.ui->setting(StreamSecondsSetting); };
  const auto tallies = [&game] { return game.ui->setting(StreamTalliesSetting); };

  pass(0.0, false);
  add("trigger dee clock\nvote ana 1\n");
  pass(4.0, false);
  REQUIRE(speeds == std::vector<std::string>{"4"});
  REQUIRE(secondsLeft() == ui::UiValue{6.0});
  CHECK(game.ui->isVisible(StreamNoticeDocument));

  add("vote bo 1\nvote cy 2\n");
  for (int second = 0; second < 60; ++second) {
    pass(1.0, true);
  }
  CHECK_FALSE(game.ui->isVisible(StreamNoticeDocument));
  CHECK(speeds.size() == 1);

  pass(0.0, false);
  CHECK(game.ui->isVisible(StreamNoticeDocument));
  CHECK(secondsLeft() == ui::UiValue{6.0});
  CHECK(tallies() == ui::UiValue{std::string{"2|1"}});
  pass(1.0, false);
  CHECK(tallies() == ui::UiValue{std::string{"2|1"}});
  CHECK(secondsLeft() == ui::UiValue{5.0});
  pass(14.0, false);
  CHECK(speeds.size() == 1);
  pass(2.0, false);
  CHECK(speeds == std::vector<std::string>{"4", "1"});
}

TEST_CASE("the overlay's state escapes viewer names") {
  StreamRound round{catalog()};
  const std::string json = overlayJson(round, "Cheer up (a\"b)");
  CHECK(json.find(R"json("fired":"Cheer up (a\"b)")json") != std::string::npos);
  CHECK(json.find(R"("name":"Cheer up")") != std::string::npos);
  CHECK(overlayText(round, "").starts_with("Vote (10 s)"));
  CHECK(overlayPage().find("overlay.json") != std::string_view::npos);
}

} // namespace dwe::app::stream
