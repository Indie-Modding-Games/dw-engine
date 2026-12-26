#include "flow/new_game/InterviewBox.hpp"

#include <CoreLog.hpp>
#include <LocalizationCatalog.hpp>
#include <ScreenSettings.hpp>

#include <string_view>
#include <utility>

#include "story_text_rows.hpp"

namespace dwe::app {
namespace {

// The selections' two choices (tickSelectionDialogue).
constexpr std::size_t InterviewBoxChoices = 2;
constexpr std::string_view InterviewTamerArgument = "tamer";
constexpr std::string_view InterviewPartnerArgument = "partner";

template <class Page>
void putText(Page& page, InterviewText text) {
  if (auto* keys = std::get_if<std::vector<std::string>>(&text)) {
    page.line = 0;
    page.keys = std::move(*keys);
  } else {
    page.line = std::get<std::size_t>(text);
    page.keys.clear();
  }
}

} // namespace

InterviewBox::InterviewBox(ui::Ui& ui, std::vector<std::string> lines,
                           const NewGameSceneRules& rules, game::story::SoundPort* sound)
    : ui_(&ui), lines_(std::move(lines)), frameTicks_(rules.frameTicks), sounds_(rules.sounds),
      sound_(sound) {}

// script_menu.c: showNewGameDialogue: the scene's line in the box (showMapHeadTextbox).
void InterviewBox::say(InterviewText text, const InterviewNames& names, std::uint64_t now) {
  ++page_.count;
  putText(page_, std::move(text));
  page_.waiting = InterviewWaiting::Line;
  show(names, now);
}

// script_menu.c: showNewGameSelection: the scene's two choices (showMapheadSelection, cursor on the
// first).
void InterviewBox::ask(InterviewText text, const InterviewNames& names, std::uint64_t now) {
  ++page_.count;
  putText(page_, std::move(text));
  page_.choices = page_.keys.empty() ? InterviewBoxChoices : page_.keys.size() - 1;
  page_.cursor = 0;
  page_.waiting = InterviewWaiting::Selection;
  show(names, now);
}

void InterviewBox::close() {
  if (page_.line) {
    page_.line.reset();
    screens::publish(*ui_, textboxSettings(TextboxLook{}, {}), TextboxRevisionSetting);
    ui_->hide(StoryTextboxDocument);
  }
}

bool InterviewBox::confirmLine(const input::InputState& input,
                               const game::story::DialogueKeys& asked) {
  // script_textbox.c: tickConfirmDialogue: confirm closes the page (playSound(0, 3)).
  if (!input.wasPressed("confirm") && !asked.confirm) {
    return false;
  }
  play(sounds_.confirm);
  page_.waiting = InterviewWaiting::Nothing;
  return true;
}

// script_textbox.c: the selection's cursor moves over the box's rows; confirm picks the row.
// tickSelectionDialogue: the cursor wraps and moves with playSound(0, 2); confirm plays 3; the
// scene keeps trigger 49 set, so cancel is refused (playSound(0, 0xB)).
// The engine's pointer (the original has none): the choices are the box's rows after the name; a
// click picks the one under it, and the cursor follows it over them without a sound. A click off
// them picks nothing.
std::optional<std::size_t> InterviewBox::select(const input::InputState& input,
                                                const game::story::DialogueKeys& asked,
                                                const InterviewNames& names, std::uint64_t now) {
  const OptionPointer pointer = optionPointer(*ui_, input, 1);
  const std::size_t choices = page_.choices;
  const auto onChoice = [choices](std::optional<std::size_t> row) {
    return row && *row < choices ? row : std::nullopt;
  };
  auto clicked = onChoice(pointer.clicked);
  if (!clicked && asked.clicked) {
    clicked = static_cast<std::size_t>(*asked.clicked);
  }
  if (clicked) {
    page_.cursor = *clicked;
  }
  if (input.wasPressed("move_up") || input.wasPressed("cross_up")) {
    page_.cursor = (page_.cursor + choices - 1) % choices;
    play(sounds_.cursor);
    show(names, now);
  } else if (input.wasPressed("move_down") || input.wasPressed("cross_down")) {
    page_.cursor = (page_.cursor + 1) % choices;
    play(sounds_.cursor);
    show(names, now);
  } else if (input.wasPressed("cancel") || asked.cancel) {
    play(sounds_.refused);
  } else if (input.wasPressedByKeyOrPad("confirm") || clicked || asked.confirm) {
    play(sounds_.confirm);
    page_.waiting = InterviewWaiting::Nothing;
    return page_.cursor;
  } else if (const auto pointed = onChoice(pointer.pointed); pointed && *pointed != page_.cursor) {
    page_.cursor = *pointed;
    show(names, now);
  }
  return std::nullopt;
}

void InterviewBox::play(const game::story::DialogueSound& sound) const {
  if (sound_ != nullptr) {
    sound_->playSound(sound.slot, sound.sound);
  }
}

void InterviewBox::show(const InterviewNames& names, std::uint64_t now) {
  if (!page_.line) {
    return;
  }
  std::vector<TextRow> rows;
  appendPageRows(rows, lineText(*page_.line, names));
  page_.inputFrom = now + (static_cast<std::uint64_t>(rows.size()) * frameTicks_);
  const bool selection = page_.waiting == InterviewWaiting::Selection;
  const TextboxLook look{.open = true,
                         .speech = true,
                         .columns = 0,
                         .rows = 0,
                         .opening = 1.0,
                         .origin = std::nullopt,
                         .prompt = page_.waiting == InterviewWaiting::Line,
                         .cursorRow = selection ? std::optional<std::size_t>{1 + page_.cursor}
                                                : std::nullopt,
                         .cursorColumns = std::nullopt,
                         // setupNewGameDialogueBox: the box at (-130, -78), 262 x 59.
                         .top = true,
                         .speaker = {},
                         .speakerKind = "none",
                         // The choices are the rows after the name's.
                         .options = selection ? page_.choices : 0,
                         .firstOption = 1};
  screens::publish(*ui_, textboxSettings(look, rows), TextboxRevisionSetting);
  ui_->show(StoryTextboxDocument);
}

std::string InterviewBox::lineText(std::size_t line, const InterviewNames& names) const {
  std::vector<localization::TextArgument> arguments = colorArguments();
  if (!page_.keys.empty()) {
    std::string text;
    for (const std::string& key : page_.keys) {
      text += (text.empty() ? "" : "\n") + localization::tr(key, arguments);
    }
    return text;
  }
  // The selections' first row is the name just given, in blue: the player's, and after the
  // partner's naming the partner's (captures cp05-name-right-yesno, cp06-partner-name-yesno).
  // Before any naming it is empty (cp02-q1-choice-yes).
  const bool partnerConfirm =
      line == InterviewNameConfirmLine && names.target == NameTarget::Partner;
  arguments.push_back({.name = InterviewTamerArgument,
                       .value = partnerConfirm ? names.shownPartner() : names.tamer});
  arguments.push_back({.name = InterviewPartnerArgument, .value = names.shownPartner()});
  return localization::tr(lines_.at(line), arguments);
}

} // namespace dwe::app
