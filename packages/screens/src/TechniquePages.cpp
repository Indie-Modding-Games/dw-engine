#include <ContentId.hpp>
#include <TechniquePages.hpp>

#include <algorithm>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <tuple>

namespace dwe::screens {

namespace {

using game::battle::MoveRef;

constexpr std::size_t Unlisted = std::numeric_limits<std::size_t>::max();

// Where the added specialties list the move: its specialty's place, then its own.
std::size_t listedAt(std::span<const ruleset::AddedSpecialty> added, const std::string& id) {
  std::size_t place = 0;
  for (const ruleset::AddedSpecialty& specialty : added) {
    for (const std::string& technique : specialty.techniques) {
      if (technique == id) {
        return place;
      }
      ++place;
    }
  }
  return Unlisted;
}

bool packTechnique(const game::battle::BattleMove& move) {
  const auto id = assets::ContentId::parse(move.id);
  return id && id->isNamespaced() && (move.learnable || move.learnChances.has_value());
}

struct PageEntry {
  std::int32_t special = 0;
  std::size_t listed = Unlisted;
  std::int32_t index = 0;
  MoveRef ref = 0;
};

std::vector<PageEntry> pageEntriesOf(const game::battle::MoveCatalog& catalog,
                                     std::span<const ruleset::AddedSpecialty> added) {
  std::vector<PageEntry> entries;
  for (MoveRef ref = 0; ref < catalog.size(); ++ref) {
    const game::battle::BattleMove& move = catalog.at(ref);
    if (move.finisher || catalog.find(move.id) != ref) {
      continue;
    }
    const std::size_t listed = listedAt(added, move.id);
    if (listed != Unlisted || packTechnique(move)) {
      entries.push_back(
          {.special = move.special, .listed = listed, .index = move.index, .ref = ref});
    }
  }
  std::ranges::sort(entries, {}, [](const PageEntry& entry) {
    return std::tuple{entry.special, entry.listed, entry.index};
  });
  return entries;
}

void endRow(TechniquePagesLayout& layout) {
  layout.cells.resize(layout.rowSpecials.size() * TechniqueGridColumns);
}

} // namespace

TechniquePagesLayout techniquePagesOf(const game::battle::MoveCatalog& catalog,
                                      std::span<const ruleset::AddedSpecialty> added) {
  TechniquePagesLayout layout;
  std::optional<std::int32_t> special;
  for (const PageEntry& entry : pageEntriesOf(catalog, added)) {
    if (special != entry.special || layout.cells.size() % TechniqueGridColumns == 0) {
      endRow(layout);
      layout.rowSpecials.push_back(entry.special);
      special = entry.special;
    }
    layout.cells.emplace_back(entry.ref);
  }
  const std::size_t pages = (layout.rowSpecials.size() + TechniqueGridRows - 1) / TechniqueGridRows;
  layout.rowSpecials.resize(pages * TechniqueGridRows, -1);
  endRow(layout);
  return layout;
}

TechniquePagesView techniquePagesViewOf(std::span<const ruleset::AddedSpecialty> added,
                                        const TechniqueSources& from) {
  const game::battle::MoveCatalog& catalog = *from.catalog;
  const TechniquePagesLayout layout = techniquePagesOf(catalog, added);
  TechniquePagesView pages{.choices = {},
                           .rowSpecials = layout.rowSpecials,
                           .specialties = {added.begin(), added.end()}};
  pages.choices.reserve(layout.cells.size());
  for (const std::optional<MoveRef>& ref : layout.cells) {
    pages.choices.push_back(ref ? techniqueChoiceOf(catalog.at(*ref).index, from)
                                : TechniqueChoiceView{});
  }
  return pages;
}

std::size_t techniquePageCount(const TechniquePagesView& pages) {
  return 1 + pages.choices.size() / TechniquePageCells;
}

void addTechniquePageSettings(ScreenSettings& settings, const TechniquePagesView& pages) {
  settings.push_back(
      {.name = "partner.technique.pages", .value = static_cast<double>(techniquePageCount(pages))});
  for (std::size_t index = 0; index < pages.choices.size(); ++index) {
    addTechniqueChoiceSettings(settings, TechniquePageCells + index, pages.choices[index]);
  }
  for (std::size_t row = 0; row < pages.rowSpecials.size(); ++row) {
    settings.push_back(
        {.name = std::format("partner.technique.row.{}.special", TechniqueGridRows + row),
         .value = static_cast<double>(pages.rowSpecials[row])});
  }
  for (std::size_t index = 0; index < pages.specialties.size(); ++index) {
    const ruleset::AddedSpecialty& specialty = pages.specialties[index];
    const std::size_t special = game::battle::SpecialCount + index;
    settings.push_back(
        {.name = std::format("partner.specialty.{}.name", special), .value = specialty.nameKey});
    settings.push_back(
        {.name = std::format("partner.specialty.{}.icon", special), .value = specialty.icon});
  }
}

} // namespace dwe::screens
