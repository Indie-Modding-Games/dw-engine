#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <string>

namespace dwe::app {

class FieldFeature;

struct GymScreenDesc {
  session::GameSession* session = nullptr;
  session::StoryAdapter* story = nullptr;
  session::InventoryAdapter* inventory = nullptr;
  session::BattleAdapter* battle = nullptr;
  // The species' moves and specials, for the moves the brains course teaches; none teaches none.
  const assets::DigimonTable* species = nullptr;
  FieldFeature* scene = nullptr;
  ui::Ui* ui = nullptr;
};

// A line of the brains course's box under the stats: its text key, its row in pixels down the box,
// and whether it is an order's words (yellow) or a line of the shorter box of a move learned.
struct GymNotice {
  std::string text;
  std::int32_t row = 0;
  bool order = false;
  bool move = false;
};

} // namespace dwe::app
