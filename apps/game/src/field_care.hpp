#pragma once

#include <FieldItemsAdapter.hpp>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "care/field/CareBins.hpp"
#include "care/field/CareHud.hpp"
#include "care/field/CarePose.hpp"
#include "care/field/CareTarget.hpp"
#include "field_pile_share.hpp"

namespace dwe::assets {
class VirtualFileSystem;
struct DigimonTable;
class ItemTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
class PoopAdapter;
class PoopCareAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::game::story {
class SoundPort;
} // namespace dwe::game::story

namespace dwe::app {

class FieldFeature;

// The keys the poop cleanup reads on a tick: the action key next to a pile or a bin, and the scoop
// key, which does what the prompt shows or, with none, reaches further.
struct CareKeys {
  bool confirm = false;
  bool scoop = false;
};

// The poop cleanup on the field (session::PoopCareAdapter, apps/docs/reference/poop-care.md): next
// to a pile the action key scoops it into the bag (the player crouches on the ruleset's pickup
// clip), next to a bin it empties the bag; the scoop key does the same from further away, turning
// the player to it. The bins of field/trash_bins are drawn and solid. The care_hud document shows
// the prompt, the hint toward the next pile or bin, the bag, the points and the notices; recruited
// File City
// residents met on the way may praise the player. Off, it draws, holds and says nothing.
class FieldCare {
public:
  // Everything must outlive this object.
  FieldCare(session::GameSession& session, session::PoopCareAdapter& care,
            session::PoopAdapter& poop, ui::Ui& ui, game::story::SoundPort* sound);

  void loadBins(const assets::VirtualFileSystem& files) { bins_.load(files, *care_); }
  void setNames(const assets::DigimonTable* species, const assets::ItemTable* items) {
    hud_.notices().setNames(species, items);
  }
  void setPickup(std::optional<std::uint32_t> clip, std::optional<session::SoundCue> sound) {
    pose_.setPickup(clip, sound);
  }
  // The recruited residents of File City, by species number.
  void setResidents(std::vector<std::int32_t> species) { residents_ = std::move(species); }
  // A co-op guest's scoops are asked of the host first.
  void setCoopGuest(FieldPileShare* share) { share_ = share; }

  // Makes the current map's bins solid; after each map entry.
  void enterMap(FieldFeature& scene);
  // Before the field ticks, while it is idle: the prompt and the hint, a confirm it takes
  // (returned), the scoop key, the scoop's pose and the residents met.
  bool tick(FieldFeature& scene, CareKeys keys, double seconds, bool walking);
  // Draws the current map's bins and publishes the HUD's settings, once a frame; the prompt and the
  // hint only while the field shows its prompts (fieldPromptsShown).
  void show(FieldFeature& scene, bool promptsShown);
  // The pile the co-op host granted or refused.
  void settleScoop(FieldFeature& scene);

private:
  void scoop(FieldFeature& scene, game::partner::Tile tile);

  session::GameSession* session_;
  session::PoopCareAdapter* care_;
  session::PoopAdapter* poop_;
  FieldPileShare* share_ = nullptr;
  std::vector<std::int32_t> residents_;
  CareBins bins_;
  CareTarget target_;
  CarePose pose_;
  CareHud hud_;
};

} // namespace dwe::app
