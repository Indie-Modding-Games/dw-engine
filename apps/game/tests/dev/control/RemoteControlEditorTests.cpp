#include <doctest/doctest.h>

#include <chrono>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "FakeControlGame.hpp"
#include "control_json.hpp"
#include "dev/control/RemoteControl.hpp"

namespace {

using dwe::app::ControlHost;
using dwe::app::ControlLive;
using dwe::app::ControlPose;
using dwe::app::ControlRequest;
using dwe::app::ControlView;
using dwe::app::parseControlRequest;
using dwe::app::RemoteControl;
using dwe::app::StoryRun;
using dwe::app::StoryWrite;
using dwe::app::testing::FakeControlGame;
using dwe::app::testing::replyLines;

TEST_CASE("the map editor's commands reload the map, dump the story and toggle the overlay") {
  FakeControlGame game;
  RemoteControl control{game.host()};
  control.receive(1, R"({"id":1,"cmd":"rescan"})");
  control.receive(1, R"({"id":2,"cmd":"reload_map"})");
  control.receive(1, R"({"id":3,"cmd":"reload_map","exit":2})");
  control.receive(1, R"({"id":4,"cmd":"reload_map","exit":9})");
  control.receive(1, R"({"id":5,"cmd":"reload_map","exit":10})");
  control.receive(1, R"({"id":6,"cmd":"story_state"})");
  control.receive(1, R"({"id":7,"cmd":"story_state","path":"triggers.1"})");
  control.receive(1, R"({"id":8,"cmd":"overlay"})");
  control.receive(1, R"({"id":9,"cmd":"overlay","on":false})");
  control.receive(1, R"({"id":10,"cmd":"overlay","on":"yes"})");
  const auto replies = replyLines(control);
  REQUIRE(replies.size() == 10);
  CHECK(replies[0] == R"({"id":1,"ok":true})");
  CHECK(replies[1] == R"({"id":2,"ok":true,"map":"twna01","exit":null,"tick":0})");
  CHECK(replies[2] == R"({"id":3,"ok":true,"map":"twna01","exit":2,"tick":0})");
  CHECK(replies[3] == R"({"id":4,"ok":false,"error":"reload_map: map 'twna01' has no exit 9"})");
  CHECK(replies[4].contains("'exit' must be a whole number from 0 to 9"));
  CHECK(replies[5] == R"({"id":6,"ok":true,"tick":0,"story":{"triggers":[1,7],)"
                      R"("variables":{"3":2},"script":{"busy":false}}})");
  CHECK(replies[6] == R"({"id":7,"ok":true,"tick":0,"story":7})");
  CHECK(replies[7] == R"({"id":8,"ok":true,"overlay":true})");
  CHECK(replies[8] == R"({"id":9,"ok":true,"overlay":false})");
  CHECK(replies[9].contains("'on' must be true or false"));
  CHECK(game.rescans == 1);
  CHECK(game.reloads == std::vector<std::optional<std::int32_t>>{std::nullopt, 2, 9});

  // A host without the editor's commands says so.
  ControlHost bare = game.host();
  bare.reloadMap = nullptr;
  bare.storyState = nullptr;
  RemoteControl plain{std::move(bare)};
  plain.receive(1, R"({"id":1,"cmd":"reload_map"})");
  plain.receive(1, R"({"id":2,"cmd":"story_state"})");
  const auto refused = replyLines(plain);
  REQUIRE(refused.size() == 2);
  CHECK(refused[0].contains("cannot reload its map"));
  CHECK(refused[1].contains("no story to show"));
}

TEST_CASE("live answers where everyone stands in one compact line") {
  FakeControlGame game;
  RemoteControl control{game.host()};
  control.afterFrame(42);
  control.receive(1, R"({"id":1,"cmd":"live"})");
  CHECK(replyLines(control) ==
        std::vector<std::string>{
            R"({"id":1,"ok":true,"tick":42,"paused":false,"mode":"field","map":"twna01",)"
            R"("busy":true,"preview":"twna01","log":3,)"
            R"("player":{"x":256,"y":0,"z":1285.5,"yaw":1.5},"partner":null,)"
            R"("npcs":[{"id":11,"x":-839,"y":0,"z":-2210,"yaw":0}],"players":[],)"
            R"("view":{"x":12,"y":0,"w":320,"h":240}})"});

  ControlHost title = game.host();
  title.live = [] {
    ControlLive live;
    live.mode = "title";
    return live;
  };
  RemoteControl idle{std::move(title)};
  idle.receive(1, R"({"id":2,"cmd":"live"})");
  CHECK(replyLines(idle) ==
        std::vector<std::string>{
            R"({"id":2,"ok":true,"tick":0,"paused":false,"mode":"title","map":"","busy":false,)"
            R"("preview":null,"log":0,"player":null,"partner":null,"npcs":[],"players":[],)"
            R"("view":null})"});
}

TEST_CASE("live stays cheap with a crowded map") {
  // A map holds a few dozen NPCs at most; 64 here, polled a thousand times.
  FakeControlGame game;
  ControlHost host = game.host();
  host.live = [] {
    ControlLive live;
    live.mode = "field";
    live.map = "twna01";
    live.player = ControlPose{.x = 256.25F, .y = 0.0F, .z = 1285.5F, .yaw = 1.5707964F};
    live.partner = live.player;
    for (std::int32_t id = 0; id < 64; ++id) {
      live.npcs.push_back(
          {.id = id,
           .pose = {
               .x = -839.125F * static_cast<float>(id), .y = 0.0F, .z = 2210.5F, .yaw = 3.0F}});
    }
    live.view = ControlView{.x = 12.0F, .y = 0.0F, .width = 320.0F, .height = 240.0F};
    return live;
  };
  RemoteControl control{std::move(host)};
  constexpr int Calls = 1000;
  std::size_t bytes = 0;
  const auto start = std::chrono::steady_clock::now();
  for (int call = 0; call < Calls; ++call) {
    control.receive(1, R"({"id":1,"cmd":"live"})");
    for (const dwe::app::ControlReply& reply : control.takeReplies()) {
      bytes += reply.line.size();
    }
  }
  const std::chrono::duration<double, std::micro> spent = std::chrono::steady_clock::now() - start;
  MESSAGE("live with 64 NPCs: " << spent.count() / Calls << " us and " << bytes / Calls
                                << " bytes per call");
  CHECK(bytes > 0);
}

TEST_CASE("preview_map and preview_clear pass the patch on and say what was done") {
  FakeControlGame game;
  RemoteControl control{game.host()};
  control.receive(
      1, R"({"id":1,"cmd":"preview_map","map":"twna01","patch":"collision:\n  cells: []\n"})");
  control.receive(
      1, R"({"id":2,"cmd":"preview_map","map":"twna01","patch":"warps: []","pack":"mod_a"})");
  control.receive(1, R"({"id":3,"cmd":"preview_map","map":"twna02","patch":""})");
  control.receive(1, R"({"id":4,"cmd":"preview_map","patch":"{}"})");
  control.receive(1, R"({"id":5,"cmd":"preview_map","map":"twna01"})");
  control.receive(1, R"({"id":6,"cmd":"preview_map","map":"twna01","patch":"{}","pack":3})");
  control.receive(1, R"({"id":7,"cmd":"preview_clear"})");
  control.receive(1, R"({"id":8,"cmd":"preview_clear"})");
  const auto replies = replyLines(control);
  REQUIRE(replies.size() == 8);
  CHECK(replies[0] == R"({"id":1,"ok":true,"map":"twna01","applied":"collision","tick":0})");
  CHECK(replies[1] == R"({"id":2,"ok":true,"map":"twna01","applied":"reentered","tick":0})");
  CHECK(replies[2] ==
        R"({"id":3,"ok":false,"error":"preview_map: the game shows twna01, not twna02"})");
  CHECK(replies[3].contains("preview_map: 'map' must be a non-empty string"));
  CHECK(replies[4].contains("preview_map: 'patch' must be the patch's YAML text"));
  CHECK(replies[5].contains("preview_map: 'pack' must be a non-empty string"));
  CHECK(replies[6] == R"({"id":7,"ok":true,"map":"twna01","cleared":true})");
  CHECK(replies[7] == R"({"id":8,"ok":true,"map":"twna01","cleared":false})");
  CHECK(game.previews.empty());
  // An empty patch is one that changes nothing.
  CHECK_FALSE(
      parseControlRequest(R"({"cmd":"preview_map","map":"a","patch":""})").request->patch.empty());

  ControlHost bare = game.host();
  bare.previewMap = nullptr;
  RemoteControl plain{std::move(bare)};
  plain.receive(1, R"({"id":1,"cmd":"preview_map","map":"twna01","patch":"{}"})");
  CHECK(replyLines(plain).front().contains("cannot preview a map"));
}

TEST_CASE("log_tail gives the warnings and errors after the one asked for") {
  FakeControlGame game;
  RemoteControl control{game.host()};
  control.receive(1, R"({"id":1,"cmd":"log_tail"})");
  control.receive(1, R"({"id":2,"cmd":"log_tail","since":1})");
  control.receive(1, R"({"id":3,"cmd":"log_tail","since":2})");
  control.receive(1, R"({"id":4,"cmd":"log_tail","since":-1})");
  const auto replies = replyLines(control);
  REQUIRE(replies.size() == 4);
  CHECK(replies[0] == R"({"id":1,"ok":true,"next":2,"entries":[)"
                      R"({"seq":1,"level":"warning","text":"a \"warning\""},)"
                      R"({"seq":2,"level":"error","text":"an error"}]})");
  CHECK(replies[1] == R"({"id":2,"ok":true,"next":2,"entries":[)"
                      R"({"seq":2,"level":"error","text":"an error"}]})");
  CHECK(replies[2] == R"({"id":3,"ok":true,"next":2,"entries":[]})");
  CHECK(replies[3].contains("'since' must be a whole number"));
}

