#include "story/scenes/StorySceneGlue.hpp"

#include <CoreLog.hpp>
#include <FieldParts.hpp>
#include <RenderMapLayers.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "StoryBirdTransport.hpp"
#include "card_duel/StoryCardDuel.hpp"
#include "card_market/CardMarketScreen.hpp"
#include "care/feeding/EggBoxScreen.hpp"
#include "coop/trades/TradeScreen.hpp"
#include "inventory/bag/DiscardScreen.hpp"
#include "jukebox/music/JukeboxScreen.hpp"
#include "money_box_screen.hpp"
#include "notebook/NotebookPage.hpp"
#include "save/machine/SaveMachine.hpp"
#include "shop/shops/CardShopScreen.hpp"
#include "shop/shops/MeritShopScreen.hpp"
#include "shop/shops/ShopHaggleScreen.hpp"
#include "tournament/bracket/TournamentScheduleScreen.hpp"

namespace dwe::app {

void restartObjectAnimations(render::MapDepthLayers& layers, std::int64_t first,
                             std::int64_t count) {
  core::logDebug("[port:story] resetMapObjectAnimation (overworld.c:1002): objects {} to {}", first,
                 first + count - 1);
  for (std::int64_t object = std::max<std::int64_t>(first, 0); object < first + count; ++object) {
    // restartAnimation leaves an object the map lacks alone; the original writes past its objects.
    layers.restartAnimation(static_cast<std::size_t>(object));
  }
}

void StorySceneGlue::attach(const StoryScreens& screens) {
  screens_ = screens;
  menus_.shop.attach(screens.shop);
  menus_.itemKeeper.attach(screens.itemKeeper);
  menus_.gym.attach(screens.gym);
  tournament_.attach(screens.tournament, screens.session);
  tournament_.attachBracket(screens.bracket);
  tournament_.attachMatch(screens.match, screens.battle, screens.species);
  partners_.attach(screens.partners);
}

void StorySceneGlue::update(session::StoryScenes& scenes, BattleScreen& battle,
                            const assets::DigimonTable* species, FieldFeature& scene) {
  battles_.update(scenes, battle, species, scene, tournament_);
  menus_.shop.update(scenes);
  menus_.itemKeeper.update(scenes);
  menus_.gym.update(scenes);
  tournament_.update(scenes, battle, scene);
  updateScreens(scenes);
  if (screens_.schedule != nullptr) {
    if (auto entry = screens_.schedule->takeCupEntry(); entry && entry->curling) {
      if (entry->storyWaits) {
        scenes.screenClosed();
      }
    } else if (entry) {
      tournament_.startAdded(entry->cup, entry->storyWaits, scenes, scene);
    }
  }
  if (std::exchange(menus_.saveMachineClosed, false) && menus_.saveMachineWaits) {
    menus_.saveMachineWaits = false;
    scenes.screenClosed();
  }
  takeScreens(scenes, scene);
  partners_.update(scenes, scene);
}

void StorySceneGlue::updateScreens(session::StoryScenes& scenes) {
  if (screens_.eggBox != nullptr) {
    screens_.eggBox->update(scenes);
  }
  if (screens_.shopHaggle != nullptr) {
    screens_.shopHaggle->update(scenes);
  }
  menus_.naming.update(scenes);
  if (screens_.discard != nullptr) {
    screens_.discard->update(scenes);
  }
  if (screens_.jukebox != nullptr) {
    screens_.jukebox->update(scenes);
  }
  if (screens_.notebook != nullptr) {
    screens_.notebook->update(scenes);
  }
  if (screens_.schedule != nullptr) {
    screens_.schedule->update(scenes);
  }
  if (screens_.trade != nullptr) {
    screens_.trade->update(scenes);
  }
  if (menus_.bird != nullptr) {
    menus_.bird->update(scenes);
  }
  if (screens_.counters.cardDuel != nullptr) {
    screens_.counters.cardDuel->update(scenes);
  }
  if (screens_.counters.cardShop != nullptr) {
    screens_.counters.cardShop->update(scenes);
  }
  if (screens_.counters.cardMarket != nullptr) {
    screens_.counters.cardMarket->update(scenes);
  }
  if (screens_.counters.meritShop != nullptr) {
    screens_.counters.meritShop->update(scenes);
  }
}

void StorySceneGlue::takeScreens(session::StoryScenes& scenes, FieldFeature& scene) {
  while (const auto screen = scenes.requests().takeScreenRequest()) {
    if (takeScreen(*screen, scenes, scene)) {
      continue;
    }
    // Routine 38 (overworld.c: createNinjamonEffect): the smoke runs on its own while the section
    // goes on.
    if (screen->screen == session::StoryScreen::SmokeEffect) {
      scene.parts().overlays.fx.startObjectSmoke();
    } else if (screen->screen == session::StoryScreen::ObjectAnimation) {
      // Routine 21 (overworld.c: resetMapObjectAnimation): the `second` map objects from `first`
      // play their sprites again from the first frame, as Elecmon's sparks each time it shocks the
      // player; the section goes on.
      restartObjectAnimations(scene.parts().view.camera.mapLayers(), screen->first, screen->second);
    } else {
      core::logDebug("[port:story] call_routine {}: the app has no screen {} yet, closed at once",
                     screen->routine, static_cast<int>(screen->screen));
    }
    if (screen->waits) {
      scenes.screenClosed();
    }
  }
}

bool StorySceneGlue::takeScreen(const session::StoryScreenRequest& screen,
                                session::StoryScenes& scenes, FieldFeature& scene) {
  return menus_.shop.take(screen, scene) || menus_.itemKeeper.take(screen, scene) ||
         menus_.gym.take(screen) || menus_.naming.take(screen) ||
         tournament_.take(screen, scenes, scene) ||
         (screens_.eggBox != nullptr && screens_.eggBox->take(screen, scenes)) ||
         (screens_.shopHaggle != nullptr && screens_.shopHaggle->take(screen, scenes)) ||
         (screens_.discard != nullptr && screens_.discard->take(screen)) ||
         (screens_.jukebox != nullptr && screens_.jukebox->take(screen, scene)) ||
         (screens_.notebook != nullptr && screens_.notebook->take(screen)) ||
         (screens_.schedule != nullptr && screens_.schedule->take(screen, scene)) ||
         (screens_.trade != nullptr && screens_.trade->take(screen, scene.queries())) ||
         (menus_.bird != nullptr && openBirdTransport(*menus_.bird, screen, scene.queries())) ||
         (screens_.counters.cardShop != nullptr &&
          screens_.counters.cardShop->take(screen, scene.queries())) ||
         (screens_.counters.cardMarket != nullptr &&
          screens_.counters.cardMarket->take(screen, scene.queries())) ||
         (screens_.counters.cardDuel != nullptr && screens_.counters.cardDuel->take(screen)) ||
         (screens_.counters.meritShop != nullptr &&
          screens_.counters.meritShop->take(screen, scene.queries())) ||
         (screens_.counters.moneyBox != nullptr &&
          screens_.counters.moneyBox->take(screen, scene)) ||
         takeSaveMachine(screen);
}

// script_interp.c: call_routine 48 opens the save machine (main_menu.c: openSaveMachine) and
// call_routine 54 its save's question for the ending (gameClearSave); the script goes on once it
// closes.
bool StorySceneGlue::takeSaveMachine(const session::StoryScreenRequest& request) {
  const bool machine = request.screen == session::StoryScreen::SaveMenu;
  if ((!machine && request.screen != session::StoryScreen::ClearSave) ||
      screens_.saveMachine == nullptr) {
    return false;
  }
  if (machine) {
    menus_.saveMachineClosed = false;
    screens_.saveMachine->open();
  } else {
    screens_.saveMachine->openClearSave();
  }
  menus_.saveMachineWaits = request.waits;
  return true;
}

} // namespace dwe::app
