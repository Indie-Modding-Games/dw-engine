#include <CoreNumberText.hpp>
#include <PartnerStateYaml.hpp>
#include <SessionMessages.hpp>
#include <SessionSaveSections.hpp>
#include <SessionSlotNames.hpp>
#include <YamlReader.hpp>

#include <charconv>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace dwe::session::sections {

namespace {

using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;

constexpr std::string_view ElapsedFramesKey = "elapsed_frames";
constexpr std::string_view ModeIdKey = "id";
constexpr std::string_view SeedKey = "seed";
constexpr std::string_view EvolutionsKey = "evolutions";
constexpr std::string_view LearnChanceKey = "learn_chance";
constexpr std::string_view StarterKey = "starter";
constexpr std::string_view EnemiesKey = "enemies";
constexpr std::string_view ItemsKey = "items";
constexpr std::string_view DropsKey = "drops";
constexpr std::string_view ModeBattleKey = "battle";
constexpr std::string_view ModeOptionsKey = "options";
constexpr std::string_view PendingFramesKey = "pending_frames";
constexpr std::string_view LevelKey = "level";
constexpr std::string_view RaisedKey = "raised";
constexpr std::string_view MeritKey = "merit";
constexpr std::string_view StartedBattlesKey = "started_battles";
constexpr std::string_view FledBattlesKey = "fled_battles";
constexpr std::string_view TournamentsWonKey = "tournaments_won";
constexpr std::string_view TournamentWinsKey = "tournament_wins";
constexpr std::string_view TournamentsLostKey = "tournaments_lost";
constexpr std::string_view LookKey = "look";
constexpr std::string_view MapKey = "map";
constexpr std::string_view PositionKey = "position";
constexpr std::string_view YawKey = "yaw";
constexpr std::string_view ClearedKey = "cleared";
constexpr std::string_view PartnerPositionKey = "partner_position";
constexpr std::string_view PartnerYawKey = "partner_yaw";
constexpr std::string_view GoneNpcsKey = "gone_npcs";
constexpr std::string_view PartnerKey = "partner";
constexpr std::string_view SystemsKey = "session";
constexpr std::size_t PositionAxes = 3;
// The partner section's species key, as packages/game/partner writes it (state_yaml.cpp).
constexpr std::string_view SpeciesKey = "species";

// Numbers are written in their shortest form that reads back exactly.
template <typename T>
YamlNode scalarOf(T value) {
  return YamlNode::scalar(std::format("{}", value));
}

YamlNode positionOf(const glm::vec3& position) {
  YamlNode axes = YamlNode::sequence();
  axes.append(scalarOf(position.x));
  axes.append(scalarOf(position.y));
  axes.append(scalarOf(position.z));
  return axes;
}

// A position of three axes, or the reader fails at the node.
glm::vec3 positionIn(YamlReader& reader, const YamlNode& node, std::string_view what) {
  const auto axes = reader.sequence(node, what, PositionAxes);
  if (!reader.ok()) {
    return {};
  }
  return {reader.number(axes[0]), reader.number(axes[1]), reader.number(axes[2])};
}

// A number parsed whole by core::fromChars, or the reader fails at the node.
template <typename T>
T parsed(YamlReader& reader, const YamlNode& node, std::string_view problem) {
  T value{};
  if (!reader.ok()) {
    return value;
  }
  const std::string text = reader.text(node);
  const auto [end, error] = core::fromChars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size() || text.empty()) {
    reader.fail(node, formatMessage(problem, text));
  }
  return value;
}

// The partner section's versions: the chain reaches game::partner::PartnerStateVersion.
game::save::MigrationChain partnerMigrations() {
  game::save::MigrationChain chain;
  chain.add(game::partner::addVirusBackupSpecies);
  return chain;
}

// Version 1 kept only the partner's random state; the systems' numbers go on from the same point.
core::Result<YamlNode> addSystemsRandom(YamlNode state) {
  const YamlNode* partner = state.find(PartnerKey);
  if (partner == nullptr) {
    return core::fail(formatMessage(messages::MissingRandomKey, PartnerKey));
  }
  const YamlNode systems = *partner;
  state.set(std::string{SystemsKey}, systems);
  return state;
}

// The random section's versions: 2 adds the systems' random state.
game::save::MigrationChain randomMigrations() {
  game::save::MigrationChain chain;
  chain.add(addSystemsRandom);
  return chain;
}

