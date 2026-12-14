#include "autotest/Conditions.hpp"

#include <CoreMessage.hpp>
#include <CoreNumberText.hpp>
#include <FieldParts.hpp>
#include <Fishing.hpp>
#include <PartnerStatusView.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <system_error>
#include <utility>
#include <variant>

#include "autotest/StepNames.hpp"
#include "common.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

// The field's own value a route can read as a setting: how many times two characters stood in
// each other (OverlapWatch::episodes).
constexpr std::string_view FieldOverlapsSetting = "field.overlaps";
// The story's state a route can read as settings: story.trigger.<n> is true or false and
// story.var.<n> the variable's value, as the original's script state keeps them.
constexpr std::string_view StoryTriggerSetting = "story.trigger.";
constexpr std::string_view StoryVariableSetting = "story.var.";
// Whether an NPC is on the map now, by its script id: field.npc.<id> is true or false (the story
// puts some only now and then, such as the swamp's Otamamon).
constexpr std::string_view FieldNpcSetting = "field.npc.";
// How many files the saves folder holds (--saves), its subfolders included: a game played without
// saving must leave it empty.
constexpr std::string_view SavesFilesSetting = "saves.files";
// Whether confirm now hooks the fish on the bobber.
constexpr std::string_view FishingStrikeSetting = "fishing.strike";
// The rod's step, by name: off, aiming, winding_up, waiting, hooked...
constexpr std::string_view FishingRodSetting = "fishing.rod";
constexpr std::array<std::string_view, 17> RodStateNames{
    "off",        "to_player", "choosing_bait", "readying", "to_bobber",  "aiming",
    "winding_up", "flying",    "waiting",       "hooked",   "reeling",    "landing",
    "ending",     "line_cut",  "hook_lost",     "snagged",  "sea_serpent"};
// Whether an element of a document has a class: has_class.<document>#<element>.<class> is true or
// false, as which tab a page shows (has_class.partner_menu#tab-tech.selected).
constexpr std::string_view HasClassSetting = "has_class.";

std::string_view truth(bool value) {
  return value ? "true" : "false";
}

std::optional<std::int32_t> wholeNumber(std::string_view digits) {
  std::int32_t number = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
  if (error != std::errc{} || end != digits.data() + digits.size()) {
    return std::nullopt;
  }
  return number;
}

std::optional<std::string> storySettingText(const game::story::StoryState& story,
                                            std::string_view name) {
  const bool trigger = name.starts_with(StoryTriggerSetting);
  if (!trigger && !name.starts_with(StoryVariableSetting)) {
    return std::nullopt;
  }
  const std::optional<std::int32_t> number =
      wholeNumber(name.substr(trigger ? StoryTriggerSetting.size() : StoryVariableSetting.size()));
  if (!number) {
    return std::nullopt;
  }
  if (trigger) {
    const core::Result<bool> set = story.trigger(*number);
    return set ? std::optional<std::string>{truth(*set)} : std::nullopt;
  }
  const core::Result<std::int32_t> value = story.variable(*number);
  return value ? std::optional<std::string>{std::to_string(*value)} : std::nullopt;
}

std::optional<std::string> fieldNpcText(const FieldFeature& scene, std::string_view name) {
  if (!name.starts_with(FieldNpcSetting)) {
    return std::nullopt;
  }
  const std::optional<std::int32_t> scriptId = wholeNumber(name.substr(FieldNpcSetting.size()));
  if (!scriptId) {
    return std::nullopt;
  }
  return std::string{truth(static_cast<bool>(scene.field().npcs().roster().positionOf(*scriptId)))};
}

std::size_t savesFiles(const std::optional<std::filesystem::path>& folder) {
  std::error_code error;
  if (!folder || !std::filesystem::is_directory(*folder, error)) {
    return 0;
  }
  std::size_t files = 0;
  for (std::filesystem::recursive_directory_iterator it{*folder, error}, end; !error && it != end;
       it.increment(error)) {
    if (it->is_regular_file(error)) {
      ++files;
    }
  }
  return files;
}