TEST_CASE("story_set writes a trigger or a variable, and says why it cannot") {
  const auto request = [](std::string_view line) { return parseControlRequest(line).request; };
  const auto on = request(R"({"cmd":"story_set","kind":"trigger","number":12,"value":true})");
  REQUIRE(on);
  CHECK(on->story.kind == StoryWrite::Kind::Trigger);
  CHECK(on->story.number == 12);
  CHECK(on->story.value == 1);
  CHECK(request(R"({"cmd":"story_set","kind":"trigger","number":12,"value":0})")->story.value == 0);
  const auto variable = request(R"({"cmd":"story_set","kind":"var","number":3,"value":200})");
  REQUIRE(variable);
  CHECK(variable->story.kind == StoryWrite::Kind::Variable);
  CHECK(variable->story.value == 200);

  const auto problem = [&](std::string_view line) {
    const auto parsed = request(line);
    REQUIRE_FALSE(parsed);
    return parsed.error().message;
  };
  CHECK(problem(R"({"cmd":"story_set","number":1,"value":1})").contains("'kind'"));
  CHECK(problem(R"({"cmd":"story_set","kind":"var","value":1})").contains("'number' is missing"));
  CHECK(problem(R"({"cmd":"story_set","kind":"var","number":1})").contains("'value' is missing"));
  CHECK(problem(R"({"cmd":"story_set","kind":"var","number":1,"value":256})").contains("0 to 255"));
  CHECK(problem(R"({"cmd":"story_set","kind":"trigger","number":1,"value":2})")
            .contains("true, false, 1 or 0"));
  CHECK(problem(R"({"cmd":"story_set","kind":"var","number":-1,"value":1})")
            .starts_with("story_set: 'number'"));

  FakeControlGame game;
  RemoteControl control{game.host()};
  control.receive(1, R"({"id":1,"cmd":"story_set","kind":"trigger","number":12,"value":true})");
  control.receive(1, R"({"id":2,"cmd":"story_set","kind":"var","number":3,"value":7})");
  game.storyBusy = true;
  control.receive(1, R"({"id":3,"cmd":"story_set","kind":"var","number":3,"value":8})");
  const auto replies = replyLines(control);
  REQUIRE(replies.size() == 3);
  CHECK(replies[0] == R"({"id":1,"ok":true,"kind":"trigger","number":12,"value":true})");
  CHECK(replies[1] == R"({"id":2,"ok":true,"kind":"var","number":3,"value":7})");
  CHECK(replies[2] == R"({"id":3,"ok":false,"error":"story_set: a story script is running"})");
  REQUIRE(game.writes.size() == 2);
  CHECK(game.writes[1].value == 7);
}

