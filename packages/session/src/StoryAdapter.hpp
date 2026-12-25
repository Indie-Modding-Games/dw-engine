#pragma once

#include <CoreAssert.hpp>
#include <CoreError.hpp>
#include <SessionMapHeadLines.hpp>
#include <SessionStoryDialogue.hpp>
#include <SessionSystem.hpp>
#include <StoryParts.hpp>
#include <StoryRunner.hpp>
#include <StorySectionRules.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

struct StoryAdapterDesc {
  // The mounted packs, for data/new_game_story, field/warps and the digimon table; they must
  // outlive the adapter.
  const assets::VirtualFileSystem* files = nullptr;
  // MAPHEAD's line tables the game's systems share; without one, a read of their own.
  std::shared_ptr<MapHeadLineCache> lineCache = nullptr;
};

// Glues the story (packages/game/story) to the session: starts its state as a new game leaves it,
// saves it in the `story` save section, and runs the story's sections. Each game has its own script
// VM, in which StoryLuaHost runs the packs' story modules; one tick of the session is one engine
// tick of the runner. The field reads the triggers and writes the ones a script warp sets
// (field_facts.hpp). Its parts (StoryParts) keep the player's record, the co-op shares, the NPCs,
// the field link, the new game and the save section.
class StoryAdapter final : public SessionSystem {
public:
  explicit StoryAdapter(StoryAdapterDesc desc) : parts_{desc.files, std::move(desc.lineCache)} {}

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  // Reads data/new_game_story, field/warps' start and the ruleset's digimon table, any of which may
  // be missing, and the story section. The first time, it builds the game's script VM and publishes
  // the story API in it; a failure there, or story modules from another dwx, stops the game.
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  // The story as a new game leaves it, with the session's partner as the first one.
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;

  // Asks the runner for a section (StoryRunner::request). A section that starts at once draws its
  // random numbers from the session the last tick or new game bound.
  game::story::RequestOutcome request(game::story::SectionRef section,
                                      game::story::StartTiming timing);
  // Whether a script runs or is about to start (the original's IS_SCRIPT_PAUSED is 0).
  [[nodiscard]] bool scriptRunning() const { return parts_.scripts.busy(); }
  // The control channel's reload_map: the story modules and patches read again from the packs on
  // the next section (StoryLuaHost::reloadScripts), the state kept. Fails while a section runs.
  core::Result<void> reloadScripts();
  // The story as a new game with this first partner leaves it (StoryNewGame::state).
  [[nodiscard]] game::story::StoryState newGameState(std::string_view firstPartner) const {
    return parts_.newGame.state(firstPartner, parts_.capacity, parts_.record);
  }
  // The stage of the story lock to play instead of the ruleset's active_stage (--story-stage; empty
  // keeps the ruleset's, StoryStageAll opens everything). Set before the rules are read.
  void setStoryStage(std::string stage) { parts_.storyStage = std::move(stage); }
  // The shop's tally (script_interp.c: SHOP_VARIABLE): routines 30, 31 and 56 keep it and a page's
  // {shopvar} shows it (script_textbox.c: showTextbox, code 0x10). A new game clears it; saves do
  // not keep it, as the original's memory card does not.
  [[nodiscard]] std::int64_t shopTally() const { return parts_.shopTally; }
  void setShopTally(std::int64_t tally) { parts_.shopTally = tally; }

  template <class Self>
  [[nodiscard]] auto& state(this Self& self) {
    return std::forward_like<Self&>(self.parts_.state);
  }
  // What the stage keeps open, from the story_lock section when the rules were read.
  template <class Self>
  [[nodiscard]] auto& lock(this Self& self) {
    return std::forward_like<Self&>(self.parts_.lock);
  }
  // The raised species, the medals and the player page's items.
  template <class Self>
  [[nodiscard]] auto& record(this Self& self) {
    return std::forward_like<Self&>(self.parts_.record);
  }
  // Which triggers and variables are one co-op player's own.
  template <class Self>
  [[nodiscard]] auto& coop(this Self& self) {
    return std::forward_like<Self&>(self.parts_.coop);
  }
  // The field's NPCs, their contacts and events.
  template <class Self>
  [[nodiscard]] auto& npcs(this Self& self) {
    return std::forward_like<Self&>(self.parts_.npcs);
  }
  // The map changes, the hold, the stage, the map entries and the cells.
  template <class Self>
  [[nodiscard]] auto& field(this Self& self) {
    return std::forward_like<Self&>(self.parts_.field);
  }
  // Where the pieces of a map that face by a name look.
  [[nodiscard]] StoryFacings& facings() { return parts_.facings; }
  // The new game's document, the digimon table and the original species numbers.
  template <class Self>
  [[nodiscard]] auto& newGame(this Self& self) {
    return std::forward_like<Self&>(self.parts_.newGame);
  }
  // The `story` save section.
  template <class Self>
  [[nodiscard]] auto& saves(this Self& self) {
    return std::forward_like<Self&>(self.parts_.saves);
  }
  // The script VM and what runs in it.
  template <class Self>
  [[nodiscard]] auto& scripts(this Self& self) {
    return std::forward_like<Self&>(self.parts_.scripts);
  }
  // The story's textboxes: what the UI shows and where it sends the player's keys. Only once the
  // rules were read.
  template <class Self>
  [[nodiscard]] auto& dialogue(this Self& self) {
    DWE_ASSERT(self.parts_.scripts.dialogue() != nullptr);
    return std::forward_like<Self&>(self.parts_.scripts.dialogue()->dialogue());
  }
  // What the story's scenes (story_scenes.hpp) build on: the state's port, the runner, the host,
  // the VM where other systems publish their story orders, and the packs. Null until readRules
  // built them.
  template <class Self>
  [[nodiscard]] game::story::StoryStatePort* statePort(this Self& self) {
    return self.parts_.scripts.statePort();
  }
  template <class Self>
  [[nodiscard]] game::story::StoryRunner* runner(this Self& self) {
    return self.parts_.scripts.runner();
  }
  template <class Self>
  [[nodiscard]] StoryLuaHost* host(this Self& self) {
    return self.parts_.scripts.host();
  }
  template <class Self>
  [[nodiscard]] script::ScriptVm* vm(this Self& self) {
    return self.parts_.scripts.vm();
  }
  [[nodiscard]] const assets::VirtualFileSystem& files() const { return *parts_.files; }
  [[nodiscard]] MapHeadLineCache* lineCache() const { return parts_.lineCache.get(); }

private:
  core::Result<void> wire(const StorySectionRules& story,
                          const game::story::DialogueRules& dialogue);
  void followRules(const StorySectionRules& story, const game::story::DialogueRules& dialogue);
  // Sizes the state to the rules' capacity and takes their extra raised range.
  void followCapacity(const StorySectionRules& story);

  StoryParts parts_;
};

} // namespace dwe::session
