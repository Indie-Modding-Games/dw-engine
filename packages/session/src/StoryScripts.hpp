#pragma once

#include <CoreError.hpp>
#include <SessionStoryDialogue.hpp>
#include <SessionStoryLua.hpp>
#include <StoryAdapterPorts.hpp>
#include <StoryOrders.hpp>
#include <StoryRunner.hpp>
#include <StorySectionRules.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::script {
class ScriptVm;
} // namespace dwe::script

namespace dwe::session {

class GameSession;

// The game's script VM and what runs in it: the state's port, the story orders, the host of the
// packs' story modules, the textboxes and the runner. Built once, by the first rules read.
class StoryScripts {
public:
  StoryScripts();
  ~StoryScripts();

  // Builds the VM and publishes the story's base orders and textboxes in it. The files and the
  // state must outlive the scripts.
  core::Result<void> build(const assets::VirtualFileSystem& files, game::story::StoryState& state,
                           const StorySectionRules& story,
                           const game::story::DialogueRules& dialogue);
  // A runner for the rules' pace and flow, on these ports and the state's.
  core::Result<void> startRunner(const StorySectionRules& story, game::story::StoryFlowPorts ports);
  // Rules read again: the orders and the textboxes take them at once; a runner for another pace
  // or flow replaces the one that runs only while no script runs.
  void follow(const StorySectionRules& story, const game::story::DialogueRules& dialogue,
              game::story::StoryFlowPorts ports);
  // Binds the session's random numbers, sound and music for the tick.
  void bind(GameSession& session);
  // Whether a script runs or is about to start (the original's IS_SCRIPT_PAUSED is 0).
  [[nodiscard]] bool busy() const { return runner_.has_value() && runner_->busy(); }
  [[nodiscard]] game::story::StoryRunner* runner() { return runner_ ? &*runner_ : nullptr; }

  template <class Self>
  [[nodiscard]] auto* vm(this Self& self) {
    return self.vm_.get();
  }
  template <class Self>
  [[nodiscard]] auto* host(this Self& self) {
    return self.host_.get();
  }
  template <class Self>
  [[nodiscard]] auto* statePort(this Self& self) {
    return self.statePort_.get();
  }
  template <class Self>
  [[nodiscard]] auto* orders(this Self& self) {
    return self.orders_.get();
  }
  template <class Self>
  [[nodiscard]] auto* dialogue(this Self& self) {
    return self.dialogue_.get();
  }
  template <class Self>
  [[nodiscard]] auto& ports(this Self& self) {
    return std::forward_like<Self&>(self.ports_);
  }
  // The flow rules of the runner that runs.
  [[nodiscard]] const game::story::StoryFlowRules& flow() const { return flow_; }

private:
  // Declared in the order they are built: the runner holds the host, the host the VM's coroutines,
  // and the VM's published functions the ports and the orders.
  std::unique_ptr<script::ScriptVm> vm_;
  std::unique_ptr<StoryStateLink> statePort_;
  StorySessionPorts ports_;
  std::unique_ptr<game::story::StoryOrders> orders_;
  std::unique_ptr<StoryLuaHost> host_;
  // Before the runner, which points to it.
  std::unique_ptr<StoryDialogue> dialogue_;
  std::optional<game::story::StoryRunner> runner_;
  std::uint32_t ticksPerFrame_ = 0;
  game::story::StoryFlowRules flow_;
};

} // namespace dwe::session