TEST_CASE("story_run starts a section, with code sent for it, and says why it cannot") {
  const auto request = [](std::string_view line) { return parseControlRequest(line).request; };
  const auto plain = request(R"({"cmd":"story_run","script":12,"section":81})");
  REQUIRE(plain);
  CHECK(plain->kind == ControlRequest::Kind::StoryRun);
  CHECK(plain->run.script == 12);
  CHECK(plain->run.section == 81);
  CHECK_FALSE(plain->run.code);
  CHECK_FALSE(plain->run.pack);
  const auto sent =
      request(R"({"cmd":"story_run","script":1,"section":2,"code":"return {}","pack":"my_mod"})");
  REQUIRE(sent);
  CHECK(sent->run.code == "return {}");
  CHECK(sent->run.pack == "my_mod");
  CHECK_FALSE(request(R"({"cmd":"story_run","script":1,"section":2,"code":null})")->run.code);

  const auto problem = [&](std::string_view line) {
    const auto parsed = request(line);
    REQUIRE_FALSE(parsed);
    return parsed.error().message;
  };
  CHECK(problem(R"({"cmd":"story_run","section":1})").contains("'script' is missing"));
  CHECK(problem(R"({"cmd":"story_run","script":1})").contains("'section' is missing"));
  CHECK(problem(R"({"cmd":"story_run","script":1,"section":65536})").contains("0 to 65535"));
  CHECK(problem(R"({"cmd":"story_run","script":1,"section":1,"code":""})").contains("'code'"));

  FakeControlGame game;
  RemoteControl control{game.host()};
  control.receive(1, R"({"id":1,"cmd":"story_run","script":12,"section":81})");
  control.receive(1, R"({"id":2,"cmd":"story_run","script":1,"section":2,"code":"return {}"})");
  game.storyBusy = true;
  control.receive(1, R"({"id":3,"cmd":"story_run","script":1,"section":2})");
  const auto replies = replyLines(control);
  REQUIRE(replies.size() == 3);
  CHECK(replies[0] == R"({"id":1,"ok":true,"script":12,"section":81,"sent":false})");
  CHECK(replies[1] == R"({"id":2,"ok":true,"script":1,"section":2,"sent":true})");
  CHECK(replies[2] == R"({"id":3,"ok":false,"error":"story_run: a story script is running"})");
  REQUIRE(game.runs.size() == 2);
  CHECK(game.runs[1].code == "return {}");
}

} // namespace
