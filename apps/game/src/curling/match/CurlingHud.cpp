#include "CurlingHud.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>

#include "recruit_bar.hpp"

namespace dwe::app {

namespace {

// The HUD document's settings (ui/curling_hud/logic.lua).
constexpr std::array<std::array<std::string_view, 2>, 2> ScoreSettings{{
    {"curling_hud.score_0_tens", "curling_hud.score_0_units"},
    {"curling_hud.score_1_tens", "curling_hud.score_1_units"},
}};
constexpr std::string_view SecondOpponentSetting = "curling_hud.second";
constexpr std::string_view CurlingReadySetting = "curling_hud.ready";
constexpr std::string_view GaugeTeamSetting = "curling_hud.gauge_team";
constexpr std::string_view ChevronsSetting = "curling_hud.chevrons";
constexpr std::string_view HandTeamSetting = "curling_hud.hand_team";
constexpr std::string_view HandRowSetting = "curling_hud.hand_row";
constexpr std::string_view PromptSetting = "curling_hud.prompt";
// The recruit bar's revision (curling_recruit_bar.hpp): the document redraws it when it changes.
constexpr std::string_view RecruitRevisionSetting = "curling_recruit.revision";
// KAR_tickHintBox: the hint page's four lines (the speaker's name, then three), as text keys.
constexpr std::array<std::string_view, 4> HintSettings{
    "curling_hud.hint_name", "curling_hud.hint_1", "curling_hud.hint_2", "curling_hud.hint_3"};
// KAR_drawHintPagePenguinmon, KAR_drawHintPageMetalMamemon: the opponent's lines among the texts
// (KAR_D_8005AF58, KAR_D_8005B318), four a page.
constexpr std::string_view FirstOpponentLines = "kar.penguinmon_dialogue.{:04}";
constexpr std::string_view SecondOpponentLines = "kar.metalmamemon_dialogue.{:04}";
constexpr std::int32_t HintLines = 4;
constexpr double Hidden = -1.0;

// The first line of a hint page among the opponent's lines (KAR_D_8005B04C: the groups' pages one
// after the other).
std::int32_t hintLine(std::int32_t group, std::int32_t page) {
  std::int32_t pages = 0;
  for (std::int32_t index = 0; index < group; ++index) {
    pages += game::curling::HintPages.at(static_cast<std::size_t>(index));
  }
  return (pages + page - 1) * HintLines;
}

void showScores(ui::UiFrame& ui, const game::curling::HudView& hud) {
  for (std::size_t team = 0; team < ScoreSettings.size(); ++team) {
    for (std::size_t digit = 0; digit < 2; ++digit) {
      ui.setSetting(ScoreSettings.at(team).at(digit),
                    static_cast<double>(hud.scores.at(team).at(digit)));
    }
  }
}

void showHint(ui::UiFrame& ui, const game::curling::Match& match) {
  const auto hint = match.hint();
  const std::int32_t first = hint ? hintLine(hint->first, hint->second) : 0;
  for (std::size_t line = 0; line < HintSettings.size(); ++line) {
    std::string key;
    if (hint) {
      const std::int32_t at = first + static_cast<std::int32_t>(line);
      key = match.opponent() == game::curling::Opponent::Penguinmon
                ? std::format(FirstOpponentLines, at)
                : std::format(SecondOpponentLines, at);
    }
    ui.setSetting(HintSettings.at(line), key);
  }
}

} // namespace

void CurlingHud::open() {
  ui_->show(CurlingHudDocument, false);
}

void CurlingHud::update(const session::CurlingAdapter& curling) {
  const game::curling::Match* match = curling.match();
  if (match == nullptr) {
    return;
  }
  const game::curling::HudView hud = match->hud();
  showScores(*ui_, hud);
  ui_->setSetting(SecondOpponentSetting, hud.secondOpponent ? 1.0 : 0.0);
  ui_->setSetting(CurlingReadySetting, hud.ready ? 1.0 : 0.0);
  ui_->setSetting(GaugeTeamSetting, hud.gauge ? static_cast<double>(hud.gauge->team) : Hidden);
  ui_->setSetting(ChevronsSetting, hud.gauge ? static_cast<double>(hud.gauge->chevrons) : 0.0);
  ui_->setSetting(HandTeamSetting, hud.cursor ? static_cast<double>(hud.cursor->team) : Hidden);
  ui_->setSetting(HandRowSetting, hud.cursor ? static_cast<double>(hud.cursor->row) : 0.0);
  const std::optional<std::int32_t> option = match->promptOption();
  ui_->setSetting(PromptSetting, option ? static_cast<double>(*option) : Hidden);
  updateRecruitBar(curling);
  showHint(*ui_, *match);
}

void CurlingHud::close() {
  publishedRecruit_.reset();
  screens::publish(*ui_, settingsOf(CurlingRecruitView{}), RecruitRevisionSetting);
  ui_->hide(CurlingHudDocument);
}

void CurlingHud::updateRecruitBar(const session::CurlingAdapter& curling) {
  const game::curling::CurlingRules* rules = curling.rules();
  const CurlingRecruitView view =
      rules != nullptr ? curlingRecruitOf(curling.match(), *rules, recruitBarOn(*ui_))
                       : CurlingRecruitView{};
  if (publishedRecruit_ == view) {
    return;
  }
  screens::publish(*ui_, settingsOf(view), RecruitRevisionSetting);
  publishedRecruit_ = view;
}

} // namespace dwe::app
