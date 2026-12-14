#include <CoreLog.hpp>
#include <CoreYaml.hpp>
#include <EvolutionAdapter.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PartnerRewind.hpp>
#include <SaveSections.hpp>
#include <SectionRules.hpp>
#include <YamlReader.hpp>

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::partner::EventKind;
using game::partner::StatBlock;

constexpr std::string_view SectionText = "the partner's rewind and rite";
constexpr std::string_view DevolveKey = "devolve";
constexpr std::string_view DevolveNeedsKey = "devolve_needs_new_game_plus";
constexpr std::string_view RiteFromKey = "rite_from_level";
constexpr std::string_view KeepsakeKey = "keepsake";
constexpr std::string_view KeepsakeHappinessKey = "keepsake_happiness";
constexpr std::string_view IntroKey = "intro";
constexpr std::string_view LineKey = "line";
constexpr std::string_view SpeciesKey = "species";
constexpr std::string_view NewGamePlusKey = "new_game_plus";
constexpr std::string_view KeepsakePendingKey = "keepsake_pending";
constexpr std::string_view LineStatsKey = "line_stats";
constexpr std::string_view ArrivedKey = "arrived";
constexpr std::string_view IntroSeenKey = "intro_seen";
constexpr std::string_view StatsText = "the stats a form arrived with";
// The keys of the stats, in the order of game::partner::AllStats.
constexpr std::array<std::string_view, game::partner::StatCount> StatKeys{
    "hp", "mp", "offense", "defense", "speed", "brain"};

YamlNode flag(bool value) {
  return YamlNode::scalar(value ? "true" : "false");
}

bool optionalFlag(YamlReader& reader, const YamlNode& node, std::string_view key) {
  const YamlNode* value = node.find(key);
  return value != nullptr && reader.boolean(*value);
}

YamlNode statsNode(const std::optional<StatBlock>& stats) {
  if (!stats) {
    return YamlNode::scalar("~");
  }
  YamlNode node = YamlNode::mapping();
  for (std::size_t index = 0; index < StatKeys.size(); ++index) {
    node.set(std::string{StatKeys.at(index)},
             YamlNode::scalar(std::to_string((*stats)[game::partner::AllStats.at(index)])));
  }
  return node;
}

std::optional<StatBlock> readStats(YamlReader& reader, const YamlNode& node) {
  if (YamlReader::isNull(node) || !reader.expectKeys(node, StatsText,
                                                     {StatKeys[0], StatKeys[1], StatKeys[2],
                                                      StatKeys[3], StatKeys[4], StatKeys[5]})) {
    return std::nullopt;
  }
  StatBlock stats;
  for (std::size_t index = 0; index < StatKeys.size(); ++index) {
    stats[game::partner::AllStats.at(index)] =
        reader.integer<std::int32_t>(reader.field(node, StatKeys.at(index)));
  }
  return stats;
}

} // namespace

