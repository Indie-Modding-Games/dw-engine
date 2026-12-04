#include "story/text/StoryTextbox.hpp"

#include <dwe/assets/map_document.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/partner_view.hpp>

#include <array>
#include <charconv>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include "field_scene.hpp"
#include "story/commands/StoryCommands.hpp"

namespace dwe::app {

namespace {

using game::story::DialogueView;
using game::story::Speaker;
using game::story::SpeakerKind;

// The placeholders of the script's text that name a table's entry by a story variable
// (script_textbox.c: showTextbox, codes 7, 8, 9, 0x11, 0x12; apps/docs/formats/texts.md).
struct VariableName {
  std::string_view prefix;
  std::string_view block;
};
constexpr std::array VariableNames{
    VariableName{.prefix = "digimon:pstat=", .block = screens::SpeciesNamesBlock},
    VariableName{.prefix = "move:pstat=", .block = screens::MoveNamesBlock},
    VariableName{.prefix = "item:pstat=", .block = screens::ItemNamesBlock},
    VariableName{.prefix = "bgm:pstat=", .block = "bgm_track_names"},
    VariableName{.prefix = "tournament:pstat=", .block = "tournament_names"},
};
constexpr std::string_view NumberPrefix = "num:pstat=";
constexpr std::string_view TamerTag = "tamer";
constexpr std::string_view PartnerTag = "partner";
// The shop's tally (script_textbox.c: showTextbox, code 0x10: intToStringSJIS(SHOP_VARIABLE, 5, 1),
// digits without leading blanks).
constexpr std::string_view ShopVariableTag = "shopvar";
// The player's name is the species table's first name until the game names the player
// (script_value.c: getSpeakerName, speaker 0xFD: DIGIMON_NAME(0)).
constexpr std::size_t PlayerNameSlot = 0;
// The special speakers' names (script_value.c: SPECIAL_SPEAKERS).
constexpr std::string_view SpecialSpeakersBlock = "special_speakers";

std::optional<std::int32_t> numberAfter(std::string_view tag, std::string_view prefix) {
  if (!tag.starts_with(prefix)) {
    return std::nullopt;
  }
  const std::string_view digits = tag.substr(prefix.size());
  std::int32_t value = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
  if (error != std::errc{} || end != digits.data() + digits.size()) {
    return std::nullopt;
  }
  return value;
}

// The character's record: the NPC on the map with that script id (script_value.c:
// scriptIdToEntityId), else the map's first record with it.
const assets::MapNpc* characterOf(const FieldScene& scene, std::int64_t script) {
  if (std::in_range<std::int32_t>(script)) {
    if (const assets::MapNpc* spawned =
            scene.field().npcs().recordOf(static_cast<std::int32_t>(script))) {
      return spawned;
    }
  }
  for (const assets::MapNpc& npc : scene.map().npcs) {
    if (npc.scriptId == script) {
      return &npc;
    }
  }
  return nullptr;
}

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

} // namespace

StoryTextbox::StoryTextbox(ui::Ui& ui, session::StoryAdapter& story,
                           const session::GameSession& session)
    : ui_{&ui}, story_{&story}, session_{&session} {}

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

bool StoryTextbox::handle(const ui::UiCommand& command) {
  if (!isStoryCommand(command.name)) {
    return false;
  }
  game::story::Dialogue& dialogue = story_->dialogue();
  const StoryInput input = shown_ ? storyInputOf(dialogue.input()) : StoryInput::None;
  const auto keys = storyKeysOf(command, input, dialogue.optionCount());
  if (!keys) {
    core::logDebug("[dialogue] {} refused: the box waits for {}", command.name,
                   input == StoryInput::None ? "nothing" : storyInputName(input));
    return true;
  }
  dialogue.press(*keys, confirmHeld_);
  return true;
}

void StoryTextbox::update(const FieldScene& scene, const assets::DigimonTable* species) {
  publishView(scene, species);
  // Every frame, not with the view: a sized box's page stops waiting with no change to its view.
  const game::story::Dialogue& dialogue = story_->dialogue();
  ui_->setSetting(
      StoryInputSetting,
      std::string{storyInputName(shown_ ? storyInputOf(dialogue.input()) : StoryInput::None)});
  ui_->setSetting(StoryPageSetting, static_cast<double>(dialogue.pagesShown()));
}

void StoryTextbox::publishView(const FieldScene& scene, const assets::DigimonTable* species) {
  const DialogueView& view = story_->dialogue().view();
  if (published_ == view.revision) {
    return;
  }
  published_ = view.revision;
  const std::vector<TextRow> rows = rowsOf(view, scene, species);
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
  if (staleRevision_ && *staleRevision_ != view.revision) {
    staleRevision_.reset();
  }
  const bool shown = view.open && !covered_ && !aside_ && !staleRevision_;
  if (shown != shown_) {
    shown_ = shown;
    if (shown_) {
      ui_->show(StoryTextboxDocument);
    } else {
      ui_->hide(StoryTextboxDocument);
    }
  }
}

void StoryTextbox::cover(bool covered) {
  if (covered == covered_) {
    return;
  }
  covered_ = covered;
  if (covered) {
    staleRevision_.reset();
  } else {
    staleRevision_ = story_->dialogue().view().revision;
  }
  // The next update shows or hides the box again.
  published_.reset();
}

void StoryTextbox::putAside(bool aside) {
  if (std::exchange(aside_, aside) != aside) {
    published_.reset();
  }
}

std::vector<TextRow> StoryTextbox::rowsOf(const DialogueView& view, const FieldScene& scene,
                                          const assets::DigimonTable* species) const {
  std::vector<TextRow> rows;
  if (!view.open || view.text.empty()) {
    return rows;
  }
  // script_textbox.c: showTextbox writes the speaker's name on the first row, in its colour.
  if (view.speaker.kind != SpeakerKind::None) {
    rows.push_back({TextRun{.text = speakerName(view.speaker, scene, species),
                            .color = nameColor(view.speaker)}});
  }
  appendPageRows(rows, pageText(view.text, species), spacesAfterNames(*ui_));
  return rows;
}

std::string StoryTextbox::speakerName(const Speaker& speaker, const FieldScene& scene,
                                      const assets::DigimonTable* species) const {
  const screens::NameKeys names{species, nullptr, nullptr};
  switch (speaker.kind) {
  case SpeakerKind::None:
    return {};
  case SpeakerKind::Player:
    return tamerName();
  case SpeakerKind::Partner:
    return partnerName(names);
  case SpeakerKind::Special:
    return localization::tr(
        screens::mainLabelKey(SpecialSpeakersBlock, static_cast<std::size_t>(speaker.number)));
  case SpeakerKind::Character:
    break;
  }
  // script_value.c: getSpeakerName names a character by its species.
  const assets::MapNpc* character = characterOf(scene, speaker.number);
  if (character == nullptr) {
    core::logDebug("[port:dialogue] getSpeakerName (script_value.c:60): character {} is not on "
                   "the map; no name",
                   speaker.number);
    return {};
  }
  return localization::tr(screens::mainLabelKey(screens::SpeciesNamesBlock,
                                                static_cast<std::size_t>(character->typeId)));
}

std::string StoryTextbox::tamerName() const {
  // script_value.c: getSpeakerName, speaker 0xFD: DIGIMON_NAME(0), the name the opening asked for.
  if (const std::string& name = session_->names().tamer; !name.empty()) {
    return name;
  }
  return localization::tr(screens::mainLabelKey(screens::SpeciesNamesBlock, PlayerNameSlot));
}

std::string StoryTextbox::partnerName(const screens::NameKeys& names) const {
  // PARTNER_ENTITY.name: the name the opening asked for, else the species'.
  if (std::string name = session_->partnerView().nickname; !name.empty()) {
    return name;
  }
  return localization::tr(names.species(session_->partnerView().species));
}

std::int64_t StoryTextbox::nameColor(const Speaker& speaker) const {
  const auto& rules = story_->dialogue().rules();
  switch (speaker.kind) {
  case SpeakerKind::Player:
    return rules.playerNameColor;
  case SpeakerKind::Partner:
    return rules.partnerNameColor;
  case SpeakerKind::Special:
    return rules.specialNameColor;
  case SpeakerKind::Character:
    return rules.characterNameColor;
  case SpeakerKind::None:
    break;
  }
  return PageColor;
}

std::string StoryTextbox::pageText(const std::string& key,
                                   const assets::DigimonTable* species) const {
  const std::string text = localization::tr(key, colorArguments());
  const screens::NameKeys names{species, nullptr, nullptr};
  // script_textbox.c: showTextbox writes the names and numbers the page's codes ask for.
  auto fill = [&](std::string_view tag) -> std::optional<std::string> {
    if (tag == TamerTag) {
      return endedName(tamerName());
    }
    if (tag == PartnerTag) {
      return endedName(partnerName(names));
    }
    if (tag == ShopVariableTag) {
      return std::to_string(story_->shopTally());
    }
    const auto readVariable = [&](std::int32_t variable) -> std::optional<std::size_t> {
      const auto value = story_->state().variable(variable);
      return value ? std::optional<std::size_t>{*value} : std::nullopt;
    };
    if (const auto variable = numberAfter(tag, NumberPrefix)) {
      const auto value = readVariable(*variable);
      return value ? std::optional<std::string>{std::to_string(*value)} : std::nullopt;
    }
    for (const VariableName& named : VariableNames) {
      if (const auto variable = numberAfter(tag, named.prefix)) {
        const auto value = readVariable(*variable);
        if (!value) {
          return std::nullopt;
        }
        return endedName(localization::tr(screens::mainLabelKey(named.block, *value)));
      }
    }
    // Money, merit and the tournaments' numbers come with their systems.
    core::logDebug("[port:dialogue] showTextbox (script_textbox.c:1054): {{{}}} is not filled yet",
                   tag);
    return std::nullopt;
  };
  std::string filled;
  filled.reserve(text.size());
  for (std::size_t at = 0; at < text.size(); ++at) {
    const std::size_t close = text[at] == '{' ? text.find('}', at + 1) : std::string::npos;
    if (close == std::string::npos) {
      filled += text[at];
      continue;
    }
    const std::string_view tag{text.data() + at + 1, close - at - 1};
    filled += fill(tag).value_or(std::string{text.substr(at, close - at + 1)});
    at = close;
  }
  return filled;
}

std::optional<glm::vec2> StoryTextbox::originOf(const DialogueView& view, const FieldScene& scene) {
  if (view.originPoint) {
    return scene.worldToWindowFraction(assets::toWorldPosition(
        glm::ivec3{static_cast<int>(view.originPoint->x), static_cast<int>(view.originPoint->y),
                   static_cast<int>(view.originPoint->z)}));
  }
  if (!view.originCharacter) {
    return std::nullopt;
  }
  const std::int64_t character = *view.originCharacter;
  if (character == game::story::PlayerSpeaker) {
    return scene.worldToWindowFraction(scene.field().player().position);
  }
  if (character == game::story::PartnerSpeaker) {
    return scene.worldToWindowFraction(scene.field().partner().position);
  }
  if (const assets::MapNpc* npc = characterOf(scene, character)) {
    return scene.worldToWindowFraction(assets::toWorldPosition(npc->position));
  }
  return std::nullopt;
}

} // namespace dwe::app