// A text of a section's state, or empty if the save has no such section or key: a summary is shown,
// never trusted.
std::string sectionText(const game::save::SaveFile& file, std::string_view section,
                        std::string_view key) {
  const auto found = file.sections.find(section);
  if (found == file.sections.end() || !found->second.state.isMapping()) {
    return {};
  }
  const YamlNode* value = found->second.state.find(key);
  return value != nullptr && value->isScalar() ? value->text() : std::string{};
}

// The run code of a randomized save, or empty: like the rest of a summary, read but not trusted.
std::string runCodeText(const game::save::SaveFile& file) {
  const auto flag = [&file](std::string_view key) {
    return sectionText(file, RandomizerName, key) == "true";
  };
  const auto code = game::randomizer::parseCode(sectionText(file, RandomizerName, SeedKey));
  const auto learn =
      game::randomizer::learnChanceNamed(sectionText(file, RandomizerName, LearnChanceKey));
  if (!code || code->options || !learn) {
    return {};
  }
  const game::randomizer::RunSettings run{.seed = code->seed,
                                          .evolutions = flag(EvolutionsKey),
                                          .learnChance = *learn,
                                          .starter = flag(StarterKey),
                                          .enemies = flag(EnemiesKey),
                                          .items = flag(ItemsKey),
                                          .drops = flag(DropsKey)};
  return run.active() ? game::randomizer::runCode(run) : std::string{};
}

} // namespace

core::Result<YamlNode> ClockSave::write() const {
  YamlNode node = YamlNode::mapping();
  node.set(std::string{ElapsedFramesKey}, scalarOf(state_->clock.elapsedFrames()));
  node.set(std::string{PendingFramesKey}, scalarOf(state_->clock.pendingFrames()));
  return node;
}

core::Result<void> ClockSave::read(const YamlNode& state) {
  YamlReader reader;
  if (!reader.expectKeys(state, messages::ClockStateText, {ElapsedFramesKey, PendingFramesKey})) {
    return std::unexpected{reader.error(messages::ClockStateText)};
  }
  const auto elapsed = reader.integer<std::int64_t>(reader.field(state, ElapsedFramesKey));
  const auto pending =
      parsed<double>(reader, reader.field(state, PendingFramesKey), messages::NotAFraction);
  if (auto done = reader.finish(true, messages::ClockStateText); !done) {
    return std::unexpected{done.error()};
  }
  state_->clock.restore(elapsed, pending);
  return {};
}

core::Result<YamlNode> PartnerSave::write() const {
  return game::partner::toYaml(state_->partner.lineage().savedState());
}

core::Result<void> PartnerSave::read(const YamlNode& state) {
  auto partner = game::partner::fromYaml(state);
  if (!partner) {
    return std::unexpected{partner.error()};
  }
  return state_->partner.lineage().restore(std::move(*partner), state_->rules.newGame.partner);
}

core::Result<YamlNode> TamerSave::write() const {
  YamlNode node = YamlNode::mapping();
  node.set(std::string{LevelKey}, scalarOf(state_->tamer.level));
  node.set(std::string{RaisedKey}, scalarOf(state_->tamer.raised));
  const TamerRecord& record = state_->tamer.record;
  node.set(std::string{MeritKey}, scalarOf(record.merit));
  node.set(std::string{StartedBattlesKey}, scalarOf(record.startedBattles));
  node.set(std::string{FledBattlesKey}, scalarOf(record.fledBattles));
  node.set(std::string{TournamentsWonKey}, scalarOf(record.tournamentsWon));
  node.set(std::string{TournamentWinsKey}, scalarOf(record.tournamentWins));
  node.set(std::string{TournamentsLostKey}, scalarOf(record.tournamentsLost));
  if (!state_->tamer.look.empty()) {
    YamlNode look = YamlNode::mapping();
    for (const auto& [slot, part] : state_->tamer.look) {
      look.set(slot, YamlNode::scalar(part, YamlNode::ScalarStyle::Quoted));
    }
    node.set(std::string{LookKey}, std::move(look));
  }
  return node;
}

