#include <CollectionRecord.hpp>
#include <CoreLog.hpp>
#include <StoryAdapter.hpp>
#include <TableMedals.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <format>
#include <utility>

#include "progress_messages.hpp"

namespace dwe::session {

namespace {

bool numbered(const game::story::MedalRules& rules, const assets::MedalEntry& medal) {
  return !medal.added && medal.index >= 0 && medal.index < rules.medalLimit;
}

} // namespace

void TableMedals::load(const assets::VirtualFileSystem* files) {
  table_.reset();
  awarded_.clear();
  tierNotices_.clear();
  if (files == nullptr) {
    return;
  }
  auto table = assets::loadMedalTable(*files);
  if (!table) {
    core::logWarning(
        "{}", core::formatMessage(progress_messages::MedalTableUnread, table.error().message));
    return;
  }
  table_ = std::move(*table);
  if (!table_) {
    return;
  }
  for (std::size_t at = 0; at < table_->medals.size(); ++at) {
    const assets::MedalEntry& medal = table_->medals[at];
    if (!medal.award) {
      continue;
    }
    auto conditions = game::collections::parseAwardConditions(*medal.award, medal.id);
    if (!conditions) {
      core::logWarning("{}", core::formatMessage(progress_messages::MedalAwardUnread, medal.id,
                                                 conditions.error().message));
      continue;
    }
    awarded_.push_back({.medal = at, .conditions = std::move(*conditions)});
  }
}

bool TableMedals::holds(const StoryAdapter* story, const CollectionRecord* record,
                        const game::story::MedalRules& rules,
                        const assets::MedalEntry& medal) const {
  if (numbered(rules, medal)) {
    return story != nullptr &&
           game::story::hasMedal(story->state(), rules, medal.index).value_or(false);
  }
  return record != nullptr && record->holdsMedal(medal.id);
}

std::int32_t TableMedals::heldCount(const StoryAdapter* story, const CollectionRecord* record,
                                    const game::story::MedalRules& rules) const {
  if (!table_) {
    return 0;
  }
  return static_cast<std::int32_t>(
      std::ranges::count_if(table_->medals, [&](const assets::MedalEntry& medal) {
        return holds(story, record, rules, medal);
      }));
}

namespace {

std::int32_t tiersReached(const assets::MedalEntry& medal, std::int64_t count) {
  return static_cast<std::int32_t>(std::ranges::count_if(
      medal.tiers, [count](const assets::MedalTier& tier) { return count >= tier.at; }));
}

} // namespace

void TableMedals::climbTiers(CollectionRecord* record, const Awarded& awarded,
                             const game::collections::AwardFacts& facts) {
  const assets::MedalEntry& medal = table_->medals[awarded.medal];
  if (record == nullptr || medal.tiers.empty() || awarded.conditions.empty()) {
    return;
  }
  const std::int32_t reached =
      tiersReached(medal, game::collections::awardCount(awarded.conditions.front(), facts));
  if (reached <= record->tierOf(medal.id)) {
    return;
  }
  record->reachTier(medal.id, reached);
  const std::string& tier = medal.tiers.at(static_cast<std::size_t>(reached) - 1).id;
  core::logInfo("{}", core::formatMessage(progress_messages::MedalTierReached, medal.id, tier));
  tierNotices_.push_back({.medal = medal.name, .tier = tier});
}

std::optional<TierNotice> TableMedals::takeTierNotice() {
  if (tierNotices_.empty()) {
    return std::nullopt;
  }
  TierNotice notice = std::move(tierNotices_.front());
  tierNotices_.erase(tierNotices_.begin());
  return notice;
}

bool TableMedals::award(StoryAdapter* story, CollectionRecord* record,
                        const game::story::MedalRules& rules,
                        const game::collections::AwardFacts& facts,
                        const std::set<std::string, std::less<>>& optionsOff) {
  bool given = false;
  for (const Awarded& awarded : awarded_) {
    const assets::MedalEntry& medal = table_->medals[awarded.medal];
    if (!medal.option.empty() && optionsOff.contains(medal.option)) {
      continue;
    }
    climbTiers(record, awarded, facts);
    if (holds(story, record, rules, medal) ||
        !game::collections::awardHolds(awarded.conditions, facts)) {
      continue;
    }
    if (numbered(rules, medal)) {
      if (story == nullptr || !game::story::unlockMedal(story->state(), rules, medal.index)) {
        continue;
      }
    } else if (record != nullptr) {
      record->giveMedal(medal.id);
    } else {
      continue;
    }
    core::logInfo("{}", core::formatMessage(progress_messages::MedalAwarded, medal.id));
    given = true;
  }
  return given;
}

const game::collections::AwardConditions* TableMedals::conditionsOf(std::size_t medal) const {
  const auto found = std::ranges::find(awarded_, medal, &Awarded::medal);
  return found != awarded_.end() ? &found->conditions : nullptr;
}

MedalGoals TableMedals::goalsOf(std::size_t medal, const CollectionRecord* record,
                                const game::collections::AwardFacts& facts) const {
  const game::collections::AwardConditions* conditions = conditionsOf(medal);
  if (conditions == nullptr) {
    return {};
  }
  MedalGoals goals{
      .conditions = game::collections::awardGoals(*conditions, facts), .tiers = {}, .tint = {}};
  const assets::MedalEntry& entry = table_->medals[medal];
  if (entry.tiers.empty() || conditions->empty()) {
    return goals;
  }
  const std::int64_t count = game::collections::awardCount(conditions->front(), facts);
  for (const assets::MedalTier& tier : entry.tiers) {
    goals.tiers.push_back({.id = tier.id, .count = count, .at = tier.at});
  }
  const std::int32_t reached = record != nullptr ? record->tierOf(entry.id) : 0;
  if (reached > 0 && static_cast<std::size_t>(reached) <= entry.tiers.size()) {
    goals.tint = entry.tiers.at(static_cast<std::size_t>(reached) - 1).tint;
  }
  return goals;
}

} // namespace dwe::session
