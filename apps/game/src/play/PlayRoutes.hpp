#pragma once

#include <CoreError.hpp>

#include <concepts>
#include <tuple>

#include "SessionFeatures.hpp"

namespace dwe::app {

class DiscardScreen;
class FeedScene;
class FieldPoop;
class FieldToilet;
class EggBoxScreen;
class FieldItemsScreen;
class FreeExploration;
class PartnerMenuController;
class PlayController;
class PraiseScoldCall;
class SaveMachine;
class SleepScreen;
class TournamentScheduleScreen;
class WorldMapCommands;

// The controllers of a game whose routes the game adds to the composition when it starts, in this
// order; the contract test reads their tables from this list.
using PlayControllers =
    std::tuple<PlayController, PartnerMenuController, EggBoxScreen, DiscardScreen, FieldItemsScreen,
               SaveMachine, SleepScreen, TournamentScheduleScreen, FreeExploration, PraiseScoldCall,
               FeedScene, FieldPoop, FieldToilet, WorldMapCommands>;

template <class... C>
  requires std::same_as<std::tuple<C...>, PlayControllers>
core::Result<void> addPlayRoutes(SessionFeatures& session, C&... controllers) {
  core::Result<void> added;
  ((added = added ? session.add(controllers) : added), ...);
  return added;
}

} // namespace dwe::app
