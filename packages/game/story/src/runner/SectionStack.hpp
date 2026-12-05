#pragma once

#include <CoreError.hpp>
#include <SectionHost.hpp>

#include <cstdint>
#include <vector>

namespace dwe::game::story {

// Guards against runaway scripts, not rules of the original: the engine's limits, far above what
// the disc needs. How deep in subroutine calls, counted over the sections waiting under jumps, a
// jump to another script may be. The original's script stack holds 8 frames (script_interp.c:
// pushScriptStack); that is a limit of its memory, not of the game.
inline constexpr std::uint64_t MaxLinkDepth = 256;
// How many times one frame may resume sections. The original has no limit: this only stops a
// section that never waits from hanging the game.
inline constexpr std::uint32_t MaxResumesPerFrame = 1024;

// A running section with where it stands in its code (SectionHost::lines).
struct RunningSectionLines {
  SectionRef ref;
  std::vector<std::int32_t> lines;
};

} // namespace dwe::game::story

namespace dwe::game::story::runner {

// The sections of the running script, the one on top running and the ones under it waiting for
// the sections they jumped to (script_interp.c: the script stack's subroutine frames).
class SectionStack {
public:
  // The host must outlive the stack.
  explicit SectionStack(SectionHost& host) : host_{&host} {}

  // Gets `section` ready on the host without pushing it.
  [[nodiscard]] core::Result<SectionHandle> start(SectionRef section) const {
    return host_->start(section);
  }
  void push(SectionRef section, SectionHandle handle);
  // Starts and pushes `section`; logs an error and pushes nothing when the host lacks it.
  bool open(SectionRef section);
  // Runs the top section until it waits or leaves.
  SectionStep resume(ResumeValue value);
  [[nodiscard]] SectionRef top() const;
  [[nodiscard]] bool empty() const { return sections_.empty(); }
  // jump_to_file: the jumping section waits under the target, or gives it its place for a tail
  // jump; why it failed otherwise.
  core::Result<void> jump(const FileJump& jump);
  // jump_return: the top section leaves and the one under it goes on; why it failed otherwise.
  core::Result<void> returnFromTop();
  void closeAll();
  // The sections now running, the first one requested first.
  [[nodiscard]] std::vector<SectionRef> running() const;
  // The same, each with where it stands in its code.
  [[nodiscard]] std::vector<RunningSectionLines> lines() const;

private:
  struct RunningSection {
    SectionRef ref;
    SectionHandle handle = 0;
    // The subroutine calls it waits in, under a section it jumped to.
    std::uint32_t linkDepth = 0;
  };

  [[nodiscard]] std::uint64_t heldLinkDepth() const;

  SectionHost* host_;
  std::vector<RunningSection> sections_;
};

} // namespace dwe::game::story::runner
