#pragma once

#include <CoreError.hpp>
#include <SectionHost.hpp>

#include <cstdint>
#include <string>
#include <string_view>

#include "dialogue/DialogueOutput.hpp"
#include "dialogue/DialogueScenePort.hpp"
#include "dialogue/DialogueState.hpp"

namespace dwe::game::story::dialogue {

// The script orders of the textboxes (script_interp.c: the dialogue orders, script_textbox.c:
// setupDialogueBox): they open boxes and start the pages the frames then tick.
class DialogueOrders {
public:
  // All must outlive the orders; the sections wait on `source` for a page's end.
  DialogueOrders(DialogueState& state, DialogueOutput& output, DialogueScenePort& scene,
                 WaitSource& source)
      : state_{&state}, output_{&output}, scene_{&scene}, source_{&source} {}

  // set_dialog_owner.
  void setOwner(std::int64_t owner);
  // show_textbox: shows the page of text key `text`; the section waits on the dialogue.
  Wait showText(std::string text);
  // set_selection: shows the options of text key `text`, one per row; the section gets back the
  // option picked from 0, or `count` when the player cancels.
  core::Result<Wait> showSelection(std::string text, std::int64_t count);
  // set_textbox_mode.
  core::Result<void> setMode(std::int64_t mode, std::int64_t frames);
  // set_textbox_size: opens the sized box, grown from `origin`'s character.
  core::Result<void> setSizedBox(std::int64_t origin, std::int64_t columns, std::int64_t rows);
  // set_textbox_origin: the next box with a speaker grows from this point.
  void setOrigin(WorldPoint point);
  // fadeout_hud: closes box `box` and waits a frame.
  FrameWait closeBox(std::int64_t box);

private:
  // script_textbox.c: setupBoxOrigin: a set point first, used once, else the speaker on the map.
  void growFrom(Box& box, std::int64_t origin);
  void openBox(Box box);
  void openSpeechBox(std::int64_t owner);
  bool ensureBox(std::string_view text);
  void startPage(std::string text, std::int64_t speaker, Waiting waiting);

  DialogueState* state_;
  DialogueOutput* output_;
  DialogueScenePort* scene_;
  WaitSource* source_;
};

} // namespace dwe::game::story::dialogue
