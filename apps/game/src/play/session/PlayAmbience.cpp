#include "play/session/PlayAmbience.hpp"

#include <AmbienceMoment.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>
#include <RenderMapLayers.hpp>
#include <StoryAdapter.hpp>
#include <WaveArrivals.hpp>
#include <WeatherLook.hpp>

#include <cstddef>
#include <optional>
#include <vector>

#include "ambience/NatureAmbience.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "death/death/DeathScene.hpp"
#include "evolution/scene/EvolutionScene.hpp"
#include "play/session/PlayParts.hpp"
#include "play/session/PlayQueries.hpp"
#include "sleep/sleep/SleepScreen.hpp"
#include "story/text/StoryTextbox.hpp"

namespace dwe::app::playing {

namespace {

using game::ambience::AmbienceHour;
using game::ambience::AmbienceMoment;
using game::ambience::AmbienceScene;

AmbienceScene ambienceSceneOf(const PlayParts& parts) {
  if (parts.scenes.battleScreen.active() || parts.coop.coopBattleHold) {
    return AmbienceScene::Battle;
  }
  if (parts.story.evolutionScene.active() || parts.story.deathScene.active() ||
      parts.story.sleepScreen.active()) {
    return AmbienceScene::Silent;
  }
  const session::StoryAdapter* story = parts.core.game.systems.world.story;
  const bool talking =
      parts.story.storyTextbox.has_value() && story != nullptr && story->dialogue().view().open;
  const LocalScreens open = playing::localScreens(parts);
  const bool covered = open.pauseBox || app::localScreensBusy(open) || playing::paused(parts);
  return talking || covered ? AmbienceScene::Talk : AmbienceScene::Field;
}

AmbienceHour ambienceHourOf(render::TimeOfDay time) {
  switch (time) {
  case render::TimeOfDay::Dusk:
    return AmbienceHour::Dusk;
  case render::TimeOfDay::Night:
    return AmbienceHour::Night;
  case render::TimeOfDay::Day:
    break;
  }
  return AmbienceHour::Day;
}

game::ambience::WavesAhead wavesOf(const render::WaveArrivals* waves) {
  if (waves == nullptr) {
    return {};
  }
  return {.now = waves->seconds(), .between = [waves](double after, double until) {
            std::vector<game::ambience::ComingWave> coming;
            for (const render::WaveArrival& wave : waves->between(after, until)) {
              coming.push_back({.strength = wave.strength, .at = wave.at});
            }
            return coming;
          }};
}

} // namespace

void updateAmbience(PlayParts& parts, double seconds) {
  FieldFeature& scene = *parts.core.scene;
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  if (camera == nullptr) {
    return;
  }
  const game::field::Field& field = scene.field();
  const std::optional<render::BackgroundPoint> player =
      camera->projectToBackground(field.actors().host().state().position);
  if (!player) {
    return;
  }
  const render::MapDepthLayers& layers = scene.parts().view.camera.mapLayers();
  const game::weather::WeatherLook& weather = scene.parts().look.weather.weather();
  parts.venues.natureAmbience->update(
      field.terrain().mapId(), seconds,
      AmbienceMoment{.listener = player->pixel,
                     .hour = ambienceHourOf(scene.parts().look.timeOfDayLightState.time),
                     .rain = weather.rain,
                     .snow = weather.snow,
                     .wind = weather.wind,
                     .storm = weather.storm,
                     .scene = ambienceSceneOf(parts),
                     .waves = wavesOf(scene.parts().look.graphics.waves()),
                     .shown = [&layers](std::size_t sprite) { return layers.shown(sprite); }},
      camera->desc().backgroundSize);
}

} // namespace dwe::app::playing
