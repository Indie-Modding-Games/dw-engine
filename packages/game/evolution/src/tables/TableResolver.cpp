#include "tables/TableResolver.hpp"

#include <EvolutionMessages.hpp>
#include <EvolutionTables.hpp>

#include <algorithm>
#include <charconv>
#include <system_error>
#include <utility>

namespace dwe::game::evolution {

namespace {

// A reference as dwx writes it: an id, nothing, or a raw number outside the referenced table.
std::optional<std::int32_t> rawNumber(std::string_view text) {
  const char* last = text.data() + text.size();
  std::int32_t number = 0;
  const std::from_chars_result read = std::from_chars(text.data(), last, number);
  return read.ec == std::errc{} && read.ptr == last ? std::optional{number} : std::nullopt;
}

// Whether the Digimon table has a row whose original index is `index`.
bool hasDigimonIndex(const assets::DigimonTable& table, std::int32_t index) {
  return std::ranges::any_of(table.digimon,
                             [&](const assets::DigimonRow& row) { return row.index == index; });
}

} // namespace

std::optional<Species> TableResolver::species(const assets::TableReference& reference,
                                              std::string_view where) {
  if (!reference) {
    return std::nullopt;
  }
  if (const assets::DigimonRow* entry = digimon_->find(*reference); entry != nullptr) {
    return entry->index;
  }
  if (const auto number = rawNumber(*reference); number) {
    return hasDigimonIndex(*digimon_, *number) ? number : std::nullopt;
  }
  fail(messages::formatMessage(messages::UnknownReference, where, messages::DigimonWhat,
                               *reference));
  return std::nullopt;
}

std::optional<std::string> TableResolver::move(const assets::TableReference& reference,
                                               std::string_view digimon) {
  if (!reference) {
    return std::nullopt;
  }
  if (const assets::MoveEntry* entry = moves_->find(*reference); entry != nullptr) {
    return entry->id;
  }
  if (const auto number = rawNumber(*reference); number) {
    if (const assets::MoveEntry* entry = moves_->findByOriginalIndex(*number); entry != nullptr) {
      return entry->id;
    }
  }
  fail(messages::formatMessage(messages::UnknownMove, DigimonTableRole, digimon, *reference));
  return std::nullopt;
}

void TableResolver::fail(std::string problem) {
  if (!error_) {
    error_ = core::Error{std::move(problem)};
  }
}

std::optional<Species> ownerOf(std::optional<Species> named, std::optional<std::int32_t> place,
                               Species first) {
  if (named) {
    return named;
  }
  if (place) {
    return *place + first;
  }
  return std::nullopt;
}

Level levelFrom(std::int32_t level) {
  if (level < static_cast<std::int32_t>(Level::None) ||
      level > static_cast<std::int32_t>(Level::Ultimate)) {
    return Level::None;
  }
  return static_cast<Level>(level);
}

} // namespace dwe::game::evolution
