#pragma once

#include <GameSession.hpp>
#include <PartnerSpecies.hpp>
#include <SaveStorage.hpp>
#include <StoryAdapter.hpp>
#include <StoryLock.hpp>
#include <StoryScenes.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryAppSide.hpp"
#include "StoryMapCast.hpp"
#include "session_fixture.hpp"

// A new game with the story and its scenes, played frame by frame with the app's side
// (StoryAppSide.hpp) answering what the story asks for.
namespace story_stages {

using dwe::game::story::SectionRef;

inline constexpr int DefaultFrames = 600;
// More than the ruleset's autosave window (rules/original/save.yaml: coalesce_seconds).
inline constexpr int AutosaveFrames = 200;

// Makes one more system of the game, which ticks before the story.
using ExtraSystem = std::unique_ptr<dwe::session::SessionSystem> (*)(
    const dwe::assets::VirtualFileSystem& files, dwe::session::StoryAdapter& story);

class StageRig {
public:
  // A new game on `files`, with these species (nullptr: the ruleset's), at the story lock's
  // `stage`.
  StageRig(const dwe::assets::VirtualFileSystem& files, std::string_view stage,
           std::shared_ptr<const dwe::game::partner::SpeciesTable> species,
           ExtraSystem extra = nullptr) {
    auto adapter = std::make_unique<dwe::session::StoryAdapter>(
        dwe::session::StoryAdapterDesc{.files = &files});
    adapter->setStoryStage(std::string{stage});
    story_ = adapter.get();
    cast_ = std::make_unique<StoryMapCast>(files, *story_);
    auto scenes =
        std::make_unique<dwe::session::StoryScenes>(dwe::session::StoryScenesDesc{.story = story_});
    scenes_ = scenes.get();
    std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
    if (extra != nullptr) {
      systems.push_back(extra(files, *story_));
    }
    systems.push_back(std::move(adapter));
    systems.push_back(std::move(scenes));
    startGame(files, std::move(species), std::move(systems));
    story_->field().setMapChangeTarget(app_.mapChangeTarget());
    // The game's first frame: the scenes see the new game's residents before any event.
    runFor(1);
    app_.clearLog();
  }

  // Enters a map of the original with the characters its head puts there, as before an event of
  // it; again until `character` is there, since some come on a few visits of a hundred.
  void enterMap(std::int32_t map, std::optional<std::int32_t> character = std::nullopt) {
    constexpr int Visits = 1000;
    int visit = 0;
    do {
      cast_->enter(map);
      story_->field().mapEntered(map);
      run();
    } while (character && !cast_->present(*character) && ++visit < Visits);
    REQUIRE_MESSAGE(visit < Visits, "a character that never comes to map ", map);
    app_.clearLog();
  }

  // Asks for a section and plays frames until no script runs (at most `frames`).
  void play(SectionRef section, int frames = DefaultFrames) {
    REQUIRE(story_->request(section, dwe::game::story::StartTiming::Now) ==
            dwe::game::story::RequestOutcome::Accepted);
    run(frames);
  }

  // Plays frames until no script runs and no map waits to be entered (at most `frames`).
  void run(int frames = DefaultFrames) {
    for (int frame = 0; frame < frames; ++frame) {
      tick();
      if (!story_->scriptRunning() && !app_.entering()) {
        return;
      }
    }
  }

  // Plays `frames` frames whatever runs: an autosave waits for its window to close.
  void runFor(int frames) {
    for (int frame = 0; frame < frames; ++frame) {
      tick();
    }
  }

  [[nodiscard]] StoryAppSide& app() { return app_; }
  [[nodiscard]] const AppLog& log() const { return app_.log(); }
  [[nodiscard]] dwe::session::StoryAdapter& story() { return *story_; }
  [[nodiscard]] dwe::session::StoryScenes& scenes() { return *scenes_; }

  [[nodiscard]] bool trigger(std::int32_t trigger) const {
    return story_->state().trigger(trigger).value_or(false);
  }
  [[nodiscard]] std::int64_t variable(std::int32_t variable) const {
    return story_->state().variable(variable).value_or(-1);
  }

  // The story lock of the ruleset this game plays, at another stage.
  [[nodiscard]] dwe::session::StoryLock lockAt(std::string_view stage) const {
    const dwe::ruleset::Section* section =
        session_->rules().store().current().section("story_lock");
    REQUIRE(section != nullptr);
    auto rules = dwe::session::readStoryLockRules(*section);
    REQUIRE(rules.has_value());
    return dwe::session::StoryLock{*rules, stage};
  }

protected:
  std::unique_ptr<StoryMapCast> cast_;

private:
  void startGame(const dwe::assets::VirtualFileSystem& files,
                 std::shared_ptr<const dwe::game::partner::SpeciesTable> species,
                 std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems) {
    dwe::session::SessionDesc desc = dwe::session::testing::testSessionDesc(files);
    desc.species = std::move(species);
    desc.storage = &storage_;
    desc.systems = std::move(systems);
    session_ = dwe::session::testing::startedSession(std::move(desc));
    REQUIRE(story_->runner() != nullptr);
  }

  void tick() {
    session_->tick(dwe::session::testing::Tick);
    if (const auto map = app_.entering(); map) {
      cast_->follow(*map);
    }
    app_.answer(*story_, *scenes_, *session_);
  }

  dwe::game::save::MemorySaveStorage storage_;
  std::unique_ptr<dwe::session::GameSession> session_;
  dwe::session::StoryAdapter* story_ = nullptr;
  dwe::session::StoryScenes* scenes_ = nullptr;
  StoryAppSide app_;
};

} // namespace story_stages
