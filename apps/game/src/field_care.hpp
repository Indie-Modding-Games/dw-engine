#pragma once

#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/item_table.hpp>
#include <dwe/game/carer/bins.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/session/field_items_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/poop_adapter.hpp>
#include <dwe/session/poop_care_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <deque>
#include <optional>
#include <string>
#include <vector>

#include "field_pile_share.hpp"

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

class FieldFeature;

inline constexpr std::string_view CareHudDocument = "care_hud";
inline constexpr std::string_view CareAchievementsDocument = "care_achievements";

// The poop cleanup on the field (session::PoopCareAdapter, apps/docs/reference/poop-care.md): next
// to a pile the action key scoops it into the bag (the player crouches on the ruleset's pickup
// clip), next to a bin it empties the bag; the bins of field/trash_bins are drawn and solid. The
// care_hud document shows the prompt, the bag, the points and the notices; recruited File City
// residents met on the way may praise the player. Off, it draws, holds and says nothing.
class FieldCare {
public:
  // Everything must outlive this object.
  FieldCare(session::GameSession& session, session::PoopCareAdapter& care,
            session::PoopAdapter& poop, ui::Ui& ui, game::story::SoundPort* sound);

  void loadBins(const assets::VirtualFileSystem& files);
  void setNames(const assets::DigimonTable* species, const assets::ItemTable* items) {
    species_ = species;
    items_ = items;
  }
  void setPickup(std::optional<std::uint32_t> clip, std::optional<session::SoundCue> sound) {
    pickupClip_ = clip;
    pickupSound_ = sound;
  }
  // The recruited residents of File City, by species number.
  void setResidents(std::vector<std::int32_t> species) { residents_ = std::move(species); }
  // A co-op guest's scoops are asked of the host first.
  void setCoopGuest(FieldPileShare* share) { share_ = share; }

  [[nodiscard]] bool holding() const { return poseSeconds_ > 0.0; }
  // Makes the current map's bins solid; after each map entry.
  void enterMap(FieldFeature& scene);
  // Before the field ticks, while it is idle: the prompt, a confirm it takes (returned), the
  // scoop's pose and the residents met.
  bool tick(FieldFeature& scene, bool confirm, double seconds, bool walking);
  // Draws the current map's bins and publishes the HUD's settings, once a frame.
  void show(FieldFeature& scene);
  // The pile the co-op host granted or refused.
  void settleScoop(FieldFeature& scene);

  // The bins, for the docs and the tests.
  [[nodiscard]] const std::vector<game::carer::TrashBin>& bins() const { return bins_; }

private:
  struct Toast {
    std::string key{};
    std::string name{};
    std::string thing{};
    std::int32_t number = 0;
  };

  void startPose(FieldFeature& scene);
  void endPose(FieldFeature& scene);
  void scoop(FieldFeature& scene, game::partner::Tile tile);
  void throwAway(FieldFeature& scene, const game::carer::TrashBin& bin);
  void meetResidents(FieldFeature& scene);
  // The resident an NPC stands for: its own species, or the resident whose name its row shares (the
  // city's NPCs use story copies of the species, like eand for Andromon).
  [[nodiscard]] std::optional<std::int32_t> residentOf(std::int32_t npcType) const;
  void takeNotices();
  void queueGiven(const session::CareNotice& notice, const std::string& name);
  void playSound();
  void publish();
  void publishToast();
  [[nodiscard]] std::string speciesKey(std::int32_t species) const;
  [[nodiscard]] std::string speciesKey(std::string_view id) const;

  session::GameSession* session_;
  session::PoopCareAdapter* care_;
  session::PoopAdapter* poop_;
  ui::Ui* ui_;
  game::story::SoundPort* sound_;
  const assets::DigimonTable* species_ = nullptr;
  const assets::ItemTable* items_ = nullptr;
  FieldPileShare* share_ = nullptr;
  std::vector<game::carer::TrashBin> bins_;
  std::vector<std::int32_t> residents_;
  std::optional<std::uint32_t> pickupClip_;
  std::optional<session::SoundCue> pickupSound_;
  std::string prompt_;
  std::optional<game::partner::Tile> pile_;
  const game::carer::TrashBin* bin_ = nullptr;
  glm::vec2 promptAt_{-1.0F};
  double poseSeconds_ = 0.0;
  bool shown_ = false;
  std::vector<std::string> drawnModels_;
  std::deque<Toast> toasts_;
  double toastSeconds_ = 0.0;
  std::int32_t toastRevision_ = 0;
  std::int32_t popupRevision_ = 0;
  std::int32_t revision_ = 0;
  std::int32_t popup_ = 0;
};

} // namespace dwe::app