std::optional<std::string> hasClassText(const ui::UiInspection& ui, std::string_view name) {
  if (!name.starts_with(HasClassSetting)) {
    return std::nullopt;
  }
  const std::string_view rest = name.substr(HasClassSetting.size());
  const std::size_t hash = rest.find('#');
  const std::size_t dot = rest.rfind('.');
  if (hash == std::string_view::npos || dot == std::string_view::npos || dot < hash) {
    return std::nullopt;
  }
  return std::string{truth(ui.elementHasClass(
      rest.substr(0, hash), rest.substr(hash + 1, dot - hash - 1), rest.substr(dot + 1)))};
}

// The settings the game itself answers, before the partner's status and the UI's.
std::optional<std::string> gameSetting(const AutotestHost& host, std::string_view name) {
  if (std::optional<std::string> hasClass = hasClassText(*host.ui, name)) {
    return hasClass;
  }
  if (name == SavesFilesSetting) {
    return std::to_string(savesFiles(host.saves));
  }
  if (name == FishingRodSetting) {
    const auto state =
        host.fishing != nullptr ? static_cast<std::size_t>(host.fishing->state()) : 0U;
    return std::string{state < RodStateNames.size() ? RodStateNames[state] : RodStateNames[0]};
  }
  if (name == FishingStrikeSetting) {
    return std::string{truth(host.fishing != nullptr && game::fishing::strikeLands(*host.fishing))};
  }
  if (name == FieldOverlapsSetting && host.scene != nullptr) {
    return std::to_string(host.scene->field().actors().spacing().watch().episodes());
  }
  if (host.scene != nullptr) {
    if (std::optional<std::string> npc = fieldNpcText(*host.scene, name)) {
      return npc;
    }
  }
  if (host.story != nullptr) {
    return storySettingText(*host.story, name);
  }
  return std::nullopt;
}

// Whether the partner's live status lists a condition, by its key.
bool partnerHas(const AutotestHost& host, std::string_view key) {
  if (host.partner == nullptr) {
    return false;
  }
  return std::ranges::any_of(*host.partner, [key](const screens::ScreenSetting& setting) {
    const auto* text = std::get_if<std::string>(&setting.value);
    return setting.name.starts_with(screens::PartnerConditionList) && text != nullptr &&
           *text == key;
  });
}

// The parts of the condition on the UI, which also hold at the title screen.
std::string unmetInUi(const AutotestHost& host, const AutotestCondition& until) {
  std::string unmet;
  if (until.menuOpen && host.ui->isVisible(MenuDocument) != *until.menuOpen) {
    unmet = *until.menuOpen ? "the menu is closed" : "the menu is open";
  } else if (until.shown && !host.ui->isVisible(*until.shown)) {
    unmet = std::format("{} is not shown", *until.shown);
  } else if (until.hidden && host.ui->isVisible(*until.hidden)) {
    unmet = std::format("{} is still shown", *until.hidden);
  } else if (until.partnerHas && !partnerHas(host, *until.partnerHas)) {
    unmet = std::format("the partner is not {}", *until.partnerHas);
  } else if (until.setting &&
             autotestSetting(host, until.setting->first) != until.setting->second) {
    unmet = std::format("{} is {}, not {}", until.setting->first,
                        autotestSetting(host, until.setting->first), until.setting->second);
  }
  return unmet;
}

bool hasCondition(const AutotestCondition& until) {
  return until.map.has_value() || until.partnerWithin.has_value() || until.playerNear.has_value() ||
         until.menuOpen.has_value() || until.mapNameShown.has_value() || until.shown.has_value() ||
         until.hidden.has_value() || until.partnerHas.has_value() || until.setting.has_value() ||
         until.partnerModel.has_value();
}

