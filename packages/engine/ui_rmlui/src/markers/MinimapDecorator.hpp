#pragma once

#include <UiBackend.hpp>
#include <UiHostLog.hpp>
#include <UiHostText.hpp>
#include <UiMinimap.hpp>
#include <UiMinimapGround.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "DiscBands.hpp"
#include "markers/MinimapPaintings.hpp"
#include "minimap_disc.hpp"
#include "rml_interfaces.hpp"
#include "whole_words.hpp"

namespace dwe::ui {

// The map the minimap shows, the text key of its name and the world place in the disc's middle.
struct MinimapShown {
  MinimapStage stage;
  std::string mapNameKey;
  float centreX = 0.0F;
  float centreZ = 0.0F;
};

// The round minimap's decorators (minimap_disc.hpp, DiscBands.hpp) and the map it shows.
// Registered once RmlUi starts (its property parsers are RmlUi's), it outlives Rml::Shutdown.
class MinimapDecorator {
public:
  explicit MinimapDecorator(const HostLog& log) : log_{&log} {}
  ~MinimapDecorator() = default;
  MinimapDecorator(const MinimapDecorator&) = delete;
  MinimapDecorator& operator=(const MinimapDecorator&) = delete;
  MinimapDecorator(MinimapDecorator&&) = delete;
  MinimapDecorator& operator=(MinimapDecorator&&) = delete;

  void install();
  // The images of the marks, `generated:minimap_<mark>`.
  static void addMarkerImages(TextureSources& sources);
  // Shows a map's minimap in place of the one shown; a map without a walkable cell shows none.
  void show(const MinimapGrid& grid, std::string_view mapNameKey, TextureSources& sources);
  // Writes the map's name in a document's name element, if it has one.
  void showName(Rml::ElementDocument& document, const HostText& texts,
                WholeWords& wholeWords) const;
  // Moves the disc with the player, as far as the map lets it.
  void follow(const MinimapMarker& player);
  [[nodiscard]] const MinimapShown* shown() const { return shown_ ? &*shown_ : nullptr; }

private:
  struct Instancers {
    explicit Instancers(const MinimapDiscState& state) : disc{state}, ground{state} {}

    MinimapDiscInstancer disc;
    MinimapGroundInstancer ground;
    DiscBandInstancer band;
    DayArcInstancer day;
  };

  const HostLog* log_;
  MinimapDiscState disc_;
  std::unique_ptr<Instancers> instancers_;
  std::optional<MinimapShown> shown_;
  MinimapPaintings paintings_;
};

} // namespace dwe::ui
