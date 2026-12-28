#include "story/text/StoryPageText.hpp"

#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <LocalizationCatalog.hpp>
#include <PartnerView.hpp>

#include <array>
#include <charconv>
#include <system_error>
#include <utility>

#include "card_market/CollectorText.hpp"

namespace dwe::app {

namespace {

using game::story::DialogueView;
using game::story::Speaker;
using game::story::SpeakerKind;

// The placeholders of the script's text that name a table's entry by a story variable
// (script_textbox.c: showTextbox, codes 7, 8, 9, 0x11, 0x12; docs/formats/texts.md).
struct VariableName {
  std::string_view prefix;
  std::string_view block;
};
constexpr std::array VariableNames{
    VariableName{.prefix = "move:pstat=", .block = screens::MoveNamesBlock},
    VariableName{.prefix = "item:pstat=", .block = screens::ItemNamesBlock},
    VariableName{.prefix = "bgm:pstat=", .block = "bgm_track_names"},
    VariableName{.prefix = "tournament:pstat=", .block = "tournament_names"},
};
constexpr std::string_view NumberPrefix = "num:pstat=";
constexpr std::string_view SpeciesVariablePrefix = "digimon:pstat=";
constexpr std::string_view TamerTag = "tamer";
constexpr std::string_view PartnerTag = "partner";
// The shop's tally (script_textbox.c: showTextbox, code 0x10: intToStringSJIS(SHOP_VARIABLE, 5, 1),
// digits without leading blanks).
constexpr std::string_view ShopVariableTag = "shopvar";
// The special speakers' names (script_value.c: SPECIAL_SPEAKERS).
constexpr std::string_view SpecialSpeakersBlock = "special_speakers";
// A wild stand-in's line: the script's is the cry of the species whose place it took.
constexpr std::string_view StandInCry = "...!";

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

bool standInSpeaks(const Speaker& speaker, const FieldFeature& scene) {
  if (speaker.kind != SpeakerKind::Character) {
    return false;
  }
  const assets::MapNpc* character = storyCharacterOf(scene, speaker.number);
  return character != nullptr && character->standIn;
}

} // namespace

const assets::MapNpc* storyCharacterOf(const FieldFeature& scene, std::int64_t script) {
  if (std::in_range<std::int32_t>(script)) {
    if (const assets::MapNpc* spawned =
            scene.field().npcs().roster().recordOf(static_cast<std::int32_t>(script))) {
      return spawned;
    }
  }
  for (const assets::MapNpc& npc : scene.queries().map().npcs) {
    if (npc.scriptId == script) {
      return &npc;
    }
  }
  return nullptr;
}

std::vector<TextRow> StoryPageText::rowsOf(const DialogueView& view, const FieldFeature& scene,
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
  appendPageRows(rows,
                 standInSpeaks(view.speaker, scene) ? std::string{StandInCry}
                                                    : pageText(view.text, species),
                 spacesAfterNames(*ui_));
  return rows;
}

std::string StoryPageText::speakerName(const Speaker& speaker, const FieldFeature& scene,
                                       const assets::DigimonTable* species) const {
  const screens::NameKeys names{species, nullptr, nullptr};
  switch (speaker.kind) {
  case SpeakerKind::None:
    return {};
  case SpeakerKind::Player:
    return tamerName(names);
  case SpeakerKind::Partner:
    return partnerName(names);
  case SpeakerKind::Special:
    return localization::tr(
        screens::mainLabelKey(SpecialSpeakersBlock, static_cast<std::size_t>(speaker.number)));
  case SpeakerKind::Character:
    break;
  }
  // script_value.c: getSpeakerName names a character by its species.
  const assets::MapNpc* character = storyCharacterOf(scene, speaker.number);
  if (character == nullptr) {
    core::logDebug("[port:dialogue] getSpeakerName (script_value.c:60): character {} is not on "
                   "the map; no name",
                   speaker.number);
    return {};
  }
  const std::string key =
      character->standIn ? std::string{} : names.originalSpecies(character->typeId);
  if (!key.empty()) {
    return localization::tr(key);
  }
  // A species a pack adds has no original number, and a stand-in goes by its own name.
  return character->digimon ? localization::tr(names.species(*character->digimon)) : std::string{};
}

std::string StoryPageText::tamerName(const screens::NameKeys& names) const {
  // script_value.c: getSpeakerName, speaker 0xFD: DIGIMON_NAME(0), the name the opening asked for.
  if (const std::string& name = session_->progress().names().tamer; !name.empty()) {
    return name;
  }
  return localization::tr(names.playerDefault());
}

std::string StoryPageText::partnerName(const screens::NameKeys& names) const {
  // PARTNER_ENTITY.name: the name the opening asked for, else the species'.
  if (std::string name = session_->care().partnerView().nickname; !name.empty()) {
    return name;
  }
  return localization::tr(names.species(session_->care().partnerView().species));
}

std::int64_t StoryPageText::nameColor(const Speaker& speaker) const {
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

std::string StoryPageText::pageText(const std::string& key,
                                    const assets::DigimonTable* species) const {
  const std::string text = localization::tr(key, colorArguments());
  const screens::NameKeys names{species, nullptr, nullptr};
  std::string filled;
  filled.reserve(text.size());
  for (std::size_t at = 0; at < text.size(); ++at) {
    const std::size_t close = text[at] == '{' ? text.find('}', at + 1) : std::string::npos;
    if (close == std::string::npos) {
      filled += text[at];
      continue;
    }
    const std::string_view tag{text.data() + at + 1, close - at - 1};
    filled += fill(tag, names).value_or(std::string{text.substr(at, close - at + 1)});
    at = close;
  }
  return filled;
}

// script_textbox.c: showTextbox writes the names and numbers the page's codes ask for.
std::optional<std::string> StoryPageText::fill(std::string_view tag,
                                               const screens::NameKeys& names) const {
  if (tag == TamerTag) {
    return endedName(tamerName(names));
  }
  if (tag == PartnerTag) {
    return endedName(partnerName(names));
  }
  if (tag == ShopVariableTag) {
    return std::to_string(story_->shopTally());
  }
  if (const auto number = numberAfter(tag, NumberPrefix)) {
    return variable(*number).transform([](std::size_t value) { return std::to_string(value); });
  }
  if (const auto number = numberAfter(tag, SpeciesVariablePrefix)) {
    return variable(*number).transform([&](std::size_t value) {
      return endedName(localization::tr(names.originalSpecies(static_cast<std::int64_t>(value))));
    });
  }
  for (const VariableName& named : VariableNames) {
    if (const auto number = numberAfter(tag, named.prefix)) {
      return variable(*number).transform([&](std::size_t value) {
        return endedName(localization::tr(screens::mainLabelKey(named.block, value)));
      });
    }
  }
  if (market_ != nullptr && market_->active()) {
    if (const auto card = collectorCard(market_->rules(), tag)) {
      return endedName(localization::tr(duelCardNameKey(*card)));
    }
  }
  // Money, merit and the tournaments' numbers come with their systems.
  core::logDebug("[port:dialogue] showTextbox (script_textbox.c:1054): {{{}}} is not filled yet",
                 tag);
  return std::nullopt;
}

std::optional<std::size_t> StoryPageText::variable(std::int32_t number) const {
  const auto value = story_->state().variable(number);
  return value ? std::optional<std::size_t>{*value} : std::nullopt;
}

} // namespace dwe::app
