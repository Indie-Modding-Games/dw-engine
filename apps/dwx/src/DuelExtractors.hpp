#pragma once

#include <span>

#include "extractor.hpp"

// The extractors of the card game's disc (apps/docs/formats/card-duel.md). They write the duel_base
// pack: the cards, decks and computer lists the rules read (duel/cards, duel/decks, duel/ai), the
// card art, and the names and texts as a text table.
namespace dwe::dwx {

// The registry of the card game's disc, in the order runExtractors tries them.
std::span<const Extractor> duelExtractors();

} // namespace dwe::dwx
