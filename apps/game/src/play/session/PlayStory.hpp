#pragma once

#include <memory>
#include <optional>

#include "card_duel/StoryCardDuel.hpp"
#include "care/feeding/EggBoxScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "ending_scene.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "notebook/NotebookPage.hpp"
#include "save/machine/SaveMachine.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/scenes/StoryFieldLink.hpp"
#include "story/text/StoryTextbox.hpp"

namespace dwe::app {

struct PlayCore;

// The story's text and its link to the field, and the partner's life: the sleep, the save machine,
// the evolution, the death, the ending and the egg box; the card dispenser's duels and the
// notebook.
struct PlayStory {
  explicit PlayStory(PlayCore& core);

  SleepScreen sleepScreen;
  SaveMachine saveMachine;
  // The story's textboxes, when the game runs the story.
  std::optional<StoryTextbox> storyTextbox;
  std::unique_ptr<StoryFieldLink> storyLink;
  EvolutionScene evolutionScene;
  DeathScene deathScene;
  bool deathScript = false;
  EndingScene endingScene;
  EggBoxScreen eggBoxScreen;
  StoryCardDuel cardDuel;
  NotebookPage notebookPage;
};

} // namespace dwe::app
