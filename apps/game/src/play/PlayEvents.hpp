#pragma once

#include <Battle.hpp>
#include <EventBus.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace dwe::app {

// The game's domain events on the composition's EventBus (composition.md#tick-and-events). Each is
// published where a screen used to raise a flag for another part to take, and reaches its
// subscribers at the end of the same tick phase (or, between the ticks, before the frame's update;
// what the play's update publishes, right after it), so the part that used to take the flag reads
// its own copy at the same moment.

// The partner scenes the story waits on (partner.c: SOME_SCRIPT_SYNC_BIT once one is over).
enum class PartnerSceneKind : std::uint8_t { Death, Curling, BossArrival, Ending };

struct PartnerSceneEnded {
  PartnerSceneKind scene;
};

// The pause menu's questions that leave the game: back to the title, or saved and quit.
enum class GameExit : std::uint8_t { ToTitle, Quit };

struct GameExitChosen {
  GameExit exit;
};

// A battle on the battle screen is over: its end box closed and the screen gave the field back.
struct BattleEnded {
  game::battle::Outcome outcome;
};

// Routine 53 ended the game: the ending's movie, then the title (main.c: main, MAIN_STATE 3).
struct GameEnded {};

// The save machine closed: the story's script that opened it goes on.
struct SaveMachineClosed {};

// A battle the story asked for while a partner's death held the battles (co-op), refused.
struct StoryBattleHeld {};

// A battle the story asked for while a co-op guest hands its battles to the game that runs them
// (StoryBattles::handBattlesOver): the story waits for its outcome (finishHandedBattle).
struct HandedStoryBattle {
  // The map NPC slots the enemies are, joiners included.
  std::vector<std::int32_t> npcs;
  bool fixedFight = false;
  bool tamerless = false;
  bool predefined = false;
};

struct StoryBattleHanded {
  HandedStoryBattle battle;
};

// Something the story lock (or the co-op group map gate) keeps closed was asked for: the text key
// of its message.
struct StoryLockNoticed {
  std::string textKey;
};

// Publishes on the bus when there is one (a screen built by a test has none).
template <class Event>
void publishOn(modules::EventBus* events, Event event) {
  if (events != nullptr) {
    events->publish(event);
  }
}

} // namespace dwe::app