// The parts of the condition on the field, which only hold while a game is played.
std::string unmetInField(const FieldFeature& scene, const AutotestCondition& until) {
  const game::field::Field& field = scene.field();
  const glm::vec3 player = field.actors().host().state().position;
  if (until.mapNameShown) {
    if (field.transition().mapNameShown() != std::optional<std::string_view>{*until.mapNameShown}) {
      return core::formatMessage(messages::MapNameNotShown, *until.mapNameShown);
    }
  } else if (field.transition().mapChangePending()) {
    return "a map change is pending";
  } else if (until.map && field.terrain().mapId() != *until.map) {
    return std::format("the map is {}, not {}", field.terrain().mapId(), *until.map);
  } else if (until.partnerWithin &&
             groundDistance(player, field.actors().partner().state().position) >
                 *until.partnerWithin) {
    return std::format("the partner is farther than {:.0f}", *until.partnerWithin);
  } else if (until.playerNear && std::hypot(player.x - until.playerNear->x,
                                            player.z - until.playerNear->y) > until.playerRadius) {
    return std::format("the player is not within {:.0f} of ({:.0f}, {:.0f})", until.playerRadius,
                       until.playerNear->x, until.playerNear->y);
  } else if (until.partnerModel &&
             scene.parts().actors.speciesModels.partnerModel().str() != *until.partnerModel) {
    return std::format("the partner is drawn as {}, not {}",
                       scene.parts().actors.speciesModels.partnerModel().str(),
                       *until.partnerModel);
  }
  return {};
}

} // namespace

std::string autotestSetting(const AutotestHost& host, std::string_view name) {
  if (std::optional<std::string> value = gameSetting(host, name)) {
    return *std::move(value);
  }
  if (host.partner != nullptr) {
    const auto found = std::ranges::find(*host.partner, name, &screens::ScreenSetting::name);
    if (found != host.partner->end()) {
      return ui::valueText(found->value);
    }
  }
  return ui::valueText(host.ui->setting(name));
}

std::string unmetCondition(const AutotestHost& host, const AutotestCondition& until) {
  if (!hasCondition(until)) {
    return {};
  }
  if (host.scene == nullptr) {
    if (until.mapNameShown || until.map || until.partnerWithin || until.playerNear ||
        until.partnerModel) {
      return std::string{messages::NoGame};
    }
    return unmetInUi(host, until);
  }
  std::string unmet = unmetInField(*host.scene, until);
  return unmet.empty() ? unmetInUi(host, until) : unmet;
}

bool movedAsAsked(std::string_view before, std::string_view now, std::string_view asked) {
  if (asked == ChangedAtAll) {
    return before != now;
  }
  double from = 0.0;
  double to = 0.0;
  const auto [fromEnd, fromError] =
      core::fromChars(before.data(), before.data() + before.size(), from);
  const auto [toEnd, toError] = core::fromChars(now.data(), now.data() + now.size(), to);
  if (fromError != std::errc{} || toError != std::errc{}) {
    return false;
  }
  return asked == ChangedUp ? to > from : to < from;
}

bool inRange(std::string_view text, AutotestRange range) {
  double number = 0.0;
  const auto [end, error] = core::fromChars(text.data(), text.data() + text.size(), number);
  return error == std::errc{} && end == text.data() + text.size() && number >= range.low &&
         number <= range.high;
}

std::string whereThePlayerIs(const FieldFeature* scene) {
  if (scene == nullptr) {
    return "at the title screen";
  }
  const game::field::Field& field = scene->field();
  const glm::vec3 player = field.actors().host().state().position;
  return std::format("map {}, player at ({:.0f}, {:.0f}), partner {:.0f} away",
                     field.terrain().mapId(), player.x, player.z,
                     groundDistance(player, field.actors().partner().state().position));
}

float groundDistance(glm::vec3 a, glm::vec3 b) {
  return std::hypot(a.x - b.x, a.z - b.z);
}

} // namespace dwe::app
