#include "talk/BirdTransportService.hpp"

#include <dwe/assets/map_table.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/session/bird_transport.hpp>
#include <dwe/session/story_lock.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace dwe::features::bird_transport {
namespace {

using routing::MenuAction;

constexpr std::string_view JumpToEnd = "walk";
// showMapheadSelection(7, 0xfd, 2, ...): yes and no.
constexpr std::int32_t ChoiceCount = 2;
constexpr std::int32_t Yes = 0;

} // namespace

bool BirdTransportService::open(const BirdTransportOpening& opening) {
  talk_.opening = opening;
  wait_.open(opening.waits);
  session::BirdPlaceOpen placeOpen;
  if (deps_.lock.locks()) {
    placeOpen = [this](std::int32_t map) {
      const assets::MapTable* maps = talk_.opening.maps;
      const assets::MapEntry* entry = maps != nullptr ? maps->findByOriginalIndex(map) : nullptr;
      return entry != nullptr && deps_.lock.mapOpen(entry->id);
    };
  }
  if (!deps_.transport.open(placeOpen)) {
    return false;
  }
  talk_.cursor.row = 0;
  talk_.choice = Yes;
  talk_.phase = BirdTransportPhase::Greeting;
  return true;
}

void BirdTransportService::act(MenuAction action) {
  switch (talk_.phase) {
  case BirdTransportPhase::Closed:
    return;
  case BirdTransportPhase::Greeting:
    // tickConfirmDialogue: only confirm goes on; state 3 opens the money box and the menu.
    if (action == MenuAction::Confirm) {
      talk_.phase = BirdTransportPhase::List;
    }
    return;
  case BirdTransportPhase::List:
    actInList(action);
    return;
  case BirdTransportPhase::Confirm:
    // State 4: the yes-or-no, on yes.
    if (action == MenuAction::Confirm) {
      talk_.choice = Yes;
      talk_.phase = BirdTransportPhase::Choice;
    }
    return;
  case BirdTransportPhase::Choice:
    actInChoice(action);
    return;
  case BirdTransportPhase::Farewell:
    // State 2: the farewell closes the talk; the script goes on after its call.
    if (action == MenuAction::Confirm) {
      close(std::nullopt);
    }
    return;
  }
}

void BirdTransportService::actInList(MenuAction action) {
  if (action == MenuAction::Cancel) {
    // State 6: the boxes close and the carrier says goodbye.
    talk_.phase = BirdTransportPhase::Farewell;
  } else if (action == MenuAction::Up || action == MenuAction::Down) {
    talk_.cursor.move(action == MenuAction::Up,
                      static_cast<std::int32_t>(deps_.transport.rows().size()));
  } else if (action != MenuAction::Confirm) {
    return;
  } else if (deps_.transport.pick(static_cast<std::size_t>(talk_.cursor.row))) {
    // tickBirdraTransportMenu: a place the money pays for goes on to the question.
    talk_.phase = BirdTransportPhase::Confirm;
  } else {
    // One it does not only sounds (playSound(0, 0xb)).
    refuse();
  }
}

void BirdTransportService::actInChoice(MenuAction action) {
  if (action == MenuAction::Up || action == MenuAction::Down) {
    // tickSelectionDialogue: the cursor wraps around.
    talk_.choice = (talk_.choice + (action == MenuAction::Up ? ChoiceCount - 1 : 1)) % ChoiceCount;
  } else if (action == MenuAction::Confirm && talk_.choice == Yes) {
    // State 5: the boxes close, the money goes and the script moves to the trip's section.
    close(deps_.transport.travel());
  } else if (action == MenuAction::Confirm) {
    // State 6 (SCRIPT_NEXT_STATE_2 5 plus the choice): the farewell.
    talk_.phase = BirdTransportPhase::Farewell;
  } else if (action == MenuAction::Cancel && deps_.transport.choiceCancellable()) {
    // tickSelectionDialogue: cancel answers the last choice, no, unless trigger 0x31 is set.
    talk_.phase = BirdTransportPhase::Farewell;
  } else if (action == MenuAction::Cancel) {
    refuse();
  }
}

void BirdTransportService::press(const input::InputState& input) {
  if (active()) {
    talk_.cursor.jumpHeld = input.isDown(JumpToEnd);
  }
}

std::optional<BirdTransportService::Jump> BirdTransportService::takeClosed() {
  return active() ? std::nullopt : wait_.take();
}

void BirdTransportService::refuse() {
  const session::BirdSound& sound = deps_.transport.rules().refuseSound;
  deps_.sound.playSound(sound.slot, sound.sound);
}

void BirdTransportService::close(std::optional<std::int32_t> travelSection) {
  deps_.transport.close();
  wait_.close(travelSection);
  talk_.phase = BirdTransportPhase::Closed;
}

} // namespace dwe::features::bird_transport
