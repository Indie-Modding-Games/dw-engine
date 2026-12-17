#include <AssetId.hpp>
#include <CityAdapter.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <ResidentChallenges.hpp>
#include <StoryAdapter.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <game_table_document.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ChallengesContext = "data/resident_challenges";
constexpr std::int32_t PercentWhole = 100;
constexpr std::int32_t FirstChallengeLevel = 3;

constexpr std::array ChallengeSections{
    assets::EntrySection{.section = "pools", .entryKey = "id", .numbered = false},
    assets::EntrySection{.section = "residents", .entryKey = "id", .numbered = false},
    assets::EntrySection{.section = "riddles", .entryKey = "id", .numbered = false}};
constexpr assets::TableComposition ChallengeComposition{.sections = ChallengeSections};

ChallengeResident readResident(YamlReader& reader, const YamlNode& node) {
  ChallengeResident resident;
  if (!reader.expectKeys(node, "a resident", {"id", "species", "pool"}, {"reward", "riddles"})) {
    return resident;
  }
  resident.id = reader.text(reader.field(node, "id"));
  resident.species = reader.text(reader.field(node, "species"));
  resident.pool = reader.text(reader.field(node, "pool"));
  if (const YamlNode* reward = node.find("reward"); reward != nullptr) {
    if (reader.expectKeys(*reward, "a reward", {}, {"item", "bits"})) {
      if (const YamlNode* item = reward->find("item"); item != nullptr) {
        resident.rewardItem = reader.text(*item);
      }
      resident.rewardBits = reader.optionalInteger<std::int32_t>(*reward, "bits").value_or(0);
    }
  }
  if (const YamlNode* riddles = node.find("riddles"); riddles != nullptr) {
    for (const YamlNode& riddle : reader.sequence(*riddles, "riddles")) {
      resident.riddles.push_back(reader.text(riddle));
    }
  }
  return resident;
}

ChallengeRiddleEntry readRiddle(YamlReader& reader, const YamlNode& node) {
  ChallengeRiddleEntry riddle;
  if (!reader.expectKeys(node, "a riddle", {"id", "prompt", "answers", "correct"})) {
    return riddle;
  }
  riddle.id = reader.text(reader.field(node, "id"));
  riddle.prompt = reader.text(reader.field(node, "prompt"));
  for (const YamlNode& answer : reader.sequence(reader.field(node, "answers"), "answers")) {
    riddle.answers.push_back(reader.text(answer));
  }
  const YamlNode& correct = reader.field(node, "correct");
  riddle.correct = reader.integer<std::int32_t>(correct);
  if (reader.ok() && (riddle.answers.size() < 2 || riddle.correct < 1 ||
                      std::cmp_greater(riddle.correct, riddle.answers.size()))) {
    reader.fail(correct, "a riddle has two answers or more and correct counts them from 1");
  }
  return riddle;
}

core::Result<ResidentChallengeTable> readTable(const YamlNode& root) {
  YamlReader reader;
  ResidentChallengeTable table;
  if (!reader.expectKeys(root, ChallengesContext, {"rule", "pools", "residents"}, {"riddles"})) {
    return reader.finish(std::move(table), ChallengesContext);
  }
  const YamlNode& rule = reader.field(root, "rule");
  if (reader.expectKeys(rule, "rule", {"partner_percent", "stages"}, {"no_items"})) {
    table.partnerPercent = reader.integer<std::int32_t>(reader.field(rule, "partner_percent"));
    const std::string stages = reader.text(reader.field(rule, "stages"));
    if (stages == "any") {
      table.stages = ChallengeStages::Any;
    } else if (stages != "same_or_lower") {
      reader.fail(rule, "stages is same_or_lower or any");
    }
    const YamlNode* noItems = rule.find("no_items");
    table.noItems = noItems != nullptr && reader.boolean(*noItems);
  }
  for (const YamlNode& pool : reader.sequence(reader.field(root, "pools"), "pools")) {
    if (reader.expectKeys(pool, "a pool", {"id"}, {"needs_all_recruited"})) {
      const YamlNode* all = pool.find("needs_all_recruited");
      table.pools.push_back({.id = reader.text(reader.field(pool, "id")),
                             .needsAllRecruited = all != nullptr && reader.boolean(*all)});
    }
  }
  if (const YamlNode* riddles = root.find("riddles"); riddles != nullptr) {
    for (const YamlNode& node : reader.sequence(*riddles, "riddles")) {
      table.riddles.push_back(readRiddle(reader, node));
    }
  }
  for (const YamlNode& node : reader.sequence(reader.field(root, "residents"), "residents")) {
    ChallengeResident resident = readResident(reader, node);
    if (reader.ok() && std::ranges::none_of(table.pools, [&](const ChallengePool& pool) {
          return pool.id == resident.pool;
        })) {
      reader.fail(node, std::format("no pool '{}'", resident.pool));
    }
    for (const std::string& riddle : resident.riddles) {
      if (reader.ok() && std::ranges::find(table.riddles, riddle, &ChallengeRiddleEntry::id) ==
                             table.riddles.end()) {
        reader.fail(node, std::format("no riddle '{}'", riddle));
      }
    }
    table.residents.push_back(std::move(resident));
  }
  return reader.finish(std::move(table), ChallengesContext);
}

