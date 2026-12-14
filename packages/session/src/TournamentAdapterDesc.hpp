#pragma once

#include <SessionMapHeadLines.hpp>
namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class BattleAdapter;
class CardsAdapter;
class CollectionRecord;
class InventoryAdapter;
class StoryAdapter;

struct TournamentAdapterDesc {
  // The mounted packs (data/stadium, data/digimon, data/moves and the map scripts' listings), the
  // story (the cup, the residents, the result) and the battles; all must outlive the adapter.
  const assets::VirtualFileSystem* files = nullptr;
  // MAPHEAD's line tables the game's systems share; without one, a read of their own.
  std::shared_ptr<MapHeadLineCache> lineCache = nullptr;
  StoryAdapter* story = nullptr;
  BattleAdapter* battle = nullptr;
  // The bag a ruleset's extra prizes go to and the cards the tournaments' medal counts; without
  // them there are no extra prizes and no medal for the cards.
  InventoryAdapter* inventory = nullptr;
  CardsAdapter* cards = nullptr;
  // Where a pack's cup won is kept (by id; a base cup is its story trigger).
  CollectionRecord* record = nullptr;
};

} // namespace dwe::session