core::Result<void> TamerSave::read(const YamlNode& state) {
  YamlReader reader;
  // The record and the raised count came after the level: a save without the record starts it at
  // 0, one without the count at the first partner's 1.
  if (!reader.expectKeys(state, messages::TamerStateText, {LevelKey},
                         {RaisedKey, MeritKey, StartedBattlesKey, FledBattlesKey, TournamentsWonKey,
                          TournamentWinsKey, TournamentsLostKey, LookKey})) {
    return std::unexpected{reader.error(messages::TamerStateText)};
  }
  const auto count = [&reader, &state](std::string_view key) {
    return reader.optionalInteger<std::int32_t>(state, key).value_or(0);
  };
  TamerLook look;
  if (const YamlNode* parts = state.find(LookKey); parts != nullptr) {
    if (!parts->isMapping()) {
      reader.fail(*parts, "the look is a mapping of slots to parts");
    }
    for (const core::YamlEntry& entry :
         parts->isMapping() ? parts->entries() : std::span<const core::YamlEntry>{}) {
      look[entry.key] = reader.text(entry.value);
    }
  }
  const TamerState tamer{.level = reader.integer<std::int32_t>(reader.field(state, LevelKey)),
                         .raised =
                             reader.optionalInteger<std::int32_t>(state, RaisedKey).value_or(1),
                         .record = {.merit = count(MeritKey),
                                    .startedBattles = count(StartedBattlesKey),
                                    .fledBattles = count(FledBattlesKey),
                                    .tournamentsWon = count(TournamentsWonKey),
                                    .tournamentWins = count(TournamentWinsKey),
                                    .tournamentsLost = count(TournamentsLostKey)},
                         .look = std::move(look)};
  auto done = reader.finish(tamer, messages::TamerStateText);
  if (!done) {
    return std::unexpected{done.error()};
  }
  state_->tamer = *done;
  return {};
}

core::Result<YamlNode> FieldSave::write() const {
  YamlNode node = YamlNode::mapping();
  if (const std::optional<FieldPlace> place = state_->continuePlace()) {
    node.set(std::string{MapKey}, YamlNode::scalar(place->map));
    node.set(std::string{PositionKey}, positionOf(place->spawn.position));
    node.set(std::string{YawKey}, scalarOf(place->spawn.yaw));
    // main_menu.c: writeSavegame keeps the partner's position too.
    if (place->partner) {
      node.set(std::string{PartnerPositionKey}, positionOf(place->partner->position));
      node.set(std::string{PartnerYawKey}, scalarOf(place->partner->yaw));
    }
    // The NPCs a battle took off this visit: a load keeps them off (dwe saves anywhere; the
    // original's save points have no battles, so its loads always find the map whole).
    if (!place->goneNpcs.empty()) {
      YamlNode gone = YamlNode::sequence();
      for (const std::size_t slot : place->goneNpcs) {
        gone.append(scalarOf(slot));
      }
      node.set(std::string{GoneNpcsKey}, std::move(gone));
    }
  }
  // main_menu.c: writeSavegame keeps MAIN_STATE; only a finished game's (2) is written.
  if (state_->ending.cleared) {
    node.set(std::string{ClearedKey}, YamlNode::scalar("true"));
  }
  return node;
}

core::Result<void> FieldSave::read(const YamlNode& state) {
  YamlReader reader;
  state_->ending.map.reset();
  // main_menu.c: loadSavegame: MAIN_STATE comes back from the save; only a finished game's is
  // written.
  const YamlNode* cleared = state.isMapping() ? state.find(ClearedKey) : nullptr;
  const bool finished = cleared != nullptr && reader.boolean(*cleared);
  if (state.isMapping() && state.find(MapKey) == nullptr &&
      state.entries().size() == (cleared != nullptr ? 1U : 0U)) {
    // A game saved off the field keeps no place.
    if (auto done = reader.finish(true, messages::FieldStateText); !done) {
      return std::unexpected{done.error()};
    }
    state_->savedPlace.reset();
    state_->ending.cleared = finished;
    return {};
  }
  // The partner's place came after the player's: a save without it puts the partner next to him.
  if (!reader.expectKeys(state, messages::FieldStateText, {MapKey, PositionKey, YawKey},
                         {ClearedKey, PartnerPositionKey, PartnerYawKey, GoneNpcsKey})) {
    return std::unexpected{reader.error(messages::FieldStateText)};
  }
  FieldPlace place;
  const YamlNode& map = reader.field(state, MapKey);
  place.map = reader.ok() ? reader.text(map) : std::string{};
  place.spawn.position = positionIn(reader, reader.field(state, PositionKey), PositionKey);
  place.spawn.yaw = reader.number(reader.field(state, YawKey));
  if (state.find(PartnerPositionKey) != nullptr) {
    place.partner = assets::SpawnPoint{
        .position = positionIn(reader, reader.field(state, PartnerPositionKey), PartnerPositionKey),
        .yaw = reader.number(reader.field(state, PartnerYawKey))};
  }
  // A save from before the gone NPCs were kept has none: the map loads whole, as before.
  if (const YamlNode* gone = state.find(GoneNpcsKey); gone != nullptr) {
    for (const YamlNode& slot : reader.sequence(*gone, GoneNpcsKey)) {
      place.goneNpcs.push_back(reader.integer<std::size_t>(slot));
    }
  }
  auto done = reader.finish(std::move(place), messages::FieldStateText);
  if (!done) {
    return std::unexpected{done.error()};
  }
  state_->savedPlace = std::move(*done);
  state_->ending.cleared = finished;
  return {};
}