const ChallengeResident* residentOf(const ResidentChallengeTable& table, std::string_view id) {
  const auto found = std::ranges::find(table.residents, id, &ChallengeResident::id);
  return found == table.residents.end() ? nullptr : &*found;
}

const ChallengeRiddleEntry* riddleOf(const ResidentChallengeTable& table, std::string_view id) {
  const auto found = std::ranges::find(table.riddles, id, &ChallengeRiddleEntry::id);
  return found == table.riddles.end() ? nullptr : &*found;
}

std::string pickRiddle(const ResidentChallengeTable& table, GameSession& session,
                       std::string_view resident) {
  const ChallengeResident* chosen = residentOf(table, resident);
  if (chosen == nullptr || chosen->riddles.empty()) {
    return {};
  }
  const auto at = session.random().below(static_cast<std::int32_t>(chosen->riddles.size()));
  return chosen->riddles[static_cast<std::size_t>(at)];
}

std::int32_t levelOf(const ResidentChallengesDesc& desc, std::string_view species) {
  const assets::DigimonTable* table =
      desc.story != nullptr ? desc.story->newGame().digimonTable() : nullptr;
  const assets::DigimonRow* row = table != nullptr ? table->find(species) : nullptr;
  return row != nullptr ? row->level : 0;
}

bool recruited(const ResidentChallengesDesc& desc, std::string_view species) {
  return desc.city != nullptr && desc.city->recruited(species);
}

bool poolOpen(const ResidentChallengesDesc& desc, const ResidentChallengeTable& table,
              const ChallengePool& pool) {
  if (!pool.needsAllRecruited) {
    return true;
  }
  return std::ranges::all_of(table.residents, [&](const ChallengeResident& resident) {
    return resident.pool != pool.id || recruited(desc, resident.species);
  });
}

std::string pick(const ResidentChallengesDesc& desc, const ResidentChallengeTable& table,
                 GameSession& session, const ChallengePool& pool, ChallengeDay& day) {
  const std::int32_t partnerLevel = levelOf(desc, session.partner().state().species);
  const bool staged = table.stages == ChallengeStages::SameOrLower;
  if (staged && partnerLevel < FirstChallengeLevel) {
    return {};
  }
  std::vector<const ChallengeResident*> able;
  for (const ChallengeResident& resident : table.residents) {
    if (resident.pool == pool.id && resident.id != day.yesterday &&
        recruited(desc, resident.species) &&
        (!staged || levelOf(desc, resident.species) <= partnerLevel)) {
      able.push_back(&resident);
    }
  }
  if (able.empty()) {
    return {};
  }
  if (std::ranges::all_of(able, [&](const ChallengeResident* resident) {
        return day.sent.contains(resident->id);
      })) {
    day.sent.clear();
  }
  std::erase_if(able,
                [&](const ChallengeResident* resident) { return day.sent.contains(resident->id); });
  if (staged) {
    std::int32_t best = 0;
    for (const ChallengeResident* resident : able) {
      best = std::max(best, levelOf(desc, resident->species));
    }
    std::erase_if(able, [&](const ChallengeResident* resident) {
      return levelOf(desc, resident->species) != best;
    });
  }
  const auto at = session.random().below(static_cast<std::int32_t>(able.size()));
  return able[static_cast<std::size_t>(at)]->id;
}

core::Result<ChallengeDay*> openDay(std::map<std::string, ChallengeDay, std::less<>>& days,
                                    std::string_view pool) {
  const auto found = days.find(pool);
  if (found == days.end() || found->second.today.empty() || found->second.beaten) {
    return core::fail(std::format("pool '{}' has no challenger out today", pool));
  }
  return &found->second;
}

} // namespace

core::Result<ResidentChallengeTable> parseResidentChallenges(std::string_view yaml) {
  auto tree = assets::parseTableDocument(yaml, ChallengesContext);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  return readTable(*tree);
}

