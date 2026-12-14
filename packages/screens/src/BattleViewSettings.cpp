#include <BattleView.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::screens {
namespace {

// The setting a document reads when a number has no value (no revive countdown).
constexpr double NoValue = -1.0;
// The fields of the lists' entries.
constexpr std::string_view NameField = "name";
constexpr std::string_view HpField = "hp";
constexpr std::string_view MaxHpField = "max_hp";
constexpr std::string_view MpField = "mp";
constexpr std::string_view MaxMpField = "max_mp";
constexpr std::string_view FaintedField = "fainted";
constexpr std::string_view HpBarField = "hp_bar";
constexpr std::string_view StatusField = "status";
constexpr std::string_view ReviveSecondsField = "revive_seconds";
constexpr std::string_view IdField = "id";
constexpr std::string_view TagField = "tag";
constexpr std::string_view TargetedField = "targeted";
constexpr std::string_view QueuedField = "queued";
constexpr std::string_view OrderField = "order";
constexpr std::string_view ThrowTargetField = "throw_target";
constexpr std::string_view CommandField = "command";
constexpr std::string_view LabelField = "label";
constexpr std::string_view AvailableField = "available";
constexpr std::string_view CurrentField = "current";
constexpr std::string_view IconField = "icon";
constexpr std::string_view MpCostField = "mp_cost";
constexpr std::string_view ProblemField = "problem";
constexpr std::string_view AreaField = "area";
constexpr std::string_view FriendlyFireField = "friendly_fire";
constexpr std::string_view IconImageField = "icon_image";

double secondsValue(const std::optional<std::int32_t>& seconds) {
  return seconds ? static_cast<double>(*seconds) : NoValue;
}

void addFighter(ScreenSettings& settings, std::size_t index, const FighterView& fighter,
                std::string_view list) {
  const auto add = [&](std::string_view field, ui::UiValue value) {
    settings.push_back({.name = listEntryName(list, index, field), .value = std::move(value)});
  };
  add(NameField, fighter.nameKey);
  add(HpField, static_cast<double>(fighter.hp));
  add(MaxHpField, static_cast<double>(fighter.maxHp));
  add(MpField, static_cast<double>(fighter.mp));
  add(MaxMpField, static_cast<double>(fighter.maxMp));
  add(FaintedField, fighter.fainted);
  add(HpBarField, fighter.hpBarShown);
  add(StatusField, fighter.statusKey);
  if (list == BattleAllyList) {
    add(ReviveSecondsField, secondsValue(fighter.reviveSeconds));
    add(OrderField, fighter.orderKey);
    add(ThrowTargetField, fighter.throwTarget);
    return;
  }
  add(IdField, static_cast<double>(fighter.id));
  add(TagField, fighter.tag);
  add(TargetedField, fighter.targeted);
  add(QueuedField, fighter.queued);
}

void addCommand(ScreenSettings& settings, std::size_t index, const CommandEntry& entry) {
  const auto add = [&](std::string_view field, ui::UiValue value) {
    settings.push_back(
        {.name = listEntryName(BattleMenuList, index, field), .value = std::move(value)});
  };
  add(CommandField, static_cast<double>(entry.command));
  add(LabelField, entry.labelKey);
  add(AvailableField, entry.available);
  add(CurrentField, entry.current);
  add(IconField, entry.icon);
  add(MpCostField, static_cast<double>(entry.mpCost));
  add(ProblemField, entry.problemKey);
  add(AreaField, entry.area);
  add(FriendlyFireField, entry.friendlyFire);
  add(IconImageField, entry.iconImage);
}

void addFighters(ScreenSettings& settings, std::string_view list,
                 const std::vector<FighterView>& fighters) {
  settings.push_back({.name = listCountName(list), .value = static_cast<double>(fighters.size())});
  for (std::size_t index = 0; index < fighters.size(); ++index) {
    addFighter(settings, index, fighters[index], list);
  }
}

void addFinisher(ScreenSettings& settings, const FinisherGauge& finisher) {
  settings.push_back({.name = std::string{FinisherProgressSetting},
                      .value = static_cast<double>(finisher.progress)});
  settings.push_back(
      {.name = std::string{FinisherGoalSetting}, .value = static_cast<double>(finisher.goal)});
  settings.push_back({.name = std::string{FinisherReadySetting}, .value = finisher.ready});
  settings.push_back({.name = std::string{FinisherChargingSetting}, .value = finisher.charging});
  settings.push_back(
      {.name = std::string{FinisherChargeSetting}, .value = static_cast<double>(finisher.charge)});
}

void addFolderQueue(ScreenSettings& settings, const BattleView::Folder& folder) {
  settings.push_back(
      {.name = listCountName(FolderQueueList), .value = static_cast<double>(folder.queue.size())});
  for (std::size_t index = 0; index < folder.queue.size(); ++index) {
    settings.push_back(
        {.name = listEntryName(FolderQueueList, index, "move"), .value = folder.queue[index]});
    settings.push_back({.name = listEntryName(FolderQueueList, index, "target"),
                        .value = folder.queueTargets[index]});
    settings.push_back({.name = listEntryName(FolderQueueList, index, "tag"),
                        .value = folder.queueTargetTags[index]});
  }
}

void addFolder(ScreenSettings& settings, const std::optional<BattleView::Folder>& shown) {
  settings.push_back({.name = std::string{FolderActiveSetting}, .value = shown.has_value()});
  const BattleView::Folder folder = shown.value_or(BattleView::Folder{});
  settings.push_back({.name = std::string{FolderMoveSetting}, .value = folder.moveKey});
  settings.push_back({.name = std::string{FolderPhaseSetting}, .value = folder.phase});
  settings.push_back({.name = std::string{FolderPhasePercentSetting},
                      .value = static_cast<double>(folder.phasePercent)});
  addFolderQueue(settings, folder);
  settings.push_back(
      {.name = std::string{FolderBarSetting}, .value = static_cast<double>(folder.bar)});
  settings.push_back(
      {.name = std::string{FolderBarMaxSetting}, .value = static_cast<double>(folder.barMax)});
  settings.push_back({.name = std::string{FolderBrokenSetting}, .value = folder.broken});
  settings.push_back({.name = std::string{FolderTargetSetting}, .value = folder.targetKey});
  settings.push_back({.name = std::string{FolderNoticeSetting}, .value = folder.notice.key});
  settings.push_back(
      {.name = std::string{FolderNoticeMoveSetting}, .value = folder.notice.moveKey});
  settings.push_back(
      {.name = std::string{FolderNoticeReasonSetting}, .value = folder.notice.reasonKey});
  settings.push_back({.name = std::string{FolderNoticeBySetting}, .value = folder.notice.byKey});
  settings.push_back(
      {.name = std::string{FolderActiveTargetSetting}, .value = folder.activeTargetKey});
  settings.push_back(
      {.name = std::string{FolderActiveTagSetting}, .value = folder.activeTargetTag});
  settings.push_back({.name = std::string{FolderTargetTagSetting}, .value = folder.targetTag});
  settings.push_back({.name = std::string{FolderStanceSetting}, .value = folder.stance});
  settings.push_back({.name = std::string{FolderBrokenSecondsSetting},
                      .value = static_cast<double>(folder.brokenSeconds)});
  settings.push_back({.name = std::string{FolderStanceDelaySecondsSetting},
                      .value = static_cast<double>(folder.stanceDelaySeconds)});
  settings.push_back({.name = std::string{FolderCommittedSetting}, .value = folder.committed});
}

void addNames(ScreenSettings& settings, std::string_view list,
              const std::vector<std::string>& keys) {
  settings.push_back({.name = listCountName(list), .value = static_cast<double>(keys.size())});
  for (std::size_t index = 0; index < keys.size(); ++index) {
    settings.push_back({.name = listEntryName(list, index, "name"), .value = keys[index]});
  }
}

} // namespace