core::Result<PartnerRewindRules> readPartnerRewindRules(const ruleset::Section& section) {
  YamlReader reader;
  PartnerRewindRules rules;
  if (!reader.expectKeys(section.node, SectionText, {},
                         {DevolveKey, DevolveNeedsKey, RiteFromKey, KeepsakeKey,
                          KeepsakeHappinessKey, IntroKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  rules.devolve = optionalFlag(reader, section.node, DevolveKey);
  if (const YamlNode* needs = section.node.find(DevolveNeedsKey)) {
    rules.devolveNeedsNewGamePlus = reader.boolean(*needs);
  }
  if (const YamlNode* from = section.node.find(RiteFromKey)) {
    rules.riteFromLevel = reader.integer<std::int32_t>(*from);
  }
  if (const YamlNode* keepsake = section.node.find(KeepsakeKey)) {
    rules.keepsake = reader.text(*keepsake);
  }
  if (const YamlNode* happiness = section.node.find(KeepsakeHappinessKey)) {
    rules.keepsakeHappiness = reader.integer<std::int32_t>(*happiness);
  }
  if (const YamlNode* intro = section.node.find(IntroKey)) {
    for (const YamlNode& key : reader.sequence(*intro, IntroKey)) {
      rules.intro.push_back(reader.text(key));
    }
  }
  return reader.finish(std::move(rules), section.file);
}

namespace {

class RewindSerializer final : public game::save::SectionSerializer {
public:
  explicit RewindSerializer(PartnerRewindState& state) : state_(&state) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    YamlNode line = YamlNode::sequence();
    YamlNode lineStats = YamlNode::sequence();
    for (const RememberedForm& form : state_->line) {
      line.append(YamlNode::scalar(form.species));
      lineStats.append(statsNode(form.stats));
    }
    YamlNode root = YamlNode::mapping();
    root.set(std::string{LineKey}, std::move(line));
    root.set(std::string{LineStatsKey}, std::move(lineStats));
    root.set(std::string{SpeciesKey}, YamlNode::scalar(state_->species));
    root.set(std::string{ArrivedKey}, statsNode(state_->arrived));
    root.set(std::string{NewGamePlusKey}, flag(state_->newGamePlus));
    root.set(std::string{KeepsakePendingKey}, flag(state_->keepsakePending));
    root.set(std::string{IntroSeenKey}, flag(state_->introSeen));
    return root;
  }

  core::Result<void> read(const YamlNode& state) override {
    YamlReader reader;
    PartnerRewindState read;
    if (reader.expectKeys(
            state, PartnerRewindSave, {LineKey, SpeciesKey},
            {LineStatsKey, ArrivedKey, NewGamePlusKey, KeepsakePendingKey, IntroSeenKey})) {
      for (const YamlNode& form : reader.sequence(reader.field(state, LineKey), LineKey)) {
        read.line.push_back({.species = reader.text(form), .stats = std::nullopt});
      }
      if (const YamlNode* lineStats = state.find(LineStatsKey)) {
        const auto stats = reader.sequence(*lineStats, LineStatsKey);
        for (std::size_t index = 0; index < stats.size() && index < read.line.size(); ++index) {
          read.line.at(index).stats = readStats(reader, stats[index]);
        }
      }
      if (const YamlNode* arrived = state.find(ArrivedKey)) {
        read.arrived = readStats(reader, *arrived);
      }
      read.species = reader.text(reader.field(state, SpeciesKey));
      read.newGamePlus = optionalFlag(reader, state, NewGamePlusKey);
      read.keepsakePending = optionalFlag(reader, state, KeepsakePendingKey);
      read.introSeen = optionalFlag(reader, state, IntroSeenKey);
    }
    auto done = reader.finish(std::move(read), std::string{PartnerRewindSave});
    if (!done) {
      return std::unexpected{done.error()};
    }
    *state_ = std::move(*done);
    return {};
  }

  core::Result<void> readMissing() override {
    *state_ = {};
    return {};
  }

private:
  PartnerRewindState* state_;
};

} // namespace

PartnerRewind::PartnerRewind(EvolutionAdapter* evolution, InventoryAdapter* inventory)
    : adapters_{.evolution = evolution, .inventory = inventory},
      serializer_(std::make_unique<RewindSerializer>(state_)) {}

PartnerRewind::~PartnerRewind() = default;

ruleset::SectionChecks PartnerRewind::sectionChecks() const {
  return {{std::string{PartnerRewindSection}, checkWith(readPartnerRewindRules)}};
}

core::Result<void> PartnerRewind::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(PartnerRewindSection);
  if (section == nullptr) {
    setRules(std::nullopt);
    return {};
  }
  auto read = readPartnerRewindRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  setRules(std::move(*read));
  return {};
}

core::Result<void> PartnerRewind::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{PartnerRewindSave}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> PartnerRewind::startNewGame(GameSession& session) {
  state_ = {};
  state_.species = session.partner().state().species;
  state_.arrived = session.partner().state().stats.base;
  return {};
}

void PartnerRewind::afterLoad(GameSession& session) {
  if (state_.species.empty()) {
    state_.species = session.partner().state().species;
  }
}

void PartnerRewind::routePartnerEvent(GameSession& session,
                                      const game::partner::PartnerEvent& event) {
  const std::string& now = session.partner().state().species;
  if (event.kind == EventKind::Evolved) {
    if (std::exchange(state_.rewinding, false)) {
      state_.species = now;
      return;
    }
    if (!state_.species.empty() && state_.species != now) {
      state_.line.push_back({.species = state_.species, .stats = state_.arrived});
      if (state_.line.size() > RememberedForms) {
        state_.line.erase(state_.line.begin());
      }
    }
    state_.species = now;
    state_.arrived = session.partner().state().stats.base;
    return;
  }
  if (event.kind != EventKind::Reborn) {
    return;
  }
  state_.line.clear();
  state_.rewinding = false;
  state_.species = now;
  state_.arrived = session.partner().state().stats.base;
  if (!std::exchange(state_.keepsakePending, false) || !rules_ || adapters_.inventory == nullptr) {
    return;
  }
  if (const auto item = adapters_.inventory->items().handleOf(rules_->keepsake)) {
    (void)adapters_.inventory->inventory().add(*item, 1);
  } else {
    core::logWarning("[partner_rewind] no keepsake item {}", rules_->keepsake);
  }
}

std::optional<std::string> PartnerRewind::devolveTarget(const GameSession& session) const {
  if (!rules_ || !rules_->devolve || state_.line.empty() || state_.rewinding ||
      (rules_->devolveNeedsNewGamePlus && !state_.newGamePlus) ||
      state_.species != session.partner().state().species) {
    return std::nullopt;
  }
  return state_.line.back().species;
}

bool PartnerRewind::riteOffered(const GameSession& session) const {
  return rules_ && rules_->riteFromLevel &&
         static_cast<std::int32_t>(session.partner().species().level) >= *rules_->riteFromLevel;
}

std::vector<std::string> PartnerRewind::openIntro() {
  if (!rules_ || rules_->intro.empty() || state_.introSeen) {
    return {};
  }
  state_.introSeen = true;
  return rules_->intro;
}

core::Result<bool> PartnerRewind::devolve(GameSession& session) {
  if (!devolveTarget(session) || adapters_.evolution == nullptr) {
    return false;
  }
  RememberedForm form = std::move(state_.line.back());
  state_.line.pop_back();
  state_.rewinding = true;
  auto evolved = adapters_.evolution->parts().actions.evolveByScript(session, form.species);
  if (!evolved || !*evolved) {
    state_.line.push_back(std::move(form));
    state_.rewinding = false;
    return evolved;
  }
  state_.species = session.partner().state().species;
  state_.arrived = form.stats ? form.stats : session.partner().state().stats.base;
  if (form.stats) {
    game::partner::PartnerStats stats = session.partner().state().stats;
    stats.base = *form.stats;
    stats.currentHp = stats.base[game::partner::Stat::Hp];
    stats.currentMp = stats.base[game::partner::Stat::Mp];
    session.partner().growth().setStats(stats);
  }
  return evolved;
}

void PartnerRewind::rite(GameSession& session) {
  if (!riteOffered(session)) {
    return;
  }
  game::partner::Partner& partner = session.partner();
  state_.keepsakePending =
      !rules_->keepsake.empty() && partner.state().mood.happiness >= rules_->keepsakeHappiness;
  partner.health().spendLifetime(partner.state().life.remainingLifetime);
}

} // namespace dwe::session
