#pragma once

#include <SectionHost.hpp>

#include <cstdint>
#include <optional>
#include <string>

#include "dialogue/DialogueView.hpp"

// What the story's textboxes keep between frames: the box on show, its page and the speaker and
// mode the orders set.
namespace dwe::game::story::dialogue {

// What the section waits on from the page on show.
enum class Waiting : std::uint8_t { None, Page, Selection };

struct Box {
  BoxKind kind = BoxKind::Speech;
  std::int64_t columns = 0;
  std::int64_t rows = 0;
  std::optional<std::int64_t> originCharacter;
  std::optional<WorldPoint> originPoint;
  std::int64_t openingFrame = 0;
  // A confirm held when the box opened counts only once it is let go (script_common.c:
  // setFreshDialogue as createTextbox opens it, isXPressedAfterDialogue).
  bool freshGuard = true;
};

// The box and what closes it.
struct TextboxState {
  std::optional<Box> box;
  // The point the next box with a speaker grows from (set_textbox_origin).
  std::optional<WorldPoint> nextOrigin;
  // The sized box closes after a confirmed page unless another page follows in the same frame.
  bool closeAfterPage = false;
  // The player skipped the sized box's pages: the pages that follow it show nothing.
  bool skipPages = false;
};

// The page on show, the one about to show, and the selection's options.
struct PageState {
  std::string shownText;
  Speaker shownSpeaker;
  std::string pendingText;
  Speaker pendingSpeaker;
  bool onShow = false;
  Waiting waiting = Waiting::None;
  std::int64_t optionCount = 0;
  std::int64_t cursor = 0;
  std::optional<ResumeValue> result;
  // How many pages the boxes have turned to so far.
  std::uint32_t pagesShown = 0;
};

// Who speaks and how the pages go on.
struct SpeechState {
  std::int64_t owner = PlayerSpeaker;
  // After set_textbox_size the pages name nobody until set_dialog_owner (script_interp.c:
  // MAIN_D_80135000 == 2).
  bool namesHidden = false;
  TextboxMode mode = TextboxMode::Confirm;
  std::int64_t timedFrames = 0;
};

struct DialogueState {
  TextboxState textbox;
  PageState page;
  SpeechState speech;
};

} // namespace dwe::game::story::dialogue