ScreenSettings settingsOf(const BattleView& view) {
  ScreenSettings settings;
  addFighters(settings, BattleFighterList, view.fighters);
  addFighters(settings, BattleAllyList, view.allies);
  settings.push_back(
      {.name = listCountName(BattleMenuList), .value = static_cast<double>(view.menu.size())});
  for (std::size_t index = 0; index < view.menu.size(); ++index) {
    addCommand(settings, index, view.menu[index]);
  }
  addFinisher(settings, view.finisher);
  settings.push_back(
      {.name = std::string{ReviveSecondsSetting}, .value = secondsValue(view.reviveSeconds)});
  settings.push_back(
      {.name = std::string{MatchSecondsSetting}, .value = secondsValue(view.matchSeconds)});
  settings.push_back({.name = std::string{BagAvailableSetting}, .value = view.bagAvailable});
  settings.push_back({.name = std::string{BagOpenSetting}, .value = view.bagOpen});
  settings.push_back({.name = std::string{ItemInFlightSetting}, .value = view.itemInFlight});
  addFolder(settings, view.folder);
  settings.push_back({.name = std::string{WeatherKindSetting}, .value = view.weather.kind});
  addNames(settings, WeatherUpList, view.weather.upKeys);
  addNames(settings, WeatherDownList, view.weather.downKeys);
  return settings;
}

} // namespace dwe::screens
