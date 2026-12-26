#pragma once

#include <CardMarket.hpp>
#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <NameKeys.hpp>
#include <StoryAdapter.hpp>
#include <StoryDialogue.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "story_text_rows.hpp"

namespace dwe::app {

class FieldFeature;

// The rows of the story's textbox (script_textbox.c: showTextbox): the speaker's name in its
// colour, then the page with the names and numbers its codes ask for.
class StoryPageText {
public:
  // Without the card shops the lines that name a duel card keep their codes.
  StoryPageText(const ui::Ui& ui, session::StoryAdapter& story, const session::GameSession& session,
                const session::CardMarket* market)
      : ui_{&ui}, story_{&story}, session_{&session}, market_{market} {}

  [[nodiscard]] std::vector<TextRow> rowsOf(const game::story::DialogueView& view,
                                            const FieldFeature& scene,
                                            const assets::DigimonTable* species) const;

private:
  [[nodiscard]] std::string speakerName(const game::story::Speaker& speaker,
                                        const FieldFeature& scene,
                                        const assets::DigimonTable* species) const;
  [[nodiscard]] std::int64_t nameColor(const game::story::Speaker& speaker) const;
  [[nodiscard]] std::string tamerName(const screens::NameKeys& names) const;
  [[nodiscard]] std::string partnerName(const screens::NameKeys& names) const;
  [[nodiscard]] std::string pageText(const std::string& key,
                                     const assets::DigimonTable* species) const;
  // What a code of the page writes; nullopt leaves the code as it is.
  [[nodiscard]] std::optional<std::string> fill(std::string_view tag,
                                                const screens::NameKeys& names) const;
  [[nodiscard]] std::optional<std::size_t> variable(std::int32_t number) const;

  const ui::Ui* ui_;
  session::StoryAdapter* story_;
  const session::GameSession* session_;
  const session::CardMarket* market_;
};

// The character's record: the NPC on the map with that script id (script_value.c:
// scriptIdToEntityId), else the map's first record with it.
[[nodiscard]] const assets::MapNpc* storyCharacterOf(const FieldFeature& scene,
                                                     std::int64_t script);

} // namespace dwe::app
