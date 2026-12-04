#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/battle/ground.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/ui/ui.hpp>

namespace dwe::modules {
class EventBus;
} // namespace dwe::modules

namespace dwe::app {

class FieldFeature;

struct BattleScreenDesc {
  session::GameSession* session = nullptr;
  session::BattleAdapter* battle = nullptr;
  session::InventoryAdapter* inventory = nullptr;
  // Where the beaten enemies' drops land; it may be null (then they are lost).
  session::FieldItemsAdapter* fieldItems = nullptr;
  // What the fighters walk on: the field's camera and map; it may be null (then the ruleset's arena
  // radius holds them).
  const game::battle::BattleGround* ground = nullptr;
  // Where the player and the partner strike the victory poses; it may be null (then the end box
  // opens with the poses' sound).
  FieldFeature* scene = nullptr;
  // For the fighters' names; it may be null.
  const assets::DigimonTable* species = nullptr;
  // The mounted packs, for the techniques' effect scripts; without them (or without sound) the
  // techniques play no sounds.
  const assets::VirtualFileSystem* files = nullptr;
  ui::Ui* ui = nullptr;
  // Where the battle's end is published (BattleEnded); it may be null (then nothing is).
  modules::EventBus* events = nullptr;
};

} // namespace dwe::app
