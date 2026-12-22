#include <RecordingBackend.hpp>

#include <doctest/doctest.h>

#include <array>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui_backend {
namespace {

// A host with only the contract table: the settings it publishes and what it was sent.
struct ScriptedHost {
  std::map<std::uint64_t, OwnedValue> settings;
  std::vector<std::pair<dwe_ui_key, OwnedValue>> commands;
  std::vector<std::uint32_t> cues;
  dwe_ui_host_contract game{};
  dwe_ui_host host{};

  ScriptedHost() {
    game = {
        .size = sizeof(dwe_ui_host_contract),
        .setting =
            [](void* user, dwe_ui_key key, dwe_ui_value* out) {
              const auto& self = *static_cast<ScriptedHost*>(user);
              const auto found = self.settings.find(keyBits(key));
              if (found == self.settings.end()) {
                return 0;
              }
              *out = found->second.get();
              return 1;
            },
        .command =
            [](void* user, dwe_ui_key key, const dwe_ui_value* value, int /*addon*/) {
              static_cast<ScriptedHost*>(user)->commands.emplace_back(key, OwnedValue{*value});
              return 1;
            },
        .report = [](void* /*user*/, dwe_ui_key /*key*/,
                     const dwe_ui_value* /*value*/) { return 1; },
        .query = nullptr,
        .action = nullptr,
        .cue = [](void* user,
                  std::uint32_t cue) { static_cast<ScriptedHost*>(user)->cues.push_back(cue); }};
    host.size = sizeof(dwe_ui_host);
    host.abi = Abi;
    host.user = this;
    host.game = &game;
  }
  ScriptedHost(const ScriptedHost&) = delete;
  ScriptedHost& operator=(const ScriptedHost&) = delete;
  ScriptedHost(ScriptedHost&&) = delete;
  ScriptedHost& operator=(ScriptedHost&&) = delete;
  ~ScriptedHost() = default;

