#pragma once

#include <dwe/platform/events.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ControlHost.hpp"
#include "ControlKeys.hpp"
#include "ControlOutbox.hpp"
#include "ControlReplyFields.hpp"
#include "ControlRequest.hpp"

namespace dwe::app {

// The game's debug control channel (`dwe-game --control <socket>`,
// apps/docs/guides/remote-control.md): a tool outside the game (an MCP server, a test) sends a JSON
// request per line and gets a JSON reply per line. It reads the state as the state trace writes it,
// presses keys tick by tick, pauses the logic and advances it a number of ticks, places characters,
// starts battles, loads a save or a map and takes screenshots. For a map editor it also lists the
// packs' files again, reloads the current map from them, dumps the story's state and shows the
// map's debug overlay, polls where everyone stands (live), previews a map patch without saving it,
// writes the story's triggers and variables and reads the log's warnings. Off unless asked for; the
// game then does nothing for it.
//
// A request is {"id": <any>, "cmd": "<command>", ...}; the reply echoes the id with "ok": true and
// what was asked, or "ok": false and an "error". Replies to press, advance and screenshot come
// once the ticks ran or the picture was written. Several clients may be connected at once
// (ControlSocket): each gets the replies to its own requests only, while the held keys, the
// presses and the pause are the game's, shared by all of them.
class RemoteControl {
public:
  // Ticks an advance runs per frame at most, so the game keeps drawing while it advances.
  static constexpr int AdvanceTicksPerFrame = 4;

  // `paused`: the logic starts paused, before its first tick (--control-paused).
  explicit RemoteControl(ControlHost host, bool paused = false);

  // Handles a request line of a client; its reply, now or later, comes out of takeReplies for
  // that client.
  void receive(std::uint64_t client, std::string_view line);

  // A client left: its pending replies (press, advance and screenshot) are dropped. The ticks of
  // its presses and advances still run.
  void forget(std::uint64_t client) { outbox_.forget(client); }

  // The logic ticks to run this frame: the fixed step's when running, the advance's when paused.
  int ticksThisFrame(int stepTicks);

  // The key changes for the tick `tick` about to run: held keys and the keys of a press during its
  // ticks are down, every other key the channel pressed is up.
  void beforeTick(std::uint64_t tick, std::vector<platform::KeyChanged>& changes) {
    keys_.beforeTick(tick, changes);
  }

  // After a frame's ticks, with the ticks run so far: replies to the press and advance requests
  // that are done and to the screenshots written.
  void afterFrame(std::uint64_t ticksRun);

  [[nodiscard]] bool paused() const { return pace_.paused; }
  // While paused with an alpha (pause {alpha}): the drawing stands that fraction of a tick past
  // the last tick instead of the clock's, so that captures between two ticks (smooth motion) come
  // out the same every time.
  [[nodiscard]] std::optional<double> drawAlpha() const {
    return pace_.paused ? pace_.drawAlpha : std::nullopt;
  }
  // Paused with nothing to advance or press: the game may rest between frames.
  [[nodiscard]] bool idle() const { return pace_.paused && pace_.pending == 0; }

  std::vector<ControlReply> takeReplies() { return outbox_.take(); }

private:
  void handle(std::uint64_t client, const std::string& id, const ControlRequest& request);
  // The requests the dispatcher answers itself: false for those the host answers.
  bool handleHere(std::uint64_t client, const std::string& id, const ControlRequest& request);
  void press(std::uint64_t client, const std::string& id, const ControlRequest& request);
  void advance(std::uint64_t client, const std::string& id, const ControlRequest& request);

  ControlHost host_;
  ControlPace pace_;
  ControlKeys keys_;
  ControlOutbox outbox_;
};

} // namespace dwe::app
