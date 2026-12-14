#pragma once

#include <CollectionsCupList.hpp>

#include <optional>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
class TournamentAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

struct CupListSources {
  const session::GameSession* session = nullptr;
  const session::TournamentAdapter* tournament = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The partner as a cup's entry rules see it; none outside a game or for an unknown species.
[[nodiscard]] std::optional<game::collections::CupEntrant>
cupPartnerEntrant(const session::GameSession* session, const assets::DigimonTable* species);

// The cup list's rows that pass the filter: name, grade, banner, won, today, tomorrow, entry rules
// and whether the partner meets them, and a curling cup's match.
void publishCupList(ui::Ui& ui, const CupListSources& sources, game::collections::CupFilter filter);

} // namespace dwe::app
