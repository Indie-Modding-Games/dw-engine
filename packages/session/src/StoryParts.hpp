#pragma once

#include <StoryCoopShares.hpp>
#include <StoryFacings.hpp>
#include <StoryFieldLink.hpp>
#include <StoryLock.hpp>
#include <StoryNewGame.hpp>
#include <StoryNpcContacts.hpp>
#include <StoryPlayerRecord.hpp>
#include <StorySaveSection.hpp>
#include <StoryScripts.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class MapHeadLineCache;

// What the story adapter is made of, each part pointing to the ones it needs.
struct StoryParts {
  StoryParts(const assets::VirtualFileSystem* files, std::shared_ptr<MapHeadLineCache> lineCache)
      : files{files}, lineCache{std::move(lineCache)}, record{state}, coop{record, scripts.flow()},
        field{scripts}, npcs{scripts, newGame}, saves{*this} {}

  // The mounted packs; they must outlive the adapter.
  const assets::VirtualFileSystem* files;
  // MAPHEAD's line tables the game's systems share, if any.
  std::shared_ptr<MapHeadLineCache> lineCache;
  std::string storyStage;
  StoryLock lock;
  // The capacity of the rules last read.
  game::story::StoryCapacity capacity;
  game::story::StoryState state;
  std::int64_t shopTally = 0;
  StoryNewGame newGame;
  StoryPlayerRecord record;
  StoryScripts scripts;
  StoryCoopShares coop;
  StoryFieldLink field;
  StoryFacings facings;
  StoryNpcContacts npcs;
  StorySaveSection saves;
};

} // namespace dwe::session
