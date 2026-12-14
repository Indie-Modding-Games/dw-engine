#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <MapTable.hpp>
#include <TournamentArenas.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::session {

core::Result<void> TournamentArenas::readArenas(const ruleset::Section& section) {
  auto arena = game::tournament::parseArenaRules(section);
  if (!arena) {
    return std::unexpected{arena.error()};
  }
  arena_ = std::move(*arena);
  return {};
}

void TournamentArenas::readBoard(const core::YamlNode& stadium,
                                 std::optional<game::tournament::BracketRules> rules) {
  // An extraction made before dwx read the bracket's tables has none: the cups are fought without
  // the board.
  if (auto layout = game::tournament::parseBracketLayout(stadium); !layout) {
    core::logWarning("[port:tournament] STD_initializeBracket (std_main.c): {}; no bracket",
                     layout.error().message);
  } else if (*layout && rules) {
    bracketLayout_ = std::move(**layout);
    bracketRules_ = std::move(*rules);
    stadiumGrades_ = game::tournament::parseStadiumGrades(stadium);
  }
}

void TournamentArenas::clearBoard() {
  bracketLayout_.reset();
  bracketRules_.reset();
  stadiumGrades_.clear();
}

std::size_t TournamentArenas::arenaOf(std::string_view map) const {
  std::optional<std::int32_t> marked;
  if (files_ != nullptr) {
    if (const auto maps = assets::loadMapTable(*files_)) {
      const assets::MapEntry* entry = maps->find(map);
      marked = entry != nullptr ? entry->arena : std::nullopt;
    }
  }
  return game::tournament::arenaFor(*arena_, map, marked);
}

std::size_t TournamentArenas::arenaIndex(std::string_view map, std::string_view model) const {
  if (!model.empty()) {
    const auto found = std::ranges::find(arena_->arenas, model, &game::tournament::Arena::model);
    if (found != arena_->arenas.end()) {
      return static_cast<std::size_t>(found - arena_->arenas.begin());
    }
    core::logWarning("[collections] no arena with the model {}; the map's arena", model);
  }
  return arenaOf(map);
}

core::Result<TournamentArenaStage> TournamentArenas::arenaStage(std::string_view map,
                                                                std::string_view model) const {
  if (!arena_ || files_ == nullptr) {
    return core::fail("no arena rules");
  }
  const std::size_t index = arenaIndex(map, model);
  core::logDebug(
      "[port:tournament] STD_initializeTournament (std_setup.c:243): arena {} for map {}", index,
      map);
  return arenaStageAt(index);
}

core::Result<TournamentArenaStage> TournamentArenas::arenaStageAt(std::size_t index) const {
  if (!arena_ || files_ == nullptr) {
    return core::fail("no arena rules");
  }
  if (index >= arena_->arenas.size()) {
    return core::fail(std::format("no arena {}", index));
  }
  const game::tournament::Arena& arena = arena_->arenas.at(index);
  auto id = assets::AssetId::parse(arena.collision);
  if (!id) {
    return std::unexpected{id.error()};
  }
  auto bytes = files_->read(*id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto collision = assets::parseMapCollision(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!collision) {
    return std::unexpected{collision.error()};
  }
  return TournamentArenaStage{.model = arena.model,
                              .collision = std::move(*collision),
                              .start = game::tournament::arenaStart(arena),
                              .walkIn = arena.walkIn,
                              .partnerYaw = arena_->partnerYaw,
                              .rivalYaw = arena_->rivalYaw,
                              .camera = arena_->camera,
                              .musicFont = arena.musicFont,
                              .music = arena_->music};
}

std::optional<MatchMusic> TournamentArenas::matchMusicOf(std::string_view map,
                                                         std::string_view model) const {
  if (!arena_ || !arena_->music) {
    return std::nullopt;
  }
  const game::tournament::Arena& arena = arena_->arenas.at(arenaIndex(map, model));
  if (!arena.musicFont) {
    return std::nullopt;
  }
  return MatchMusic{.font = *arena.musicFont,
                    .fight = arena_->music->fight,
                    .won = arena_->music->won,
                    .lost = arena_->music->lost};
}

std::string TournamentArenas::cardImage(std::int32_t cup) const {
  return bracketRules_ ? game::tournament::bracketCardImage(*bracketRules_, stadiumGrades_, cup)
                       : std::string{};
}

} // namespace dwe::session
