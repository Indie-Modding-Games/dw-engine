#pragma once

#include <DigimonTable.hpp>
#include <FieldQueries.hpp>
#include <InputState.hpp>
#include <StoryScenes.hpp>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace dwe::app {

// Whom the story opened a shop screen with: the operand (variable 254) is the script id of the
// map's NPC that keeps it.
struct StoryShopKeeper {
  session::StoryScreen screen = session::StoryScreen::DiscardItem;
  std::int64_t scriptId = 0;
  // The request's second operand: the tab a shop of card packs opens on.
  std::int64_t second = 0;
  // The NPC's species; empty when no NPC of the map has that script id.
  std::string species;
  std::string mapId;
};

// A shop screen the story opens with a screen request (the item trader, the card shop, the merit
// exchange): it takes the screens it serves, publishes its document every frame while open and,
// once it closed, lets the story's waiting routine go on. The field, the game time and the game's
// menu wait meanwhile.
class StoryShopScreen {
public:
  StoryShopScreen(const StoryShopScreen&) = delete;
  StoryShopScreen& operator=(const StoryShopScreen&) = delete;
  StoryShopScreen(StoryShopScreen&&) = delete;
  StoryShopScreen& operator=(StoryShopScreen&&) = delete;
  virtual ~StoryShopScreen() = default;

  void setSpecies(const assets::DigimonTable* species) { species_ = species; }
  // Whether the screen is open.
  [[nodiscard]] virtual bool active() const = 0;
  // Opens one of the screens this shop serves; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const features::field::FieldQueries& field);
  // Once per engine tick: R1 (walk) held makes up and down jump to the ends of a list.
  virtual void press(const input::InputState& input) = 0;
  // Once per frame: publishes the open screen, and tells the story once it closed.
  void update(session::StoryScenes& scenes);

protected:
  explicit StoryShopScreen(std::initializer_list<session::StoryScreen> serves) : serves_(serves) {}
  [[nodiscard]] const assets::DigimonTable* species() const { return species_; }

private:
  virtual void open(const StoryShopKeeper& keeper) = 0;
  virtual void publish() const = 0;

  std::vector<session::StoryScreen> serves_;
  const assets::DigimonTable* species_ = nullptr;
  // Whether the story waits for the screen to close.
  bool waiting_ = false;
};

} // namespace dwe::app