core::Result<std::optional<ResidentChallengeTable>>
loadResidentChallenges(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(ResidentChallengesId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (files.resolve(*id) == nullptr) {
    return std::optional<ResidentChallengeTable>{};
  }
  auto tree = assets::readTableDocument(files, *id, ChallengesContext, ChallengeComposition);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  auto table = readTable(*tree);
  if (!table) {
    return std::unexpected{table.error()};
  }
  return std::optional{std::move(*table)};
}

std::int32_t challengeStat(std::int32_t own, std::int32_t partner, std::int32_t partnerPercent) {
  const std::int64_t raised =
      static_cast<std::int64_t>(partner) * (PercentWhole + partnerPercent) / PercentWhole;
  return static_cast<std::int32_t>(
      std::min<std::int64_t>(std::max<std::int64_t>(own, raised), ChallengeStatMost));
}

namespace {

constexpr std::string_view ChallengesSaveName = "resident_challenges";

class ChallengesSerializer final : public game::save::SectionSerializer {
public:
  explicit ChallengesSerializer(ChallengeState& state) : state_(&state) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    YamlNode pools = YamlNode::mapping();
    for (const auto& [pool, day] : state_->days) {
      YamlNode sent = YamlNode::sequence();
      for (const std::string& id : day.sent) {
        sent.append(YamlNode::scalar(id, YamlNode::ScalarStyle::Quoted));
      }
      YamlNode node = YamlNode::mapping();
      node.set("today", YamlNode::scalar(day.today, YamlNode::ScalarStyle::Quoted));
      node.set("yesterday", YamlNode::scalar(day.yesterday, YamlNode::ScalarStyle::Quoted));
      node.set("beaten", YamlNode::scalar(day.beaten ? "true" : "false"));
      node.set("tried", YamlNode::scalar(day.tried ? "true" : "false"));
      node.set("sent", std::move(sent));
      if (!day.riddle.empty()) {
        node.set("riddle", YamlNode::scalar(day.riddle, YamlNode::ScalarStyle::Quoted));
        node.set("solved", YamlNode::scalar(day.solved ? "true" : "false"));
      }
      pools.set(pool, std::move(node));
    }
    return pools;
  }

  core::Result<void> read(const YamlNode& state) override {
    YamlReader reader;
    std::map<std::string, ChallengeDay, std::less<>> days;
    if (!state.isMapping()) {
      reader.fail(state, "the challenges are a mapping of pools");
    }
    for (const core::YamlEntry& entry :
         state.isMapping() ? state.entries() : std::span<const core::YamlEntry>{}) {
      const YamlNode& node = entry.value;
      if (!reader.expectKeys(node, "a pool's day",
                             {"today", "yesterday", "beaten", "tried", "sent"},
                             {"riddle", "solved"})) {
        break;
      }
      ChallengeDay& day = days[entry.key];
      day.today = reader.text(reader.field(node, "today"));
      day.yesterday = reader.text(reader.field(node, "yesterday"));
      day.beaten = reader.boolean(reader.field(node, "beaten"));
      day.tried = reader.boolean(reader.field(node, "tried"));
      for (const YamlNode& id : reader.sequence(reader.field(node, "sent"), "sent")) {
        day.sent.insert(reader.text(id));
      }
      if (const YamlNode* riddle = node.find("riddle"); riddle != nullptr) {
        day.riddle = reader.text(*riddle);
      }
      if (const YamlNode* solved = node.find("solved"); solved != nullptr) {
        day.solved = reader.boolean(*solved);
      }
    }
    auto read = reader.finish(std::move(days), std::string{ChallengesSaveName});
    if (!read) {
      return std::unexpected{read.error()};
    }
    state_->days = std::move(*read);
    state_->armed.reset();
    return {};
  }

  core::Result<void> readMissing() override {
    state_->days.clear();
    state_->armed.reset();
    return {};
  }

private:
  ChallengeState* state_;
};

} // namespace

ResidentChallenges::ResidentChallenges(ResidentChallengesDesc desc)
    : desc_(desc), serializer_(std::make_unique<ChallengesSerializer>(state_)) {
  if (desc_.files == nullptr) {
    return;
  }
  auto table = loadResidentChallenges(*desc_.files);
  if (!table) {
    core::logWarning("challenges: {}; there are no resident challenges", table.error().message);
    return;
  }
  table_ = std::move(*table);
}

ResidentChallenges::~ResidentChallenges() = default;

core::Result<void> ResidentChallenges::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{ChallengesSaveName}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> ResidentChallenges::startNewGame(GameSession& /*session*/) {
  state_ = {};
  return {};
}

void ResidentChallenges::routePartnerEvent(GameSession& session,
                                           const game::partner::PartnerEvent& event) {
  if (event.kind == game::partner::EventKind::NewDay) {
    newDay(session);
  }
}

