#include <InputActionIds.hpp>
#include <RebindableActions.hpp>

#include <algorithm>
#include <array>

namespace dwe::input {
namespace {

constexpr Places Everywhere = Place::Field | Place::Menu | Place::List | Place::Battle |
                              Place::Command | Place::Minigame | Place::Map | Place::Duel |
                              Place::Deck;
constexpr Places Playing =
    Place::Field | Place::Menu | Place::List | Place::Battle | Place::Command | Place::Minigame;
// The movement keys and the cross walk a cursor too, but where a screen gives them a use of its
// own.
constexpr Places Walking =
    Place::Field | Place::Menu | Place::List | Place::Command | Place::Minigame | Place::Map;
constexpr Places Arrows = Place::Menu | Place::List | Place::Battle | Place::Command |
                          Place::Minigame | Place::Map | Place::Duel | Place::Deck;
constexpr Places Cross = Place::Menu | Place::List | Place::Command | Place::Minigame | Place::Map |
                         Place::Duel | Place::Deck;
constexpr Places Fight = Place::Battle | Place::Command;

constexpr std::string_view Movement = "movement";
constexpr std::string_view Menus = "menus";
constexpr std::string_view OnField = "field";
constexpr std::string_view Battles = "battle";
constexpr std::string_view Online = "online";
constexpr std::string_view WorldMapTools = "map";
constexpr std::string_view Cards = "cards";
constexpr std::string_view General = "general";
constexpr std::string_view Fixed = {};

constexpr std::array Uses{
    ActionUse{actions::MoveUp, Movement, Walking, actions::MoveUp},
    ActionUse{actions::MoveDown, Movement, Walking, actions::MoveDown},
    ActionUse{actions::MoveLeft, Movement, Walking, actions::MoveLeft},
    ActionUse{actions::MoveRight, Movement, Walking, actions::MoveRight},
    ActionUse{actions::Walk, Movement, Place::Field | Place::List},
    ActionUse{actions::Sprint, Movement, Place::Field},

    ActionUse{actions::Confirm, Menus, Everywhere},
    ActionUse{actions::Cancel, Menus, Everywhere},
    ActionUse{actions::Menu, Menus, Playing},
    ActionUse{actions::Pause, Menus, Everywhere},
    ActionUse{actions::Settings, Menus, Playing},
    ActionUse{actions::TabPrevious, Menus, Place::Menu | Place::List},
    ActionUse{actions::TabNext, Menus, Place::Menu | Place::List},

    ActionUse{actions::Care, OnField, Place::Field},
    ActionUse{actions::WorldMap, OnField, Place::Field | Place::Map},
    ActionUse{actions::Scoop, OnField, Place::Field},
    ActionUse{actions::Alt, OnField, Place::Field | Place::List | Place::Minigame},
    ActionUse{actions::Extra, OnField, Place::List | Place::Minigame | Fight},
    ActionUse{actions::Help, OnField, Place::Field | Place::List | Place::Minigame},

    ActionUse{actions::BattleStanceAggressive, Battles, Place::Battle},
    ActionUse{actions::BattleStanceDefend, Battles, Place::Battle},
    ActionUse{actions::BattleStanceHold, Battles, Place::Battle},
    ActionUse{actions::BattleStanceDistance, Battles, Place::Battle},
    ActionUse{actions::BattleSlot1, Battles, Fight},
    ActionUse{actions::BattleSlot2, Battles, Fight},
    ActionUse{actions::BattleSlot3, Battles, Fight},
    ActionUse{actions::BattleSlot4, Battles, Fight},
    ActionUse{actions::BattleTarget, Battles, Fight},
    ActionUse{actions::BattleSpeed, Battles, Fight},

    ActionUse{actions::Trade, Online, Place::Field},

    ActionUse{actions::MapZoomIn, WorldMapTools, Place::Map},
    ActionUse{actions::MapZoomOut, WorldMapTools, Place::Map},
    ActionUse{actions::MapHome, WorldMapTools, Place::Map},
    ActionUse{actions::MapGoal, WorldMapTools, Place::Map},
    ActionUse{actions::MapFilters, WorldMapTools, Place::Map},
    ActionUse{actions::MapSearch, WorldMapTools, Place::Map},
    ActionUse{actions::MapLegend, WorldMapTools, Place::Map},
    ActionUse{actions::MapFriend, WorldMapTools, Place::Map},
    ActionUse{actions::MapBack, WorldMapTools, Place::Map},

    ActionUse{actions::CardCharge, Cards, Place::Duel},
    ActionUse{actions::CardRedraw, Cards, Place::Duel},
    ActionUse{actions::CardLook, Cards, Place::Duel},
    ActionUse{actions::CardMenu, Cards, Place::Duel | Place::Deck},
    ActionUse{actions::DeckRemove, Cards, Place::Deck},
    ActionUse{actions::DeckSide, Cards, Place::Deck},
    ActionUse{actions::DeckFilters, Cards, Place::Deck},
    ActionUse{actions::DeckComplete, Cards, Place::Deck},
    ActionUse{actions::DeckRename, Cards, Place::Deck},
    ActionUse{actions::DeckMenu, Cards, Place::Deck},
    ActionUse{actions::DeckPagePrevious, Cards, Place::Deck},
    ActionUse{actions::DeckPageNext, Cards, Place::Deck},

    ActionUse{actions::Screenshot, General, Everywhere},
    ActionUse{actions::ReportBug, General, Everywhere},

    ActionUse{actions::NavUp, Fixed, Arrows, actions::MoveUp},
    ActionUse{actions::NavDown, Fixed, Arrows, actions::MoveDown},
    ActionUse{actions::NavLeft, Fixed, Arrows, actions::MoveLeft},
    ActionUse{actions::NavRight, Fixed, Arrows, actions::MoveRight},
    ActionUse{actions::CrossUp, Fixed, Cross, actions::MoveUp},
    ActionUse{actions::CrossDown, Fixed, Cross, actions::MoveDown},
    ActionUse{actions::CrossLeft, Fixed, Cross, actions::MoveLeft},
    ActionUse{actions::CrossRight, Fixed, Cross, actions::MoveRight},
    ActionUse{actions::MapPanLeft, Fixed, Place::Map},
    ActionUse{actions::MapPanRight, Fixed, Place::Map},
    ActionUse{actions::MapPanUp, Fixed, Place::Map},
    ActionUse{actions::MapPanDown, Fixed, Place::Map},
    ActionUse{actions::DebugConsole, Fixed, Everywhere},
    ActionUse{actions::DebugMapOverlay, Fixed, Everywhere},
    ActionUse{actions::DevMenu, Fixed, Everywhere},
};

} // namespace

std::span<const ActionUse> actionUses() {
  return Uses;
}

const ActionUse* actionUse(std::string_view action) {
  const auto* const found = std::ranges::find(Uses, action, &ActionUse::action);
  return found == Uses.end() ? nullptr : &*found;
}

bool isRebindable(std::string_view action) {
  const ActionUse* use = actionUse(action);
  return use != nullptr && !use->group.empty();
}

} // namespace dwe::input
