#pragma once

#include <BattleMoves.hpp>
#include <PartnerStatusView.hpp>
#include <ScreenSettings.hpp>
#include <Specialties.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::screens {

// A page of the technique grid: 7 rows of 8 cells, the original's whole grid.
inline constexpr std::size_t TechniqueGridColumns = 8;
inline constexpr std::size_t TechniqueGridRows = 7;
inline constexpr std::size_t TechniquePageCells = TechniqueGridColumns * TechniqueGridRows;

// The grid's pages after the original's: the techniques a pack adds, a row per specialty (more
// when it has over eight), seven rows a page.
struct TechniquePagesLayout {
  // Per cell: the catalog entry of its technique, none for an empty cell.
  std::vector<std::optional<game::battle::MoveRef>> cells;
  // Per row: its specialty, -1 for an empty row.
  std::vector<std::int32_t> rowSpecials;
};

// Where a cell of the grid comes from: the partner's species, moves and variants.
struct TechniqueSources {
  const assets::DigimonRow* species;
  const session::PartnerMoves* moves;
  const game::battle::MoveCatalog* catalog;
  const game::battle::MoveVariants* variants;
  const NameKeys* names;
};

// What the partner page shows on those pages, beside PartnerStatusView's original grid.
struct TechniquePagesView {
  // Choice 56 onwards, page by page.
  std::vector<TechniqueChoiceView> choices;
  std::vector<std::int32_t> rowSpecials;
  // The ruleset's added specialties (BattleRules affinity.added), special 7 onwards.
  std::vector<ruleset::AddedSpecialty> specialties;
};

// The techniques of the added specialties (their `techniques`), then any other a pack adds that
// can be learned, by specialty; the finishers and the original's techniques stay out.
[[nodiscard]] TechniquePagesLayout techniquePagesOf(const game::battle::MoveCatalog& catalog,
                                                    std::span<const ruleset::AddedSpecialty> added);

// The partner's cells on the pages, as setTechniqueChoices fills the original grid's.
[[nodiscard]] TechniquePagesView
techniquePagesViewOf(std::span<const ruleset::AddedSpecialty> added, const TechniqueSources& from);

// The pages of the grid: 1 for the original's alone.
[[nodiscard]] std::size_t techniquePageCount(const TechniquePagesView& pages);

// partner.technique.pages, partner.technique.choice.<56 onwards>.*,
// partner.technique.row.<n>.special for the rows past the first page and partner.specialty.<n>.name
// / icon for the added specialties.
void addTechniquePageSettings(ScreenSettings& settings, const TechniquePagesView& pages);

// One cell of the grid for the technique numbered `number` (PartnerStatusView.cpp).
[[nodiscard]] TechniqueChoiceView techniqueChoiceOf(std::int32_t number,
                                                    const TechniqueSources& from);

// The partner.technique.choice.<index>.* settings of one cell (PartnerStatusView.cpp).
void addTechniqueChoiceSettings(ScreenSettings& settings, std::size_t index,
                                const TechniqueChoiceView& choice);

} // namespace dwe::screens
