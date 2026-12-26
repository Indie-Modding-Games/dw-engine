#pragma once

#include <CoreError.hpp>
#include <SaveSections.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

struct StoryParts;

// The save section of the story's triggers and variables.
inline constexpr std::string_view StorySaveName = "story";

// Saves the story's state in the `story` save section and reads it back.
class StorySaveSection final : public game::save::SectionSerializer {
public:
  // The parts must outlive the section.
  explicit StorySaveSection(StoryParts& parts) : parts_{&parts} {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  // A save from before the story was kept: the story starts as a new game's, without inventing what
  // the player did since, and the species the evolution section kept as raised (read before this
  // section) raise their triggers, which is what the original keeps them as.
  core::Result<void> readMissing() override;
  // Only hold while the script that set them runs: a save neither keeps them nor brings them back.
  void setBattleTriggers(std::vector<std::int64_t> triggers) {
    battleTriggers_ = std::move(triggers);
  }

private:
  core::Result<void> clearBattleTriggers(game::story::StoryState& state) const;

  StoryParts* parts_;
  std::vector<std::int64_t> battleTriggers_;
};

} // namespace dwe::session
