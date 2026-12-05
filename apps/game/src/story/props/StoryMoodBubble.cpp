#include "story/props/StoryMoodBubble.hpp"

#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <DigimonTable.hpp>
#include <Field.hpp>
#include <FieldNpcs.hpp>
#include <MapDocument.hpp>

#include <algorithm>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "condition_point.hpp"
#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"
#include "story/props/StoryCharacters.hpp"

namespace dwe::app {

namespace {

// The original's field runs at 20 frames a second (main.c: gameLoop waits VSync(3)).
constexpr double OriginalFrameSeconds = 1.0 / 20.0;
// renderMonochromonMoodBubble's GsSPRITE: the faces of the image at VRAM (640, 0) with the CLUT at
// (0, 486), the first 4-bit image of the map and its first palette row (overworld.c:
// loadMapImage2); five faces of 32 x 32 in a row. The map's asset folder (a pack's map is
// `map/<pack>/<name>/`, and a map with `assets_from` uses that map's images).
constexpr std::string_view MoodBubbleImage = "map/{}/texture4/000";
constexpr std::size_t MoodBubblePalette = 0;
constexpr glm::vec2 MoodBubbleImageSize{5 * MoodBubble::Side, MoodBubble::Side};

} // namespace

void StoryMoodBubble::take(const session::MoodBubbleShown& bubble) {
  if (!bubble.mood) {
    // removeObject(0x1b1, 0): one bubble object goes.
    bubble_.remove();
    return;
  }
  // createMonochromonMoodBubble adds the object only for a character on the map.
  if (!storyCharacter(scene_->field(), bubble.character)) {
    core::logDebug("[port:story] createMonochromonMoodBubble (script_common.c:3038): no "
                   "character {} on the map; no bubble",
                   bubble.character);
    return;
  }
  bubble_.show(bubble.character, *bubble.mood);
  seconds_ = 0.0;
}

void StoryMoodBubble::advance(double seconds) {
  if (!bubble_.shown()) {
    return;
  }
  seconds_ += seconds;
  while (seconds_ >= OriginalFrameSeconds) {
    seconds_ -= OriginalFrameSeconds;
    bubble_.frame(storyCharacter(scene_->field(), bubble_.character()).has_value());
  }
}

void StoryMoodBubble::show() {
  std::vector<StorySprite> sprites;
  const game::field::Field& field = scene_->field();
  const std::optional<scene::Entity> entity =
      bubble_.shown() ? storyCharacter(field, bubble_.character()) : std::nullopt;
  if (entity && species_ != nullptr) {
    // translateConditionFXToEntity: the condition point of the character's species, read from
    // its original type (getOriginalType): two of the canyon shop's customers are variants whose
    // own rows have no point.
    std::optional<std::string> speciesId;
    if (const auto instance = field.npcs().roster().instanceOf(
            static_cast<std::int32_t>(std::clamp<std::int64_t>(bubble_.character(), 0, 0xFF)))) {
      if (const assets::MapNpc* record =
              field.npcs().roster().record(*instance - game::field::FirstNpcInstance)) {
        speciesId = record->digimon;
      }
    }
    const assets::DigimonRow* row =
        speciesId ? conditionPointRow(*species_, effects_, *speciesId) : nullptr;
    if (row != nullptr && row->conditionFx) {
      const auto& offset = row->conditionFx->offset;
      const std::optional<glm::vec3> point = scene_->parts().actors.actorPoses.entityNodePoint(
          *entity, row->conditionFx->node,
          glm::vec3{static_cast<float>(offset[0]), static_cast<float>(offset[1]),
                    static_cast<float>(offset[2])});
      if (point) {
        sprites.push_back(
            {.point = *point,
             .image = std::format(MoodBubbleImage, assets::contentAssetPath(assets::mapAssetsOf(
                                                       scene_->queries().map()))),
             .palette = MoodBubblePalette,
             .imageSize = MoodBubbleImageSize,
             .texel = {static_cast<float>(bubble_.firstU()), 0.0F},
             .side = glm::vec2{static_cast<float>(MoodBubble::Side)},
             .scale = bubble_.scale(),
             .lift = static_cast<float>(bubble_.offset())});
      }
    }
  }
  scene_->parts().overlays.storyOverlay.setStorySprites(std::move(sprites));
}

} // namespace dwe::app
