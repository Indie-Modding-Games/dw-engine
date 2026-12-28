#include "markers/MinimapDecorator.hpp"

#include <UiDocumentNames.hpp>

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/StringUtilities.h>

#include <cstdint>
#include <utility>

#include "document/TextKeys.hpp"

namespace dwe::ui {

void MinimapDecorator::install() {
  disc_.paintings = &paintings_;
  instancers_ = std::make_unique<Instancers>(disc_);
  Rml::Factory::RegisterDecoratorInstancer(MinimapDiscDecorator, &instancers_->disc);
  Rml::Factory::RegisterDecoratorInstancer(MinimapGroundDecorator, &instancers_->ground);
  Rml::Factory::RegisterDecoratorInstancer(DiscBandDecorator, &instancers_->band);
  Rml::Factory::RegisterDecoratorInstancer(DayArcDecorator, &instancers_->day);
}

void MinimapDecorator::addMarkerImages(TextureSources& sources) {
  constexpr std::uint32_t MarkerSize = 64;
  for (const auto& [name, shape] : {std::pair{"minimap_marker", MinimapShape::Player},
                                    {"minimap_partner", MinimapShape::Partner},
                                    {"minimap_enemy", MinimapShape::Enemy},
                                    {"minimap_item", MinimapShape::Item},
                                    {"minimap_talker", MinimapShape::Talker},
                                    {"minimap_shop", MinimapShape::Shop},
                                    {"minimap_door", MinimapShape::Door},
                                    {"minimap_north", MinimapShape::North},
                                    {"minimap_sun", MinimapShape::Sun},
                                    {"minimap_moon", MinimapShape::Moon}}) {
    sources.setDrawnWhenAsked(name, [shape] { return buildMinimapMark(shape, MarkerSize); });
  }
}

void MinimapDecorator::show(const MinimapGrid& grid, std::string_view mapNameKey,
                            TextureSources& sources) {
  shown_.reset();
  MinimapGrid ground = minimapGroundOf(grid);
  if (const std::optional<MinimapStage> stage = minimapStageOf(ground)) {
    shown_ = MinimapShown{.stage = *stage, .mapNameKey = std::string{mapNameKey}};
    paintings_.show(std::move(ground), *stage, sources);
  } else {
    paintings_.clear();
    log_->warning("ui: the map {} has no walkable cell for the minimap", mapNameKey);
  }
}

void MinimapDecorator::showName(Rml::ElementDocument& document, const HostText& texts,
                                WholeWords& wholeWords) const {
  Rml::Element* name = document.GetElementById(Rml::String{hud::MinimapName});
  if (name == nullptr) {
    return;
  }
  const std::string text =
      !shown_ || shown_->mapNameKey.empty() ? std::string{} : texts.text(shown_->mapNameKey);
  name->SetInnerRML(Rml::StringUtilities::EncodeRml(Rml::String{trimmed(text)}));
  wholeWords.keep(*name);
}

void MinimapDecorator::follow(const MinimapMarker& player) {
  paintings_.tidy();
  if (shown_) {
    shown_->centreX = shown_->stage.centreX(player.x);
    shown_->centreZ = shown_->stage.centreZ(player.z);
    disc_.view = minimapDiscView(shown_->stage.layout, shown_->centreX, shown_->centreZ,
                                 shown_->stage.viewRadius);
  }
}

} // namespace dwe::ui
