#pragma once

#include <CommandRouter.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/fishing/fishing.hpp>
#include <dwe/game/story/story_ports.hpp>
#include <dwe/session/fishing_adapter.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/inventory_adapter.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/ui/ui.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

#include "FishingController.hpp"
#include "FishingNotices.hpp"
#include "FishingPresses.hpp"

namespace dwe::app {

class FieldScene;

inline constexpr std::string_view FishingHudDocument = "fishing_hud";

// The pause menu's Fish (game_menu.c: initializeFishing; main/fish.c, the FISH overlay): the player
// takes out the rod, picks a bait, casts, waits for a bite, strikes and reels the fish in, with the
// line's tension on a gauge and the original's notices. The field and the game time wait meanwhile
// (clock.c: tickGameClock stops while isFishing). The view scrolls as the fishing's camera says,
// the fish, the sea serpent, the rod, the bobber and the line are drawn as the original's.
class FishingScreen {
public:
  // The adapters, the session, the UI, the sound (nullptr: silent) and the story (nullptr: the sea
  // serpent's scene does not play) must outlive this object.
  FishingScreen(session::FishingAdapter& fishing, const session::InventoryAdapter& inventory,
                session::GameSession& session, ui::Ui& ui, game::story::SoundPort* sound,
                session::StoryAdapter* story);

  // Whether the player fishes or reads a fishing notice: the field waits meanwhile.
  [[nodiscard]] bool active() const { return controller_.active(); }
  // The player entered a map (checkFishingMap).
  void enterMap(FieldScene& scene, std::string_view mapId);
  // Once per frame: tells the pause menu whether to offer fishing (getFishingAvailability).
  void update(bool fieldIdle);
  // One logic tick: the fishing runs at the original's 20 frames per second.
  void tick(FieldScene& scene, const FishingButtons& buttons, double seconds);
  // One logic tick while the rod is away: the water of a fishing map runs as one of the field's
  // objects from the map's load (FISH_init adds FISH_tickFishingWorld and its drawing), so the fish
  // swim and show all the time, under the menus and in a battle too (BTL_battleTickFrame runs
  // tickObjects). Nothing while the fishing runs (tick does) or on a map without water; water
  // that went with the map still loaded (the partner's death) stops showing.
  void tickWater(FieldScene& scene, double seconds);
  // The partner evolves (FISH_tickFishingWorld and its drawing skip PARTNER_STATE 13): the water
  // neither moves nor shows.
  void hideWater(FieldScene& scene);
  // The pause menu's fish, the bait menu's choice and the notices' answers.
  core::Result<void> addRoutes(routing::CommandRouter& router) { return router.add(controller_); }

private:
  struct Deps {
    session::FishingAdapter* fishing;
    const session::InventoryAdapter* inventory;
    session::GameSession* session;
    ui::Ui* ui;
    game::story::SoundPort* sound;
    session::StoryAdapter* story;
  };

  void frame(FieldScene& scene);
  [[nodiscard]] game::fishing::FishingInput inputOf(const FieldScene& scene) const;
  void follow(FieldScene& scene, const game::fishing::FishingOutput& out);
  void noteCatches(const game::fishing::FishingOutput& out, glm::vec3 target);
  void showGauge();

  Deps deps_;
  double frameSeconds_ = 0.0;
  FishingPresses presses_;
  FishingController controller_;
  bool gaugeShown_ = false;
  // Whether the scene draws this water's prims.
  bool waterShown_ = false;
  std::optional<std::int32_t> offered_;
};

} // namespace dwe::app
