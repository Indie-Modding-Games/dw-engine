#pragma once

#include <UiBackend.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "scripting/ScriptHost.hpp"

namespace dwe::ui {

// Where the documents' messages go instead of the queue: the host's contract table, when the
// backend runs behind its C table (dwe_ui_backend_entry_rmlui). An addon's command is the host's to
// refuse.
class MessageSink {
public:
  MessageSink() = default;
  MessageSink(const MessageSink&) = delete;
  MessageSink& operator=(const MessageSink&) = delete;
  MessageSink(MessageSink&&) = delete;
  MessageSink& operator=(MessageSink&&) = delete;
  virtual ~MessageSink() = default;
  virtual SendResult command(const UiCommand& command, bool fromAddon) = 0;
  virtual bool report(const UiCommand& report) = 0;
  virtual void cue(UiCue cue) = 0;
};

// What the documents hand the game between two of its reads: the commands they send, the latest
// value of each name they report (ui.report) and the sounds they cue. Each is bounded: more is a
// script gone wrong.
class CommandQueue {
public:
  static constexpr std::size_t MaxPendingCommands = 256;
  static constexpr std::size_t MaxReportedNames = 64;

  // False when the queue is full.
  bool send(UiCommand command);
  // The same through the sink when there is one, which may refuse an addon's command.
  SendResult send(UiCommand command, bool fromAddon);
  // False when the documents report too many names.
  bool report(UiCommand command);
  [[nodiscard]] UiValue reported(std::string_view name) const;
  void cue(UiCue what);
  // From now on the messages go to the sink (none: back to the queue).
  void route(MessageSink* sink) { sink_ = sink; }
  // A sound a script names (ui.cue): "box_open", "box_close" or "confirm"; false for any other.
  bool cueNamed(std::string_view name);

  std::vector<UiCommand> takeCommands() { return std::exchange(commands_, {}); }
  std::vector<UiCue> takeCues() { return std::exchange(cues_, {}); }

private:
  std::vector<UiCommand> commands_;
  std::map<std::string, UiValue, std::less<>> reports_;
  std::vector<UiCue> cues_;
  MessageSink* sink_ = nullptr;
};

} // namespace dwe::ui
