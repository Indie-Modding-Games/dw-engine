#pragma once

#include <CollectionsCupList.hpp>

#include <string_view>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
class MedalsAdapter;
class TournamentAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

inline constexpr std::string_view CollectionsDocument = "collections";

struct CollectionViewsDesc {
  session::GameSession* session = nullptr;
  ui::Ui* ui = nullptr;
  // Each may be null: its page then lists nothing.
  const session::MedalsAdapter* medals = nullptr;
  const session::TournamentAdapter* tournament = nullptr;
  const assets::DigimonTable* species = nullptr;
};

// The collections screen (ui/collections): the medal grid and the arena's cup list, published
// while it is open (apps/docs/modding/collections.md).
class CollectionViews {
public:
  explicit CollectionViews(CollectionViewsDesc desc) : desc_(desc) {}

  // Once per frame.
  void update();

private:
  void publishMedals() const;
  void publishCups();

  CollectionViewsDesc desc_;
  game::collections::CupFilter filter_ = game::collections::CupFilter::All;
  bool shown_ = false;
};

} // namespace dwe::app
