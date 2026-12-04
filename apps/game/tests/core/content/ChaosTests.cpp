// The chaos test (D11, apps/docs/architecture/optional-content.md): optional content removed or
// broken at random, and each time the game mounts, starts, loads a save made with all of it, plays
// and saves again without losing what it could not load.

#include <LoadReport.hpp>
#include <dwe/assets/OriginalSpeciesTables.hpp>
#include <dwe/core/yaml.hpp>
#include <dwe/game/save/save_file.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/game_systems.hpp>
#include <dwe/test_support/temp_folder.hpp>
#include <dwe/test_support/user_assets.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "content_mount.hpp"
#include "options.hpp"

namespace dwe::app {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view ModSpecies = "example_mod:pebblemon";
constexpr std::uint32_t Seeds = 8;
constexpr int PlayTicks = 600;
constexpr double TickSeconds = 0.1;

enum class Fate : std::uint8_t { Kept, Removed, Broken };

constexpr std::array<std::string_view, 3> FateNames{"kept", "removed", "broken"};

// A piece of optional content: where it comes from, where it goes and the file that breaks it.
struct Piece {
  fs::path source;
  fs::path target;
  fs::path brittle;
};

template <typename T>
std::string errorOf(const core::Result<T>& result) {
  return result ? std::string{} : result.error().message;
}

core::YamlNode standInTable(std::string_view role) {
  std::ifstream stream{fs::path{DWE_STAND_IN_TABLES} / std::format("{}.yaml", role)};
  const std::string text{std::istreambuf_iterator<char>{stream}, {}};
  auto parsed = core::parseYaml(text);
  REQUIRE_MESSAGE(parsed.has_value(), errorOf(parsed));
  return std::move(*parsed);
}

// The sim's made-up species as dwx writes the disc's: one folder each, no per-species table.
void writeStandInSpecies(const fs::path& base) {
  auto evolution = core::parseYaml("requirements: []\nstats_gains: []\npaths: []\n");
  REQUIRE(evolution.has_value());
  auto folders = assets::splitOriginalTables({.digimon = standInTable("digimon"),
                                              .raise = standInTable("raise"),
                                              .evolution = std::move(*evolution),
                                              .chart = std::nullopt,
                                              .englishNames = {}});
  REQUIRE_MESSAGE(folders.has_value(), errorOf(folders));
  for (const auto& [path, node] : *folders) {
    auto text = core::emitYaml(node);
    REQUIRE(text.has_value());
    fs::create_directories((base / path).parent_path());
    std::ofstream{base / path} << *text;
  }
}

// A content folder with a stand-in base pack (the sim's made-up species and tables), for CI.
fs::path standInContent(const fs::path& root) {
  const fs::path base = root / "content/base";
  fs::create_directories(base / "data");
  std::ofstream{base / "pack.yaml"} << "id: base\nversion: 0.1.0\nlayer: base\n";
  for (const std::string_view role : {"training", "item_effects", "shops"}) {
    std::ofstream{base / std::format("data/{}.yaml", role)} << std::format("{}: []\n", role);
  }
  for (const std::string_view role : {"moves", "items"}) {
    fs::copy_file(fs::path{DWE_STAND_IN_TABLES} / std::format("{}.yaml", role),
                  base / std::format("data/{}.yaml", role));
  }
  writeStandInSpecies(base);
  return root / "content";
}

// The optional content of a test world: mods and an installed species, put back, removed or
// broken by seed.
class ChaosWorld {
public:
  ChaosWorld(fs::path root, fs::path content) : root_(std::move(root)) {
    options_.content = std::move(content);
    options_.mods = {root_ / "mods"};
    options_.species = root_ / "species";
    const fs::path mods{DWE_TEST_MODS_DIR};
    pieces_ = {Piece{.source = mods / "example_mod",
                     .target = root_ / "mods/example_mod",
                     .brittle = "data/digimon.yaml"},
               Piece{.source = mods / "game_mode/practice_mode",
                     .target = root_ / "mods/practice_mode",
                     .brittle = "modes/practice/mode.yaml"},
               Piece{.source = fs::path{DWE_SPECIES_EXAMPLES} / "sample.pebblemon",
                     .target = root_ / "species/sample.pebblemon",
                     .brittle = "species.yaml"}};
    unleash(std::vector<Fate>(pieces_.size(), Fate::Kept));
  }

  void unleash(const std::vector<Fate>& fates) {
    for (std::size_t index = 0; index < pieces_.size(); ++index) {
      const Piece& piece = pieces_[index];
      fs::remove_all(piece.target);
      if (fates[index] == Fate::Removed) {
        continue;
      }
      fs::create_directories(piece.target);
      fs::copy(piece.source, piece.target, fs::copy_options::recursive);
      if (fates[index] == Fate::Broken) {
        std::ofstream{piece.target / piece.brittle, std::ios::trunc} << "{ not: [yaml\n";
      }
    }
  }

