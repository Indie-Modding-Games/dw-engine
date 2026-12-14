#include <BattleTextKeys.hpp>
#include <BattleView.hpp>
#include <LocalizationCatalog.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::screens {
namespace {

namespace battle = game::battle;

// The end box's lines the battle module has no key for: what a defeat takes and who joins the city.
constexpr std::string_view ItemLostTextKey = "battle.result.item_lost";
constexpr std::string_view LivesLostTextKey = "battle.result.lives_lost";
constexpr std::string_view RecruitJoinedTextKey = "battle.result.recruit_joined";
constexpr std::string_view WildEvolvedTextKey = "battle.result.wild_evolved";
// The original's marks the end box's lines join (main: BTL_STR_YELLOW, BTL_STR_WHITE_WAIT).
constexpr std::string_view Yellow = "{color:7}";
constexpr std::string_view WhiteWait = "{color:1}{wait}";
constexpr std::string_view NewRow = "{br}";
// battle_hud.c: BTL_appendMPBonusText ends with the percent and "%!#W" (main: BTL_STR_5..20,
// BTL_STR_MP_BONUS_PERCENT).
constexpr std::string_view MpBonusPercentTextKey = "battle.result.mp_bonus_percent";
// The fields of the end box's lines.
constexpr std::string_view NameField = "name";
constexpr std::string_view PartsField = "parts";
// The pieces of a line go to the document joined by this mark, which no key or mark holds.
constexpr char PartSeparator = '|';
constexpr std::string_view AmountField = "amount";
constexpr std::string_view SubjectField = "subject";
constexpr std::string_view MaxField = "max";
constexpr std::string_view ValueField = "value";

// battle_hud.c: BTL_appendCommandLearnedText: the message of the commands a brain's menu opened,
// "Listens to !" after it.
std::optional<EndMessage> commandMessageOf(battle::MenuEntry entry) {
  switch (entry) {
  case battle::MenuEntry::Attack:
    return EndMessage::GoAllTheWay;
  case battle::MenuEntry::Moderate:
    return EndMessage::KeepItDown;
  case battle::MenuEntry::Distance:
  case battle::MenuEntry::Change:
    return EndMessage::MoveAwayChangeTarget;
  case battle::MenuEntry::Defend:
    return EndMessage::PutUpWithIt;
  case battle::MenuEntry::Techniques:
    return EndMessage::SetTechnique;
  case battle::MenuEntry::Finisher:
  case battle::MenuEntry::Flee:
  case battle::MenuEntry::YourCall:
    break;
  }
  return std::nullopt;
}

EndLine originalLine(std::vector<std::string> parts) {
  return {.parts = std::move(parts), .nameKey = {}, .amount = 0, .subjectKey = {}};
}

EndLine engineLine(std::string_view key, std::string nameKey, std::int32_t amount) {
  return {.parts = {std::string{key}},
          .nameKey = std::move(nameKey),
          .amount = amount,
          .subjectKey = {}};
}

} // namespace

std::string endMessageKey(EndMessage message) {
  return localization::gameTextKey(BattleText, BattleMessagesBlock,
                                   static_cast<std::size_t>(message));
}

namespace {

// battle_ui.c: handleBattleEndBox joins the lines in this order: the items each enemy dropped, the
// injury, the commands the brain opened, the MP bonus and the move learned (battleMoveLearning
// shows the one it rolled, not the moves learned with it).
std::vector<EndLine> originalLines(const battle::BattleResult& result,
                                   const session::BattleAftermath& aftermath,
                                   const NameKeys& names) {
  std::vector<EndLine> lines;
  const std::string yellow{Yellow};
  for (const battle::Drop& drop : result.drops) {
    lines.push_back(
        originalLine({yellow, names.species(drop.species), endMessageKey(EndMessage::Dropped),
                      names.item(drop.item), std::string{WhiteWait}}));
  }
  // battle_hud.c: BTL_appendInjuredText: the partner's name in yellow, then «was injured».
  if (result.injured) {
    lines.push_back(originalLine(
        {yellow, names.species(result.partnerSpecies), endMessageKey(EndMessage::WasInjured)}));
  }
  if (!result.commandsLearned.empty()) {
    std::vector<std::string> parts;
    for (const battle::MenuEntry entry : result.commandsLearned) {
      const std::optional<EndMessage> message = commandMessageOf(entry);
      if (message && (parts.empty() || parts.back() != endMessageKey(*message))) {
        parts.push_back(endMessageKey(*message));
      }
    }
    if (!parts.empty()) {
      parts.push_back(endMessageKey(EndMessage::ListensTo));
      lines.push_back(originalLine(std::move(parts)));
    }
  }
  if (result.mpDiscountLearned > 0) {
    // battle_hud.c: BTL_appendMPBonusText: the US text has no row break and four rows less than it
    // counts, so the original cuts the row at the box's edge and then types what lies past the
    // text until a press finds an end; here it takes two rows (a fix, see the module's doc).
    EndLine line =
        originalLine({endMessageKey(EndMessage::MpConsumptionBonus), std::string{NewRow},
                      endMessageKey(EndMessage::ReducedBy), std::string{MpBonusPercentTextKey}});
    line.amount = result.mpDiscountLearned;
    lines.push_back(std::move(line));
  }
  if (!aftermath.learnedMoves.empty()) {
    lines.push_back(originalLine(
        {yellow, names.move(aftermath.learnedMoves.front()), endMessageKey(EndMessage::Learned)}));
  }
  return lines;
}

std::string joinedParts(const EndLine& line) {
  std::string parts;
  for (const std::string& part : line.parts) {
    if (!parts.empty()) {
      parts += PartSeparator;
    }
    parts += part;
  }
  return parts;
}

} // namespace

