#pragma once

#include <DweUiBackend.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui_backend {

// One thing that passed between a host and a backend.
enum class StepKind : std::uint8_t {
  Look,
  Tick,
  Setting,
  Event,
  Update,
  ScreenOpen,
  ScreenClose,
  MenuScreen,
  MenuShut,
  Command,
  Report,
  Cue,
  Minimap,
  Markers,
  MinimapMarks,
  Image,
  Split,
  Skin,
  Addon,
};

// An argument of a screen or a field of an event, with its text kept.
struct StepField {
  dwe_ui_key key{};
  OwnedValue value{};
};

struct Step {
  StepKind kind = StepKind::Update;
  dwe_ui_key key{};
  OwnedValue value{};
  // A screen, a cue, a count or a flag, as the kind says; a screen's value says whether it is
  // modal.
  std::uint32_t number = 0;
  std::string text{};
  // What a screen was opened with, or an event's table.
  std::vector<StepField> fields{};
};

// A command, report or cue a test queued, sent to the host on the next update.
struct Outgoing {
  StepKind kind = StepKind::Command;
  dwe_ui_key key{};
  OwnedValue value{};
  bool fromAddon = false;
  std::uint32_t cue = 0;
};

// What a recording keeps.
struct Recorded {
  std::vector<Step> log;
  std::map<std::uint64_t, OwnedValue> settings;
  std::vector<Outgoing> outgoing;
  std::set<std::uint32_t> open;
  std::set<std::uint32_t> modal;
  std::uint32_t updates = 0;
};

// A backend that draws nothing and keeps what the host does to it: the settings it pulls on each
// settings_changed, the screens and looks it is given, the events fired at it. The commands,
// reports and cues queued on it reach the host on the next update, so a test drives "setting in,
// command out" through the real C table with no documents.
class RecordingBackend {
public:
  explicit RecordingBackend(const dwe_ui_host& host) : host_{&host} {}

  // The C table, also what dwe_ui_backend_entry_recording hands out.
  [[nodiscard]] static const dwe_ui_backend_api& api();
  // The recording behind a backend the table made.
  [[nodiscard]] static RecordingBackend& of(dwe_ui_backend* backend);

  // Everything in the order it happened.
  [[nodiscard]] const std::vector<Step>& log() const { return recorded_.log; }
  // The host's side of the log: what replay can run again on another backend.
  [[nodiscard]] std::vector<Step> scenario() const;
  // The value a setting had when the host last said it changed; none before that.
  [[nodiscard]] const OwnedValue* setting(const dwe_ui_key& key) const;
  [[nodiscard]] bool screenOpen(std::uint32_t screen) const {
    return recorded_.open.contains(screen);
  }
  [[nodiscard]] std::uint32_t updates() const { return recorded_.updates; }

  void queueCommand(const dwe_ui_key& key, const OwnedValue& value, bool fromAddon = false);
  void queueReport(const dwe_ui_key& key, const OwnedValue& value);
  void queueCue(std::uint32_t cue);
  // Its scripts (dwe_ui_dev_api::eval), by contract names: "command" queues the command `name`
  // with the text `argument`, "echo" with the value the setting `argument` had when last pulled,
  // "report" queues the report `name`. The reason when it cannot; empty when queued.
  [[nodiscard]] std::string script(std::string_view name, std::string_view action,
                                   std::string_view argument);

  // What the C table's calls do.
  void settingsChanged(std::span<const dwe_ui_key> keys);
  void update();
  void openScreen(std::uint32_t screen, bool modal, std::vector<StepField> arguments);
  void closeScreen(std::uint32_t screen);
  [[nodiscard]] bool modal() const { return !recorded_.modal.empty(); }
  void record(Step step) { recorded_.log.push_back(std::move(step)); }

private:
  const dwe_ui_host* host_;
  Recorded recorded_;
};

// How a replay publishes a setting's new value before it tells the backend: the host's store.
using Publish = std::function<void(const dwe_ui_key& key, const OwnedValue& value)>;

// Runs the host's side of a scenario (settings, screens, events, ticks and updates) on any backend.
// What the backend answers reaches its host as usual.
void replay(const dwe_ui_backend_api& api, dwe_ui_backend* backend, std::span<const Step> scenario,
            const Publish& publish);

} // namespace dwe::ui_backend

extern "C" {
// The recording backend's static entry point (dwe_ui_backend.h).
int dwe_ui_backend_entry_recording(std::uint32_t host_abi, const dwe_ui_host* host,
                                   const dwe_ui_backend_api** out, char* error,
                                   std::uint32_t error_cap);
}
