#include <BattleMessages.hpp>
#include <BattleTables.hpp>
#include <RulesetPatches.hpp>
#include <SessionMessages.hpp>
#include <SpeciesExtra.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session {

namespace {

// The roles of the tables in rules/<id>/ruleset.yaml.
constexpr std::string_view DigimonTableRole = "digimon";
constexpr std::string_view MoveTableRole = "moves";

template <typename Table>
core::Result<Table> loadTable(const assets::VirtualFileSystem* files, const ruleset::Ruleset& rules,
                              std::string_view role,
                              core::Result<Table> (*load)(const assets::VirtualFileSystem&,
                                                          const assets::AssetId&)) {
  if (files == nullptr) {
    return core::fail(std::string{messages::BattleNeedsTables});
  }
  const assets::AssetId* id = rules.table(role);
  if (id == nullptr) {
    return core::fail(messages::formatMessage(messages::NoMoveTable, role));
  }
  return load(*files, *id);
}

// Writes a value into the one already handed out, or keeps it as the first.
template <typename Value>
void keepInPlace(std::unique_ptr<Value>& held, Value&& value) {
  if (held) {
    *held = std::move(value);
  } else {
    held = std::make_unique<Value>(std::move(value));
  }
}

} // namespace

core::Result<void> BattleSpeciesRows::load(const assets::VirtualFileSystem* files,
                                           const ruleset::Ruleset& rules) {
  if (!table_) {
    // With the ruleset's species patches (moves of the hidden content's partners).
    auto digimon = files == nullptr || rules.table(DigimonTableRole) == nullptr
                       ? loadTable<assets::DigimonTable>(files, rules, DigimonTableRole,
                                                         assets::loadDigimonTable)
                       : ruleset::loadPatchedDigimonTable(*files, rules);
    if (!digimon) {
      return std::unexpected{digimon.error()};
    }
    table_ = std::move(*digimon);
  }
  borrowMoves();
  return {};
}

const assets::DigimonRow* BattleSpeciesRows::rowOf(std::string_view species) const {
  if (const auto borrowed = borrowed_.find(species); borrowed != borrowed_.end()) {
    return &borrowed->second;
  }
  return table_ ? table_->find(species) : nullptr;
}

void BattleSpeciesRows::borrowMoves() {
  borrowed_.clear();
  // The developer's evolve makes any species with a model the partner: one whose row lists no move
  // (an enemy's copy of a partner form) fights with its stand-in's list, and a story scene's copy
  // that holds one filler move in every slot (Greymon's and MetalGreymon's) with its namesake's.
  // No partner of the game has such a row.
  for (const assets::DigimonRow& row : table_->digimon) {
    if (row.boneCount <= 0) {
      continue;
    }
    const bool filler = assets::listsMoves(row) && assets::listsFillerMoves(row);
    if (assets::listsMoves(row) && !filler) {
      continue;
    }
    const auto ownList = [](const assets::DigimonRow& other) {
      return assets::listsMoves(other) && !assets::listsFillerMoves(other);
    };
    const assets::DigimonRow* standIn = assets::standInRow(*table_, row, ownList);
    if (standIn == nullptr || (filler && standIn->name != row.name)) {
      continue;
    }
    assets::DigimonRow borrowed = row;
    borrowed.moves = standIn->moves;
    borrowed_.insert_or_assign(row.id, std::move(borrowed));
  }
}

BattleTables::BattleTables(const assets::VirtualFileSystem* files,
                           std::optional<assets::DigimonTable> digimon,
                           std::optional<assets::MoveTable> moves)
    : files_(files), species_(std::move(digimon)),
      moves_{.table = std::move(moves), .patchedBy = std::nullopt} {}

core::Result<void> BattleTables::loadMoves(const ruleset::Ruleset& rules) {
  const bool patches = !rules.tablePatches(MoveTableRole).empty();
  if (files_ != nullptr &&
      (patches ? moves_.patchedBy != rules.id() : moves_.patchedBy.has_value())) {
    moves_.table.reset();
    moves_.patchedBy = patches ? std::optional{rules.id()} : std::nullopt;
  }
  if (moves_.table) {
    return {};
  }
  auto moves =
      files_ != nullptr && patches && rules.table(MoveTableRole) != nullptr
          ? ruleset::loadRulesetMoveTable(*files_, rules)
          : loadTable<assets::MoveTable>(files_, rules, MoveTableRole, assets::loadMoveTable);
  if (!moves) {
    return std::unexpected{moves.error()};
  }
  moves_.table = std::move(*moves);
  return {};
}

core::Result<void> BattleTables::read(const ruleset::Ruleset& rules) {
  if (auto loaded = species_.load(files_, rules); !loaded) {
    return loaded;
  }
  if (auto loaded = loadMoves(rules); !loaded) {
    return loaded;
  }
  auto section = rules.requireSection(game::battle::SectionName);
  if (!section) {
    return std::unexpected{section.error()};
  }
  auto battleRules = game::battle::readBattleRules(**section);
  if (!battleRules) {
    return std::unexpected{battleRules.error()};
  }
  if (auto added = game::battle::applyRulesetAdditions(*battleRules, rules); !added) {
    return added;
  }
  // A ruleset's species patches (the hidden content): the species whose effect points a new
  // partner's moves use (effects.original_types).
  auto extra = ruleset::readSpeciesExtra(rules);
  if (!extra) {
    return std::unexpected{extra.error()};
  }
  for (const auto& [id, patch] : extra->species) {
    if (patch.effectType) {
      battleRules->effects.originalTypes.insert_or_assign(id, *patch.effectType);
    }
  }
  auto catalog = game::battle::MoveCatalog::build(*moves_.table, *battleRules);
  if (!catalog) {
    return std::unexpected{catalog.error()};
  }
  if (auto read = forms_.read(rules, *extra, species_, *catalog); !read) {
    return read;
  }
  auto movesSection = rules.requireSection(PartnerMovesSection);
  if (!movesSection) {
    return std::unexpected{movesSection.error()};
  }
  auto moveRules = readPartnerMoveRules(**movesSection);
  if (!moveRules) {
    return std::unexpected{moveRules.error()};
  }
  section_ = **section;
  keepInPlace(rules_, std::move(*battleRules));
  keepInPlace(catalog_, std::move(*catalog));
  moveRules_ = *moveRules;
  return {};
}

std::optional<MoveSlot> finisherSlot(const assets::DigimonRow& row,
                                     const game::battle::MoveCatalog& catalog) {
  for (std::size_t slot = row.moves.size(); slot-- > 0;) {
    const std::optional<std::string>& move = row.moves.at(slot);
    if (!move) {
      continue;
    }
    if (const auto ref = catalog.find(*move); ref && catalog.at(*ref).finisher) {
      return static_cast<MoveSlot>(slot);
    }
  }
  return std::nullopt;
}

} // namespace dwe::session
