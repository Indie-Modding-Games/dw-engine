#pragma once

#include <FieldFeature.hpp>
#include <ShopCounter.hpp>
#include <StoryScenes.hpp>

namespace dwe::app {

// The story's shop (call_routine 8 -> script_common.c: openShop): it opens the session's shop
// counter for the story's Shop and RecycleShop screens, with the keeper the operand names, and for
// the Stall screen with the stall it names, and tells the story when the player leaves; the shop
// screen shows the visit.
class StoryShop {
public:
  // The counter must outlive this object; without one the story's shops close at once.
  void attach(session::ShopCounter* shop) { shop_ = shop; }
  // Takes the story's Shop, RecycleShop and Stall screens; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const FieldFeature& scene);
  // Tells the story that the visit it waits on is over.
  void update(session::StoryScenes& scenes);

private:
  void openStall(const session::StoryScreenRequest& request);

  session::ShopCounter* shop_ = nullptr;
  // Whether the story waits on the open visit.
  bool waiting_ = false;
};

} // namespace dwe::app
