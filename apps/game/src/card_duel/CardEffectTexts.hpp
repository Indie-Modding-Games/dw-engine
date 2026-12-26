#pragma once

#include <LocalizationCatalog.hpp>
#include <TextTable.hpp>
#include <VirtualFileSystem.hpp>

#include <string_view>

namespace dwe::game::card_duel {
class CardDuelData;
}

namespace dwe::app {

// The text of every card whose effect has all its words in `texts`, a language's own, by the key of
// the card pack's text (duel_cards.card_text.<card>). A card with a word missing has none, so it
// shows whole in English.
[[nodiscard]] assets::TextTable cardEffectTexts(const game::card_duel::CardDuelData& data,
                                                const assets::TextTable& texts,
                                                std::string_view language);

// Has the catalog write the texts of the pack's cards in the languages the pack has none in, and in
// English those of duel/texts, whose effect the pack tells wrong.
void writeCardEffects(localization::Catalog& catalog, const assets::VirtualFileSystem& files);

} // namespace dwe::app