  void publish(const dwe_ui_key& key, const OwnedValue& value) {
    settings.insert_or_assign(keyBits(key), value);
  }
};

Instance recordingOn(const ScriptedHost& scripted) {
  const dwe_ui_create config{.size = sizeof(dwe_ui_create),
                             .width = 320,
                             .height = 240,
                             .scale = 1.0F,
                             .flags = DWE_UI_CREATE_HEADLESS,
                             .pack_folder = nullptr,
                             .pack_folder_len = 0,
                             .limits = {}};
  auto made = Instance::create(dwe_ui_backend_entry_recording, scripted.host, config);
  REQUIRE_MESSAGE(made.has_value(), made.error());
  return std::move(*made);
}

constexpr dwe_ui_key Medal{.entry = 12, .index = {3, 0, 0}};
constexpr dwe_ui_key Sleep{.entry = 40, .index = {0, 0, 0}};

TEST_CASE("the recording backend pulls a changed setting through the host's contract table") {
  ScriptedHost scripted;
  const Instance backend = recordingOn(scripted);
  RecordingBackend& recording = RecordingBackend::of(backend.get());
  CHECK(recording.setting(Medal) == nullptr);
  scripted.publish(Medal, OwnedValue{textValue("gold")});
  backend.frame().settings_changed(backend.get(), &Medal, 1);
  REQUIRE(recording.setting(Medal) != nullptr);
  CHECK(textOf(recording.setting(Medal)->get()) == "gold");
}

TEST_CASE("the commands and cues queued on it reach the host on the next update, in order") {
  ScriptedHost scripted;
  const Instance backend = recordingOn(scripted);
  RecordingBackend& recording = RecordingBackend::of(backend.get());
  recording.queueCommand(Sleep, OwnedValue{boolValue(true)});
  recording.queueCue(DWE_UI_CUE_CONFIRM);
  recording.queueCommand(Medal, OwnedValue{numberValue(4.0)});
  CHECK(scripted.commands.empty());
  backend.frame().update(backend.get(), 0.0);
  REQUIRE(scripted.commands.size() == 2);
  CHECK(scripted.commands[0].first == Sleep);
  CHECK(scripted.commands[1].second == OwnedValue{numberValue(4.0)});
  CHECK(scripted.cues == std::vector<std::uint32_t>{DWE_UI_CUE_CONFIRM});
  backend.frame().update(backend.get(), 0.0);
  CHECK(scripted.commands.size() == 2);
  CHECK(recording.updates() == 2);
}

TEST_CASE("a recorded session replays on another backend with the same settings and screens") {
  ScriptedHost first;
  const Instance recorded = recordingOn(first);
  first.publish(Medal, OwnedValue{intValue(3)});
  recorded.frame().settings_changed(recorded.get(), &Medal, 1);
  CHECK(recorded.screens().open(recorded.get(), 5, 1, nullptr, 0) == 1);
  CHECK(recorded.frame().has_modal(recorded.get()) == 1);
  recorded.frame().update(recorded.get(), 0.0);
  const std::vector<Step> scenario = RecordingBackend::of(recorded.get()).scenario();
  CHECK(scenario.size() == 3);

  ScriptedHost second;
  const Instance again = recordingOn(second);
  replay(again.api(), again.get(), scenario,
         [&second](const dwe_ui_key& key, const OwnedValue& value) { second.publish(key, value); });
  const RecordingBackend& replayed = RecordingBackend::of(again.get());
  REQUIRE(replayed.setting(Medal) != nullptr);
  CHECK(*replayed.setting(Medal) == OwnedValue{intValue(3)});
  CHECK(replayed.screenOpen(5));
  CHECK(replayed.updates() == 1);
}

TEST_CASE("its scripts queue commands by contract name, echoing a setting it pulled") {
  constexpr std::array<dwe_ui_entry_desc, 2> Entries{{
      {.entry = 12,
       .kind = DWE_UI_K_SETTING,
       .value_kind = DWE_UI_V_STR,
       .index_count = 0,
       .rate = DWE_UI_RATE_CHANGE,
       .index_max = {0, 0, 0},
       .screen = 0,
       .tiers = DWE_UI_TIER_T1,
       .name = "bird.speaker"},
      {.entry = 40,
       .kind = DWE_UI_K_COMMAND,
       .value_kind = DWE_UI_V_STR,
       .index_count = 0,
       .rate = DWE_UI_RATE_DEMAND,
       .index_max = {0, 0, 0},
       .screen = 0,
       .tiers = DWE_UI_TIER_T1,
       .name = "bird_action"},
  }};
  const dwe_ui_contract contract{.size = sizeof(dwe_ui_contract),
                                 .hash = 1,
                                 .entry_count = Entries.size(),
                                 .entries = Entries.data(),
                                 .screen_count = 0,
                                 .screens = nullptr,
                                 .id_set_count = 0,
                                 .id_sets = nullptr,
                                 .entry_sets_count = 0,
                                 .entry_sets = nullptr};
  ScriptedHost scripted;
  scripted.host.contract = &contract;
  const Instance backend = recordingOn(scripted);
  const dwe_ui_key speaker{.entry = 12, .index = {0, 0, 0}};
  scripted.publish(speaker, OwnedValue{textValue("carrier")});
  backend.frame().settings_changed(backend.get(), &speaker, 1);
  const dwe_ui_dev_api& dev = *backend.api().dev;
  std::array<char, 128> error{};
  CHECK(dev.eval(backend.get(), "bird_action", "echo", "bird.speaker", error.data(), 128) == 1);
  CHECK(dev.eval(backend.get(), "bird_action", "command", "east", error.data(), 128) == 1);
  CHECK(dev.eval(backend.get(), "no_such", "command", "east", error.data(), 128) == 0);
  CHECK(std::string_view{error.data()} == "the contract has no command no_such");
  backend.frame().update(backend.get(), 0.0);
  REQUIRE(scripted.commands.size() == 2);
  CHECK(scripted.commands[0].second == OwnedValue{textValue("carrier")});
  CHECK(scripted.commands[1].second == OwnedValue{textValue("east")});
}

TEST_CASE("the recording backend needs the host's contract table") {
  dwe_ui_host bare{};
  bare.abi = Abi;
  const dwe_ui_create config{};
  const auto made = Instance::create(dwe_ui_backend_entry_recording, bare, config);
  REQUIRE_FALSE(made.has_value());
  CHECK(made.error().find("contract table") != std::string::npos);
  dwe_ui_host later{};
  later.abi = abiOf(2, 0);
  CHECK_FALSE(Instance::create(dwe_ui_backend_entry_recording, later, config).has_value());
}

} // namespace
} // namespace dwe::ui_backend
