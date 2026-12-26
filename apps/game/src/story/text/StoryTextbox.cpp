#include "story/text/StoryTextbox.hpp"

#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <MapDocument.hpp>
#include <ScreenSettings.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

namespace {

using game::story::DialogueView;
using game::story::SpeakerKind;

std::string_view speakerKindName(SpeakerKind kind) {
  switch (kind) {
  case SpeakerKind::Player:
    return "player";
  case SpeakerKind::Partner:
    return "partner";
  case SpeakerKind::Character:
    return "character";
  case SpeakerKind::Special:
    return "special";
  case SpeakerKind::None:
    break;
  }
  return "none";
}

std::string joinedRuns(const TextRow& row) {
  std::string text;
  for (const TextRun& run : row) {
    text += run.text;
  }
  return text;
}

std::optional<glm::vec2> originOf(const DialogueView& view, const FieldFeature& scene) {
  if (view.originPoint) {
    return scene.parts().view.camera.worldToWindowFraction(assets::toWorldPosition(
        glm::ivec3{static_cast<int>(view.originPoint->x), static_cast<int>(view.originPoint->y),
                   static_cast<int>(view.originPoint->z)}));
  }
  if (!view.originCharacter) {
    return std::nullopt;
  }
  const std::int64_t character = *view.originCharacter;
  if (character == game::story::PlayerSpeaker) {
    return scene.parts().view.camera.worldToWindowFraction(
        scene.field().actors().host().state().position);
  }
  if (character == game::story::PartnerSpeaker) {
    return scene.parts().view.camera.worldToWindowFraction(
        scene.field().actors().partner().state().position);
  }
  if (const assets::MapNpc* npc = storyCharacterOf(scene, character)) {
    return scene.parts().view.camera.worldToWindowFraction(assets::toWorldPosition(npc->position));
  }
  return std::nullopt;
}

} // namespace

StoryTextbox::StoryTextbox(ui::Ui& ui, session::StoryAdapter& story,
                           const session::GameSession& session, const session::CardMarket* market)
    : ui_{&ui}, story_{&story}, text_{ui, story, session, market} {}

StoryTextbox::~StoryTextbox() {
  ui_->hide(StoryTextboxDocument);
}

void StoryTextbox::press(const StoryButtons& buttons, const input::InputState& pointerInput) {
  const DialogueView& view = story_->dialogue().view();
  game::story::DialogueKeys keys{.confirm = buttons.confirmPressed,
                                 .cancel = buttons.cancelPressed,
                                 .up = buttons.upPressed,
                                 .down = buttons.downPressed};
  // A selection: a click picks the option under the pointer, not the cursor's, and the cursor
  // follows the pointer over the options (the engine's pointer). A click off the options picks
  // nothing; a page waiting for confirm takes a click anywhere.
  if (view.open && view.cursor) {
    const std::size_t first = view.speaker.kind != SpeakerKind::None ? 1 : 0;
    const OptionPointer pointer = optionPointer(*ui_, pointerInput, first);
    keys.confirm = buttons.confirmPressedByKeyOrPad;
    keys.pointed =
        pointer.pointed.transform([](std::size_t row) { return static_cast<std::int64_t>(row); });
    keys.clicked =
        pointer.clicked.transform([](std::size_t row) { return static_cast<std::int64_t>(row); });
  }
  confirmHeld_ = buttons.confirmDown;
  story_->dialogue().press(keys, confirmHeld_);
}

bool StoryTextbox::press(const StoryPress& press) {
  game::story::Dialogue& dialogue = story_->dialogue();
  const StoryInput input = display_.shown ? storyInputOf(dialogue.input()) : StoryInput::None;
  const auto keys = storyKeysOf(press, input, dialogue.optionCount());
  if (!keys) {
    core::logDebug("[dialogue] {} refused: the box waits for {}",
                   contract::commandName(storyCommandOf(press.key)),
                   input == StoryInput::None ? "nothing" : storyInputName(input));
    return true;
  }
  dialogue.press(*keys, confirmHeld_);
  return true;
}

void StoryTextbox::update(const FieldFeature& scene, const assets::DigimonTable* species) {
  publishView(scene, species);
  // Every frame, not with the view: a sized box's page stops waiting with no change to its view.
  const game::story::Dialogue& dialogue = story_->dialogue();
  ui_->setSetting(StoryInputSetting,
                  std::string{storyInputName(display_.shown ? storyInputOf(dialogue.input())
                                                            : StoryInput::None)});
  ui_->setSetting(StoryPageSetting, static_cast<double>(dialogue.pagesShown()));
}

void StoryTextbox::publishView(const FieldFeature& scene, const assets::DigimonTable* species) {
  const DialogueView& view = story_->dialogue().view();
  if (display_.published == view.revision) {
    return;
  }
  display_.published = view.revision;
  const std::vector<TextRow> rows = text_.rowsOf(view, scene, species);
  const auto& rules = story_->dialogue().rules();
  const double opening = rules.openFrames > 0 ? static_cast<double>(view.openingFrame) /
                                                    static_cast<double>(rules.openFrames)
                                              : 1.0;
  const bool named = view.speaker.kind != SpeakerKind::None;
  const TextboxLook look{
      .open = view.open,
      .speech = view.kind == game::story::BoxKind::Speech,
      .columns = view.columns,
      .rows = view.rows,
      .opening = opening,
      .origin = originOf(view, scene),
      .prompt = view.waitingForConfirm,
      .cursorRow = view.cursor ? std::optional<std::size_t>{static_cast<std::size_t>(*view.cursor) +
                                                            (named ? 1U : 0U)}
                               : std::nullopt,
      .cursorColumns = view.cursor ? std::optional<std::size_t>{longestRow(rows, named ? 1U : 0U)}
                                   : std::nullopt,
      .top = false,
      .speaker = named && !rows.empty() ? joinedRuns(rows.front()) : std::string{},
      .speakerKind = speakerKindName(view.speaker.kind),
      .options = static_cast<std::size_t>(story_->dialogue().optionCount()),
      .firstOption = named ? 1U : 0U,
  };
  screens::publish(*ui_, textboxSettings(look, rows), TextboxRevisionSetting);
  if (display_.staleRevision && *display_.staleRevision != view.revision) {
    display_.staleRevision.reset();
  }
  const bool shown = view.open && !display_.covered && !display_.aside && !display_.staleRevision;
  if (shown != display_.shown) {
    display_.shown = shown;
    if (shown) {
      ui_->show(StoryTextboxDocument);
    } else {
      ui_->hide(StoryTextboxDocument);
    }
  }
}

void StoryTextbox::cover(bool covered) {
  if (covered == display_.covered) {
    return;
  }
  display_.covered = covered;
  if (covered) {
    display_.staleRevision.reset();
  } else {
    display_.staleRevision = story_->dialogue().view().revision;
  }
  // The next update shows or hides the box again.
  display_.published.reset();
}

void StoryTextbox::putAside(bool aside) {
  if (std::exchange(display_.aside, aside) != aside) {
    display_.published.reset();
  }
}

} // namespace dwe::app