core::Result<YamlNode> RandomSave::write() const {
  YamlNode node = YamlNode::mapping();
  node.set(std::string{PartnerKey}, scalarOf(state_->partner.random().state()));
  node.set(std::string{SystemsKey}, scalarOf(state_->random.state()));
  return node;
}

core::Result<void> RandomSave::read(const YamlNode& state) {
  YamlReader reader;
  if (!reader.expectKeys(state, messages::RandomStateText, {PartnerKey, SystemsKey})) {
    return std::unexpected{reader.error(messages::RandomStateText)};
  }
  const auto partner =
      parsed<std::uint64_t>(reader, reader.field(state, PartnerKey), messages::NotARandomState);
  const auto systems =
      parsed<std::uint64_t>(reader, reader.field(state, SystemsKey), messages::NotARandomState);
  if (auto done = reader.finish(true, messages::RandomStateText); !done) {
    return std::unexpected{done.error()};
  }
  state_->partner.random().restoreState(partner);
  state_->random.restoreState(systems);
  return {};
}

core::Result<YamlNode> ModeSave::write() const {
  YamlNode node = YamlNode::mapping();
  node.set(std::string{ModeIdKey}, YamlNode::scalar(state_->mode.id));
  node.set(std::string{ModeBattleKey}, YamlNode::scalar(state_->mode.battle));
  if (!state_->mode.ownOptions.empty()) {
    YamlNode options = YamlNode::mapping();
    for (const game::modes::OptionPin& own : state_->mode.ownOptions) {
      options.set(own.option, YamlNode::scalar(own.value));
    }
    node.set(std::string{ModeOptionsKey}, std::move(options));
  }
  return node;
}

core::Result<void> ModeSave::read(const YamlNode& state) {
  YamlReader reader;
  if (!reader.expectKeys(state, messages::ModeStateText, {ModeIdKey},
                         {ModeBattleKey, ModeOptionsKey})) {
    return std::unexpected{reader.error(messages::ModeStateText)};
  }
  std::string mode = reader.text(reader.field(state, ModeIdKey));
  std::string battle{game::modes::DefaultBattle};
  if (const YamlNode* saved = state.find(ModeBattleKey); saved != nullptr) {
    battle = reader.text(*saved);
    if (reader.ok() && battle != game::modes::ClassicBattle &&
        battle != game::modes::FolderBattle) {
      reader.fail(*saved, core::formatMessage(messages::UnknownBattleSystem, battle));
    }
  }
  std::vector<game::modes::OptionPin> own;
  if (const YamlNode* saved = state.find(ModeOptionsKey); saved != nullptr) {
    for (const core::YamlEntry& entry : saved->entries()) {
      own.push_back({.option = entry.key, .value = reader.text(entry.value)});
    }
  }
  if (auto done = reader.finish(true, messages::ModeStateText); !done) {
    return std::unexpected{done.error()};
  }
  state_->mode.id = std::string{game::modes::currentModeId(mode)};
  state_->mode.battle = std::move(battle);
  state_->mode.ownOptions = std::move(own);
  return {};
}

core::Result<void> ModeSave::readMissing() {
  state_->mode.id = std::string{game::modes::DefaultMode};
  state_->mode.battle = std::string{game::modes::DefaultBattle};
  state_->mode.ownOptions.clear();
  return {};
}