BattleEndView battleEndViewOf(const battle::BattleResult& result,
                              const session::BattleAftermath& aftermath, const NameKeys& names) {
  BattleEndView view{.outcomeKey = std::string{battle::outcomeTextKey(result.outcome)},
                     .lines = originalLines(result, aftermath, names),
                     .statGains = {},
                     .bits = result.bits};
  if (result.livesLost > 0) {
    view.lines.push_back(engineLine(LivesLostTextKey, {}, result.livesLost));
  }
  for (const game::inventory::Stack& lost : aftermath.itemsLost) {
    view.lines.push_back(engineLine(ItemLostTextKey, names.item(lost.item), lost.count));
  }
  if (aftermath.recruitJoined) {
    view.lines.push_back(
        engineLine(RecruitJoinedTextKey, names.species(*aftermath.recruitJoined), 0));
  }
  if (result.wildEvolved) {
    EndLine line = engineLine(WildEvolvedTextKey, names.species(result.wildEvolved->second), 0);
    line.subjectKey = names.species(result.wildEvolved->first);
    view.lines.push_back(std::move(line));
  }
  for (const game::partner::Stat stat : game::partner::AllStats) {
    view.statGains.at(static_cast<std::size_t>(stat)) = aftermath.statGains[stat];
    view.stats.at(static_cast<std::size_t>(stat)) = aftermath.statsBefore[stat];
  }
  return view;
}

ScreenSettings settingsOf(const BattleEndView& view) {
  ScreenSettings settings;
  settings.push_back({.name = std::string{BattleOutcomeSetting}, .value = view.outcomeKey});
  settings.push_back(
      {.name = listCountName(BattleEndList), .value = static_cast<double>(view.lines.size())});
  for (std::size_t index = 0; index < view.lines.size(); ++index) {
    const EndLine& line = view.lines[index];
    settings.push_back(
        {.name = listEntryName(BattleEndList, index, PartsField), .value = joinedParts(line)});
    settings.push_back(
        {.name = listEntryName(BattleEndList, index, NameField), .value = line.nameKey});
    settings.push_back({.name = listEntryName(BattleEndList, index, AmountField),
                        .value = static_cast<double>(line.amount)});
    settings.push_back(
        {.name = listEntryName(BattleEndList, index, SubjectField), .value = line.subjectKey});
  }
  for (std::size_t stat = 0; stat < view.statGains.size(); ++stat) {
    settings.push_back({.name = listEntryName(BattleGainList, stat, ValueField),
                        .value = static_cast<double>(view.statGains[stat])});
    settings.push_back({.name = listEntryName(BattleStatList, stat, ValueField),
                        .value = static_cast<double>(view.stats.at(stat))});
    settings.push_back({.name = listEntryName(BattleStatList, stat, MaxField),
                        .value = static_cast<double>(view.statMaxima.at(stat))});
  }
  settings.push_back(
      {.name = std::string{BattleBitsSetting}, .value = static_cast<double>(view.bits)});
  settings.push_back(
      {.name = std::string{BattleMoneySetting}, .value = static_cast<double>(view.money)});
  settings.push_back(
      {.name = std::string{BattleFrameSecondsSetting}, .value = 1.0 / battle::FramesPerSecond});
  settings.push_back({.name = std::string{BattleCountDelaySetting},
                      .value = static_cast<double>(view.countDelayFrames)});
  settings.push_back(
      {.name = std::string{BattleWaitSetting}, .value = static_cast<double>(view.waitFrames)});
  return settings;
}

} // namespace dwe::screens
