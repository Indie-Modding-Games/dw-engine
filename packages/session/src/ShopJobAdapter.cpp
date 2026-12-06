#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <SessionMessages.hpp>
#include <ShopJobAdapter.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <format>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
namespace shop_job = game::shop_job;

constexpr std::string_view JobsKey = "jobs";
constexpr std::string_view RunningKey = "running";
// The original's price levels are 1 to 9 (pstat 117).
constexpr std::int32_t FirstStoryLevel = 1;
constexpr std::int32_t BonusCount = 1;

ShopJobTurn turnOf(const shop_job::OfferResult& result) {
  if (result.sold) {
    return ShopJobTurn::Sold;
  }
  return result.leaves ? ShopJobTurn::Left : ShopJobTurn::Refused;
}

} // namespace

core::Result<YamlNode> ShopJobRecord::write() const {
  YamlNode root = YamlNode::mapping();
  root.set(std::string{JobsKey}, YamlNode::scalar(std::format("{}", jobs_)));
  root.set(std::string{RunningKey}, YamlNode::scalar(running_ ? "true" : "false"));
  return root;
}

core::Result<void> ShopJobRecord::read(const YamlNode& state) {
  YamlReader reader;
  std::uint64_t jobs = 0;
  bool running = false;
  const std::string_view saveName = ShopJobAdapter::SaveName;
  if (reader.expectKeys(state, saveName, {JobsKey, RunningKey})) {
    jobs = reader.integer<std::uint64_t>(reader.field(state, JobsKey));
    running = reader.boolean(reader.field(state, RunningKey));
  }
  if (auto done = reader.finish(true, std::string{saveName}); !done) {
    return std::unexpected{done.error()};
  }
  jobs_ = jobs;
  running_ = running;
  return {};
}

core::Result<void> ShopJobRecord::readMissing() {
  clear();
  return {};
}

ShopJobAdapter::ShopJobAdapter(ShopJobAdapterDesc desc) : desc_{desc} {}

core::Result<void> ShopJobAdapter::readRules(const ruleset::Ruleset& rules) {
  rules_.reset();
  counter_.endHaggle();
  const ruleset::Section* section = rules.section(shop_job::ShopJobSectionName);
  if (section == nullptr) {
    return {};
  }
  auto read = shop_job::parseShopJobRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  rules_ = std::move(*read);
  return {};
}

core::Result<void> ShopJobAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, record_, game::save::MigrationChain{});
}

core::Result<void> ShopJobAdapter::startNewGame(GameSession& /*session*/) {
  record_.clear();
  lineup_.reset();
  counter_.clear();
  return {};
}

void ShopJobAdapter::afterLoad(GameSession& session) {
  lineup_.reset();
  counter_.clear();
  // The running job's line comes back from its number: the same customers as before the save.
  if (record_.running() && record_.jobs() > 0 && rules_) {
    makeLine(session.rules().seed());
  }
}

void ShopJobAdapter::makeLine(std::uint64_t gameSeed) {
  ruleset::Random random{shop_job::lineupSeed(gameSeed, record_.jobs())};
  lineup_ = shop_job::makeLineup(*rules_, random);
  counter_.newLine();
  core::logInfo("{}",
                core::formatMessage(messages::ShopJobLine, record_.jobs(), lineup_->perfectScore));
}

void ShopJobAdapter::startJob(std::uint64_t gameSeed) {
  counter_.clear();
  if (!rules_) {
    return;
  }
  record_.startJob();
  makeLine(gameSeed);
}

const shop_job::Customer* ShopJobAdapter::customerAt(std::size_t index) const {
  if (!lineup_ || index >= lineup_->customers.size()) {
    return nullptr;
  }
  return &lineup_->customers[index];
}

bool ShopJobCounter::beginCustomer(std::size_t index) {
  const shop_job::Customer* customer = job_->customerAt(index);
  turn_.reset();
  if (customer == nullptr || job_->rules() == nullptr) {
    haggle_.reset();
    return false;
  }
  customerIndex_ = index;
  lineBegun_ = true;
  haggle_.emplace(*job_->rules(), *customer);
  return true;
}

bool ShopJobCounter::play(ShopJobAction action, shop_job::Level level) {
  if (!haggle_ || haggle_->over() || turn_) {
    return false;
  }
  switch (action) {
  case ShopJobAction::Offer: {
    if (level < 0 || level >= shop_job::NoSale) {
      return false;
    }
    const shop_job::OfferResult result = haggle_->offer(level);
    turn_ = Turn{.result = turnOf(result),
                 .level = level,
                 .face = job_->rules()->rulesOf(result.reaction).face,
                 .profit = result.profit};
    return true;
  }
  case ShopJobAction::Talk:
    if (!haggle_->talk()) {
      return false;
    }
    turn_ = Turn{.result = ShopJobTurn::Talked, .level = 0, .face = 0, .profit = 0};
    return true;
  case ShopJobAction::Dismiss:
    haggle_->dismiss();
    turn_ = Turn{.result = ShopJobTurn::Dismissed, .level = 0, .face = 0, .profit = 0};
    return true;
  }
  return false;
}

core::Result<void> ShopJobCounter::finishTurn() {
  const shop_job::ShopJobRules* rules = job_->rules();
  if (rules == nullptr || story_ == nullptr) {
    return core::fail(std::string{messages::NoShopJob});
  }
  // A screen closed without a turn (the app shut it) sends the customer away.
  const Turn turn = turn_.value_or(Turn{});
  turn_.reset();
  game::story::StoryState& state = story_->state();
  for (const auto& [variable, value] :
       {std::pair{rules->resultVariable, static_cast<std::int32_t>(turn.result)},
        std::pair{rules->levelVariable, turn.level + FirstStoryLevel},
        std::pair{rules->faceVariable, turn.face}}) {
    if (auto written = state.setVariable(variable, value); !written) {
      return std::unexpected{written.error()};
    }
  }
  if (turn.profit != 0) {
    story_->setShopTally(story_->shopTally() + turn.profit);
  }
  core::logDebug("{}", core::formatMessage(messages::ShopJobTurnLog, customerIndex_,
                                           static_cast<int>(turn.result), turn.level, turn.profit,
                                           story_->shopTally()));
  if (turn.result != ShopJobTurn::Refused && turn.result != ShopJobTurn::Talked) {
    haggle_.reset();
  }
  return {};
}

core::Result<ShopJobAdapter::Bonus> ShopJobAdapter::payBonus() {
  record_.stop();
  lineup_.reset();
  counter_.endHaggle();
  if (!rules_ || desc_.story == nullptr || desc_.inventory == nullptr) {
    return core::fail(std::string{messages::NoShopJob});
  }
  if (desc_.story->shopTally() < rules_->bonusFrom) {
    return Bonus{};
  }
  const std::optional<assets::ItemHandle> item =
      desc_.inventory->items().handleOf(rules_->bonusItem);
  if (!item) {
    return core::fail(core::formatMessage(messages::ShopJobNoBonusItem, rules_->bonusItem));
  }
  BonusPlace place = BonusPlace::Nowhere;
  if (desc_.inventory->inventory().add(*item, BonusCount).taken()) {
    place = BonusPlace::Bag;
  } else if (desc_.keeper != nullptr && desc_.keeper->keep(*item, BonusCount)) {
    place = BonusPlace::Keeper;
  }
  core::logInfo("{}", core::formatMessage(messages::ShopJobBonus, rules_->bonusItem,
                                          static_cast<int>(place)));
  return Bonus{.earned = true, .place = place};
}

} // namespace dwe::session