core::Result<YamlNode> RandomizerSave::write() const {
  const game::randomizer::RunSettings& run = state_->randomizer.settings();
  const auto flag = [](bool on) { return YamlNode::scalar(on ? "true" : "false"); };
  YamlNode node = YamlNode::mapping();
  node.set(std::string{SeedKey},
           YamlNode::scalar(game::randomizer::seedText(run.seed), YamlNode::ScalarStyle::Quoted));
  node.set(std::string{EvolutionsKey}, flag(run.evolutions));
  node.set(std::string{LearnChanceKey},
           YamlNode::scalar(std::string{game::randomizer::nameOf(run.learnChance)},
                            YamlNode::ScalarStyle::Quoted));
  node.set(std::string{StarterKey}, flag(run.starter));
  node.set(std::string{EnemiesKey}, flag(run.enemies));
  node.set(std::string{ItemsKey}, flag(run.items));
  node.set(std::string{DropsKey}, flag(run.drops));
  return node;
}

core::Result<void> RandomizerSave::read(const YamlNode& state) {
  YamlReader reader;
  if (!reader.expectKeys(
          state, messages::RandomizerStateText,
          {SeedKey, EvolutionsKey, LearnChanceKey, StarterKey, EnemiesKey, ItemsKey, DropsKey})) {
    return std::unexpected{reader.error(messages::RandomizerStateText)};
  }
  game::randomizer::RunSettings run{.seed = 0,
                                    .evolutions =
                                        reader.boolean(reader.field(state, EvolutionsKey)),
                                    .learnChance = game::randomizer::LearnChance::Original,
                                    .starter = reader.boolean(reader.field(state, StarterKey)),
                                    .enemies = reader.boolean(reader.field(state, EnemiesKey)),
                                    .items = reader.boolean(reader.field(state, ItemsKey)),
                                    .drops = reader.boolean(reader.field(state, DropsKey))};
  const YamlNode& seed = reader.field(state, SeedKey);
  const std::string seedText = reader.text(seed);
  if (const auto code = game::randomizer::parseCode(seedText); code && !code->options) {
    run.seed = code->seed;
  } else if (reader.ok()) {
    reader.fail(seed, formatMessage(messages::NotARunSeed, seedText));
  }
  const YamlNode& learn = reader.field(state, LearnChanceKey);
  const std::string learnText = reader.text(learn);
  if (const auto chance = game::randomizer::learnChanceNamed(learnText)) {
    run.learnChance = *chance;
  } else if (reader.ok()) {
    reader.fail(learn, formatMessage(messages::NotALearnChance, learnText));
  }
  if (auto done = reader.finish(true, messages::RandomizerStateText); !done) {
    return std::unexpected{done.error()};
  }
  state_->randomizer.setSettings(run);
  return {};
}

core::Result<void> RandomizerSave::readMissing() {
  state_->randomizer.setSettings({});
  return {};
}

core::Result<void> SessionSerializers::addTo(game::save::SaveSections& sections) {
  for (auto& [name, serializer, migrations] :
       {SectionEntry{.name = ClockName, .serializer = &clock, .migrations = {}},
        SectionEntry{
            .name = PartnerName, .serializer = &partner, .migrations = partnerMigrations()},
        SectionEntry{.name = TamerName, .serializer = &tamer, .migrations = {}},
        SectionEntry{.name = FieldName, .serializer = &field, .migrations = {}},
        SectionEntry{.name = RandomName, .serializer = &random, .migrations = randomMigrations()},
        SectionEntry{.name = ModeName, .serializer = &mode, .migrations = {}},
        SectionEntry{.name = RandomizerName, .serializer = &randomizer, .migrations = {}},
        SectionEntry{.name = PacksSectionName, .serializer = &packs, .migrations = {}}}) {
    if (auto added = sections.add(std::string{name}, *serializer, migrations); !added) {
      return added;
    }
  }
  return {};
}

} // namespace dwe::session::sections

namespace dwe::session {

game::save::SaveSummary summaryFromSections(const game::save::SaveFile& file) {
  return {.slot = {},
          .tamer = {},
          .species = sections::sectionText(file, sections::PartnerName, sections::SpeciesKey),
          .nickname = {},
          .map = sections::sectionText(file, sections::FieldName, sections::MapKey),
          .mode = std::string{game::modes::currentModeId(
              sections::sectionText(file, sections::ModeName, sections::ModeIdKey))},
          .randomizer = sections::runCodeText(file)};
}

} // namespace dwe::session
