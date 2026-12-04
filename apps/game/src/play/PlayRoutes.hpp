#pragma once

#include <dwe/core/error.hpp>

#include <concepts>
#include <tuple>

#include "SessionFeatures.hpp"

namespace dwe::app {

class DiscardScreen;
class EggBoxScreen;
class FieldItemsScreen;
class FreeExploration;
class PartnerMenuController;
class PraiseScoldCall;
class SaveMachine;
class SleepScreen;
class TournamentScheduleScreen;

// The controllers of a game whose routes the game adds to the composition when it starts, in this
// order; the contract test reads their tables from this list.
using PlayControllers =
    std::tuple<PartnerMenuController, EggBoxScreen, DiscardScreen, FieldItemsScreen, SaveMachine,
               SleepScreen, TournamentScheduleScreen, FreeExploration, PraiseScoldCall>;

template <class... C>
  requires std::same_as<std::tuple<C...>, PlayControllers>
core::Result<void> addPlayRoutes(SessionFeatures& session, C&... controllers) {
  core::Result<void> added;
  ((added = added ? session.add(controllers) : added), ...);
  return added;
}

} // namespace dwe::app
