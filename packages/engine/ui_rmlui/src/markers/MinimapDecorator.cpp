#include "markers/MinimapDecorator.hpp"

#include <CoreLog.hpp>
#include <UiDocumentNames.hpp>

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/StringUtilities.h>

#include <cstdint>
#include <format>
#include <utility>

#include "document/TextKeys.hpp"

namespace dwe::ui {

void MinimapDecorator::install() {
  instancer_ = std::make_unique<MinimapDiscInstancer>(disc_);
  Rml::Factory::RegisterDecoratorInstancer(MinimapDiscDecorator, instancer_.get());
}

void MinimapDecorator::addMarkerImages(TextureSources& sources) {
  constexpr std::uint32_t MarkerSize = 64;
  sources.setGenerated("minimap_marker", buildMinimapMarker(MarkerSize));
  sources.setGenerated("minimap_enemy", buildMinimapDot(MarkerSize));
  sources.setGenerated("minimap_item", buildMinimapDiamond(MarkerSize));
}

void MinimapDecorator::show(const MinimapGrid& grid, std::string_view mapNameKey,
                            TextureSources& sources) {
  if (shown_) {
    Rml::ReleaseTexture(shown_->source);
    sources.dropGenerated(shown_->source.substr(GeneratedPrefix.size()));
  }
  shown_.reset();
  if (auto built = buildMinimap(grid)) {
    const std::string name = std::format("minimap/{}", ++generation_);
    shown_ = MinimapShown{
        .layout = built->layout,
        .source = std::string{GeneratedPrefix} + name,
        .mapNameKey = std::string{mapNameKey},
        .viewRadius = minimapViewRadius(built->layout),
    };
    sources.setGenerated(name, std::move(built->image));
  } else {
    core::logWarning("ui: the map {} has no walkable cell for the minimap", mapNameKey);
  }
  disc_.source = shown_ ? shown_->source : std::string{};
}

void MinimapDecorator::showName(Rml::ElementDocument& document, const localization::Catalog& texts,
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
  if (shown_) {
    disc_.view = minimapDiscView(shown_->layout, player.x, player.z, shown_->viewRadius);
  }
}

} // namespace dwe::ui
