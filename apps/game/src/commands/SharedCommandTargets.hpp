#pragma once

#include <dwe/ui/ui.hpp>

#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

// The sides of the commands several screens share (SharedCommands): a screen or a part of the game
// derives from the ones it answers. Each returns whether it took the command.
class SharedCommandTarget {
public:
  SharedCommandTarget() = default;
  virtual ~SharedCommandTarget() = default;
  SharedCommandTarget(const SharedCommandTarget&) = delete;
  SharedCommandTarget& operator=(const SharedCommandTarget&) = delete;
  SharedCommandTarget(SharedCommandTarget&&) = delete;
  SharedCommandTarget& operator=(SharedCommandTarget&&) = delete;
};

// dialog_answer: the shared yes/no box answered a question this target asked.
class DialogAnswerTarget : public SharedCommandTarget {
public:
  virtual bool answerDialog(const ui::UiValue& answer) = 0;
};

// open_menu: the game's menu button; true when the target kept the menu shut or opened it.
class MenuButtonTarget : public SharedCommandTarget {
public:
  virtual bool pressMenu() = 0;
};

// The story box's presses (story_advance, story_choose, story_cancel) and the naming box's asks
// (naming_write, naming_erase, naming_accept), typed as the boxes read them
// (story/commands/StoryCommands.hpp).
class StoryTarget : public SharedCommandTarget {
public:
  virtual bool pressStory(const StoryPress& press) = 0;
  virtual bool askNaming(const NamingAsk& ask) = 0;
};

// quit: the menus' quit entry.
class QuitTarget : public SharedCommandTarget {
public:
  virtual bool quit() = 0;
};

} // namespace dwe::app