void ResidentChallenges::newDay(GameSession& session) {
  if (!table_ || !session.progress().gameCleared()) {
    return;
  }
  for (const ChallengePool& pool : table_->pools) {
    ChallengeDay& day = state_.days[pool.id];
    day.yesterday = day.today;
    day.today =
        poolOpen(desc_, *table_, pool) ? pick(desc_, *table_, session, pool, day) : std::string{};
    day.beaten = false;
    day.tried = false;
    day.riddle = pickRiddle(*table_, session, day.today);
    day.solved = false;
    if (!day.today.empty()) {
      day.sent.insert(day.today);
      core::logDebug("[challenges] pool {}: {} goes out", pool.id, day.today);
    }
  }
}

std::optional<std::string> ResidentChallenges::challenger(std::string_view pool) const {
  const auto found = state_.days.find(pool);
  if (found == state_.days.end() || found->second.today.empty() || found->second.beaten) {
    return std::nullopt;
  }
  return found->second.today;
}

const ChallengeRiddleEntry* ResidentChallenges::riddle(std::string_view pool) const {
  const auto found = state_.days.find(pool);
  if (!table_ || found == state_.days.end() || found->second.today.empty() ||
      found->second.beaten || found->second.solved || found->second.riddle.empty()) {
    return nullptr;
  }
  return riddleOf(*table_, found->second.riddle);
}

core::Result<bool> ResidentChallenges::solveRiddle(std::string_view pool, std::int32_t answer) {
  auto day = openDay(state_.days, pool);
  if (!day) {
    return std::unexpected{day.error()};
  }
  const ChallengeRiddleEntry* asked = riddle(pool);
  if (asked == nullptr) {
    return true;
  }
  (*day)->solved = answer == asked->correct;
  return (*day)->solved;
}

core::Result<void> ResidentChallenges::arm(std::string_view pool) {
  auto day = openDay(state_.days, pool);
  if (!day) {
    return std::unexpected{day.error()};
  }
  if (riddle(pool) != nullptr) {
    return core::fail(std::format("pool '{}': answer the challenger's riddle first", pool));
  }
  state_.armed = std::string{pool};
  return {};
}

void ResidentChallenges::adjustBattle(const GameSession& session, BattleRequest& request) {
  if (!state_.armed || !table_) {
    return;
  }
  const auto pool = std::exchange(state_.armed, std::nullopt);
  const auto id = challenger(*pool);
  const ChallengeResident* chosen = id ? residentOf(*table_, *id) : nullptr;
  if (chosen == nullptr) {
    return;
  }
  request.noItems = request.noItems || table_->noItems;
  const game::partner::StatBlock& partner = session.partner().state().stats.base;
  const std::int32_t percent = table_->partnerPercent;
  using game::partner::Stat;
  for (game::battle::Combatant& enemy : request.enemies) {
    if (enemy.species != chosen->species) {
      continue;
    }
    game::battle::CombatStats& stats = enemy.stats;
    stats.maxHp = challengeStat(stats.maxHp, partner[Stat::Hp], percent);
    stats.maxMp = challengeStat(stats.maxMp, partner[Stat::Mp], percent);
    stats.offense = challengeStat(stats.offense, partner[Stat::Offense], percent);
    stats.defense = challengeStat(stats.defense, partner[Stat::Defense], percent);
    stats.speed = challengeStat(stats.speed, partner[Stat::Speed], percent);
    stats.brain = challengeStat(stats.brain, partner[Stat::Brain], percent);
    enemy.hp = stats.maxHp;
    enemy.mp = stats.maxMp;
    core::logDebug("[challenges] {} keeps up with the partner: hp {} offense {}", enemy.species,
                   stats.maxHp, stats.offense);
  }
}

core::Result<void> ResidentChallenges::finish(std::string_view pool, bool won) {
  auto day = openDay(state_.days, pool);
  if (!day) {
    return std::unexpected{day.error()};
  }
  (*day)->tried = true;
  if (!won) {
    return {};
  }
  (*day)->beaten = true;
  const ChallengeResident* chosen = table_ ? residentOf(*table_, (*day)->today) : nullptr;
  if (chosen == nullptr || desc_.inventory == nullptr) {
    return {};
  }
  game::inventory::Inventory& bag = desc_.inventory->inventory();
  bag.addMoney(chosen->rewardBits);
  if (chosen->rewardItem) {
    const assets::ItemEntry* item = desc_.inventory->items().find(*chosen->rewardItem);
    if (item == nullptr) {
      return core::fail(std::format("challenge reward: no item '{}'", *chosen->rewardItem));
    }
    bag.add(desc_.inventory->items().handleOf(*item), 1);
  }
  return {};
}

} // namespace dwe::session