  [[nodiscard]] std::vector<Fate> roll(std::uint32_t seed) const {
    std::mt19937 random{seed};
    std::uniform_int_distribution<int> fate{0, 2};
    std::vector<Fate> fates;
    fates.reserve(pieces_.size());
    for (std::size_t index = 0; index < pieces_.size(); ++index) {
      fates.push_back(static_cast<Fate>(fate(random)));
    }
    return fates;
  }

  [[nodiscard]] const Options& options() const { return options_; }

private:
  fs::path root_;
  Options options_;
  std::vector<Piece> pieces_;
};

std::string describe(const std::vector<Fate>& fates) {
  std::string text;
  for (const Fate fate : fates) {
    text += std::format("{} ", FateNames[static_cast<std::size_t>(fate)]);
  }
  return text;
}

std::unique_ptr<session::GameSession> newGame(const assets::VirtualFileSystem& files,
                                              std::optional<ruleset::Ruleset> rules) {
  session::GameSystems systems = session::createGameSystems(files);
  auto session = session::GameSession::create({.files = &files,
                                               .rulesetId = std::string{ruleset::OriginalRuleset},
                                               .rules = std::move(rules),
                                               .species = nullptr,
                                               .seed = 3,
                                               .storage = nullptr,
                                               .gameVersion = "chaos",
                                               .wallClock = {},
                                               .sound = nullptr,
                                               .systems = std::move(systems.systems)});
  REQUIRE_MESSAGE(session.has_value(), errorOf(session));
  auto started = (*session)->startNewGame();
  REQUIRE_MESSAGE(started.has_value(), errorOf(started));
  return std::move(*session);
}

std::unique_ptr<content::GameContent> mounted(const ChaosWorld& world,
                                              modules::LoadReport& report) {
  auto content = mountGameContent(world.options(), false, report);
  REQUIRE_MESSAGE(content.has_value(), errorOf(content));
  return std::move(*content);
}

// A save of the whole world: the mod's species as the partner.
game::save::SaveFile fullSave(const ChaosWorld& world) {
  modules::LoadReport report;
  const auto content = mounted(world, report);
  auto rules = ruleset::loadRuleset(content->files(), ruleset::OriginalRuleset);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  REQUIRE(rules->setValue("new_game", "partner", std::format("\"{}\"", ModSpecies)).has_value());
  const auto session = newGame(content->files(), std::move(*rules));
  session->tick(1.0);
  auto file = session->saveFile();
  REQUIRE_MESSAGE(file.has_value(), errorOf(file));
  return std::move(*file);
}

std::string savedPartner(const game::save::SaveFile& file) {
  const core::YamlNode* species = file.sections.at("partner").state.find("species");
  CHECK(species != nullptr);
  return species == nullptr ? std::string{} : species->text();
}

// Mounts the world as it is, loads the save, plays and saves again.
std::optional<game::save::SaveFile> playThrough(const ChaosWorld& world,
                                                const game::save::SaveFile& saved) {
  modules::LoadReport report;
  const auto content = mounted(world, report);
  const auto session = newGame(content->files(), std::nullopt);
  const auto loaded = session->loadFile(saved);
  CHECK_MESSAGE(loaded.has_value(), errorOf(loaded));
  if (!loaded) {
    return std::nullopt;
  }
  for (int tick = 0; tick < PlayTicks; ++tick) {
    session->tick(TickSeconds);
  }
  auto resaved = session->saveFile();
  CHECK_MESSAGE(resaved.has_value(), errorOf(resaved));
  if (!resaved) {
    return std::nullopt;
  }
  CHECK(savedPartner(*resaved) == ModSpecies);
  return std::move(*resaved);
}

void runChaos(const fs::path& root, const fs::path& content) {
  ChaosWorld world{root, content};
  game::save::SaveFile save = fullSave(world);
  std::vector<std::vector<Fate>> rounds{std::vector<Fate>(3, Fate::Removed),
                                        std::vector<Fate>(3, Fate::Broken)};
  for (std::uint32_t seed = 1; seed <= Seeds; ++seed) {
    rounds.push_back(world.roll(seed));
  }
  for (const std::vector<Fate>& fates : rounds) {
    CAPTURE(describe(fates));
    world.unleash(fates);
    auto played = playThrough(world, save);
    if (!played) {
      return;
    }
    save = std::move(*played);
  }
  world.unleash(std::vector<Fate>(3, Fate::Kept));
  modules::LoadReport report;
  const auto whole = mounted(world, report);
  const auto session = newGame(whole->files(), std::nullopt);
  const auto loaded = session->loadFile(save);
  CHECK_MESSAGE(loaded.has_value(), errorOf(loaded));
  if (!loaded) {
    return;
  }
  CHECK(session->partner().state().species == ModSpecies);
  CHECK_FALSE(session->partner().standingInFor().has_value());
}

TEST_CASE("chaos: optional content removed or broken at random never stops the game, and the save "
          "keeps what it could not load") {
  const test_support::TempFolder root;
  runChaos(root.path(), standInContent(root.path()));
}

TEST_CASE("the user's disc, extracted: chaos on the extracted content") {
  const std::optional<fs::path> content = test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the chaos test on extracted content");
    return;
  }
  const test_support::TempFolder root;
  runChaos(root.path(), *content);
}

} // namespace
} // namespace dwe::app
