#pragma once

#include <SectionHost.hpp>
#include <StoryPorts.hpp>

#include <cstdint>

#include "runner/StoryFlowRules.hpp"

namespace dwe::game::story::runner {

// How the running script started and whether it holds the player still (script_interp.c:
// callScriptSection, scriptPauseGame).
class PlayerHold {
public:
  // Without a port the player is never held.
  explicit PlayerHold(FieldControlPort* control) : control_{control} {}

  // A script starts at `section`, started by `source`, with the player free.
  void begin(SectionRef section, SectionSource source) {
    source_ = source;
    sectionAtStart_ = section.section;
    frozen_ = false;
  }
  [[nodiscard]] SectionSource source() const { return source_; }
  // The section the script started at: the talker's script id for a talk (SCRIPT_SECTION).
  [[nodiscard]] std::uint16_t sectionAtStart() const { return sectionAtStart_; }
  [[nodiscard]] bool frozen() const { return frozen_; }
  // Holds the player still; true when it was not held yet.
  bool freeze();
  // The map change is in: the script holds the player again from the start.
  void unfreeze() { frozen_ = false; }
  // The script is over: the player goes free if it held it.
  void finish();
  // Gives the player back.
  void release() const;

private:
  FieldControlPort* control_;
  bool frozen_ = false;
  SectionSource source_ = SectionSource::Plain;
  std::uint16_t sectionAtStart_ = 0;
};

} // namespace dwe::game::story::runner
